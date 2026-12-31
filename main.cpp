/*
 * picoGalagino - Galagino, from GalaginoPlus's set of games, for RP2350 boards.
 *
 * Boots the pico_shared framework, finds the games whose ROM sets are on the SD
 * card, shows Galagino's game menu and runs the chosen game (galagino/) one
 * frame per display frame. The core is plain C shared with the host harness in
 * hosttest/; this file wires it to the display, audio and controller drivers
 * and to the settings menu.
 *
 * Like the other arcade games of this family there is no ROM browser:
 *   - menu() is never called; only the settings menu is used (SELECT + START, or SELECT alone
 *     outside a game).
 *     In a game, its "Quit game" returns to the game menu.
 *   - each game reads its ROM set from its own folder below /roms/arcade: the
 *     MAME zip as is, or its files unzipped. The game menu lists the games whose
 *     sets are complete; without any, a screen names the folders.
 *   - a large game, whose data does not fit in SRAM (1942), runs from PSRAM.
 *     On a board without, it runs from a cache in flash, copied there the
 *     first time it is started: the board restarts and copies the set before
 *     the display starts. See "The flash cache".
 *   - high scores are kept in /SAVES/GALAGINO, a file per game.
 *
 * The games are vertical. The Tate mode setting chooses between the picture
 * upright for a normal monitor (default) and the unrotated raster for a monitor
 * turned on its side; see galagino/galagino.h. Upright, every row of the
 * picture is shown, scaled to the screen height by the video driver: blended
 * on HSTX, rows of one or two lines on PicoDVI (see "Framebuffer access").
 */

#include <cstdio>
#include <cstring>

#include "pico/stdlib.h"
#include "hardware/vreg.h"
#include "hardware/watchdog.h"

#include "ff.h"
#include "tusb.h"

#include "FrensHelpers.h"
#include "display_sync.h"
// pico-bootLoader attract mode may start this application when there are arcade sets; Galagino picks the game
// (bootloader builds only, see pico_shared/attract.h).
FRENS_ATTRACT_DIRS("/roms/arcade");
#include "FrensFonts.h"
#include "arcade_ui.h"
#include "gamepad.h"
#include "gpio_gamepad.h"
#include "pwm_audio.h"
#include "menu.h"
#include "menu_settings.h"
#include "nespad.h"
#include "settings.h"
#include "vumeter.h"
#include "wiipad.h"

#include "galagino.h"
#include "dipfile.h"

// The standard 252 MHz clock (10x the 640x480 pixel clock).
#define GALAGINO_CLOCKFREQ_KHZ 252000

// Must be a power of two (util::RingBuffer asserts it). It holds the audio
// cushion (see pushAudio()) plus a whole frame of 735 samples. The I2S ring of
// pico_shared is given the same size in CMakeLists.txt.
#define AUDIOBUFFERSIZE 2048

#define SAMPLERATE 44100
#define SAMPLES_PER_FRAME (SAMPLERATE / 60) // 735

#define ROMROOT "/roms/arcade"

// 1: print the time spent emulating and drawing a frame, on average and at
// worst, over the serial console every 5 seconds. For measuring a board.
#ifndef GALAGINO_FRAME_STATS
#define GALAGINO_FRAME_STATS 0
#endif

// 1: use the flash cache on a board with PSRAM as well, as a board without it
// does, ignoring the PSRAM. For testing the boards without PSRAM on one that
// has it (the Fruit Jam).
#ifndef GALAGINO_FLASH_CACHE_TEST
#define GALAGINO_FLASH_CACHE_TEST 0
#endif

// Attract mode: a game the game menu started by itself, after 20 seconds
// without input, runs this long while nobody presses a button. Then the menu
// returns and picks another game. 0: it runs on, as in Galagino.
#ifndef GALAGINO_ATTRACT_SECONDS
#define GALAGINO_ATTRACT_SECONDS 180
#endif
// A game attract mode picked that could not be started: its screen is shown
// this long, then the menu picks another.
#define ATTRACT_FAILED_FRAMES (10 * 60)

// Output gains in Q8 (256 = unity). Galagino's levels peak at about 0.4 (Pac-
// Man) to 0.6 (Dig Dug) of full scale, which suits HDMI. The I2S DAC drives
// the amplifier or headphones directly, with no volume stage after it, and was
// far too loud at that level: it gets a quarter (-12 dB), peaks of about 3000
// to 5000, near the NES emulator on the same DAC.
#ifndef DVI_AUDIO_GAIN_Q8
#define DVI_AUDIO_GAIN_Q8 256
#endif
#ifndef EXT_AUDIO_GAIN_Q8
#define EXT_AUDIO_GAIN_Q8 64
#endif

static uint32_t CPUFreqKHz = GALAGINO_CLOCKFREQ_KHZ;

static int16_t audioBuf[SAMPLES_PER_FRAME];
static bool audioPending = false; // audioBuf holds a frame's sound, not pushed yet

// What the board is showing.
enum class State
{
    NoGames, // no SD card, or no complete ROM set: the folder list
    Menu,    // Galagino's game menu
    Game,    // a game is running
    Failed,  // a game could not be started: the reason, until a button
};
static State state = State::NoGames;

static bool sdOk = false;
static gal_games_t installed = 0; // the games that can be played
static int lastGame = -1;         // the game started last: the menu selects it
static bool attractGame = false;  // it was started by attract mode, no button pressed since
static uint32_t attractFrames = 0; // the frames it has run
static bool showSettings = false;
static uint32_t fps = 0;
static uint64_t lastFrameUs = 0;

// ---------------------------------------------------------------------------
// Settings menu wiring.
//
// Positional, indexed by MenuSettingsIndex - append only, never reorder.
// 1 = shown, 0 = hidden, -1 = never shown. 0 and -1 differ only for Exit, Save/
// Restore state and Reset, which the in-game menu shows unless they are -1.
// C++ designated initializers may not skip members, so every entry up to the
// last one used is listed.
//
// Two tables: in a game, "Quit game" returns to the game menu and "Reset game"
// restarts the game; in the game menu neither means anything.
// ---------------------------------------------------------------------------
#define GALAGINO_VISIBILITY(inGame)                                                     \
    {                                                                                   \
        [MOPT_EXIT_GAME] = (inGame) ? 1 : -1, /* back to the game menu */               \
        [MOPT_RESET_GAME] = (inGame) ? 1 : -1,                                          \
        [MOPT_REBOOT_TO_LOADER] = BOOTLOADER_BUILD, /* the bootloader's picker */       \
        [MOPT_SAVE_RESTORE_STATE] = -1,             /* no save states */                \
        [MOPT_SCREENMODE] = HSTX, /* PicoDVI has only one: no scanlines */              \
        [MOPT_SCANLINES] = 0, /* covered by the screen modes */                         \
        [MOPT_SCANLINE_TYPE] = HSTX,                                                    \
        [MOPT_FPS_OVERLAY] = 1,                                                         \
        [MOPT_AUDIO_ENABLE] = 1,                                                        \
        [MOPT_FRAMESKIP] = 0,                                                           \
        [MOPT_DISPLAY_MODE] = HSTX && ENABLEDVI,                                        \
        [MOPT_EXTERNAL_AUDIO] = EXT_AUDIO_IS_ENABLED,                                   \
        [MOPT_FONT_COLOR] = 1,                                                          \
        [MOPT_FONT_BACK_COLOR] = 1,                                                     \
        [MOPT_FRUITJAM_VUMETER] = ENABLE_VU_METER,                                      \
        [MOPT_VOLUME_CONTROL] = FRENS_VOLUME_CONTROL,                                   \
        [MOPT_DMG_PALETTE] = 0,            /* Game Boy */                               \
        [MOPT_BORDER_MODE] = 0,            /* Game Boy */                               \
        [MOPT_RAPID_FIRE_ON_A] = 1,        /* NES A: fire as well (1942: loop) */       \
        [MOPT_RAPID_FIRE_ON_B] = 1,        /* NES B: fire */                            \
        [MOPT_AUTO_INSERT_FDS_DISK_A] = 0, /* Famicom Disk System */                    \
        [MOPT_AUTO_SWAP_FDS_DISK] = 0,     /* Famicom Disk System */                    \
        [MOPT_FDS_DISK_SWAP] = 0,          /* Famicom Disk System */                    \
        [MOPT_OVERCLOCK] = 0,              /* ROM browser only */                       \
        [MOPT_FM_AUDIO] = 0,               /* Master System YM2413 */                   \
        [MOPT_ENTER_BOOTSEL_MODE] = 1,                                                  \
        [MOPT_CONTROLLER_TEST] = 1,                                                     \
        [MOPT_RECENT_GAMES] = 0,  /* ROM browser only */                                \
        [MOPT_USB_DRIVE_MODE] = 0, /* shown regardless: FRENS_FORCE_USB_MSC_IN_SETTINGS */ \
        [MOPT_CASSETTE] = 0,      /* TI-99/4A */                                        \
        [MOPT_DISK] = 0,          /* TI-99/4A */                                        \
        [MOPT_SERIAL_KEYBOARD] = 0, /* TI-99/4A */                                      \
        [MOPT_SPRITE_LIMIT] = 0,  /* NES */                                             \
        [MOPT_MENU_OVERSCAN] = 0, /* shown regardless: listed below the menu colors */  \
        [MOPT_GENESIS_PAD] = 0,   /* Genesis */                                         \
        [MOPT_NES_PALETTE] = 0,   /* NES */                                             \
        [MOPT_BUTTON_LAYOUT] = 1, /* NES or SNES: pads with four face buttons */        \
        [MOPT_TATE_MODE] = 1,     /* the games are vertical */                          \
        [MOPT_DISABLE_PSRAM] = 2, /* showSettingsMenu(true) in the game menu as well */ \
        [MOPT_DATE_TIME] = 0,     /* ROM browser only */                                \
        [MOPT_TEAR_FREE] = 0,                                                           \
        [MOPT_REBOOT] = 0,        /* shown regardless */                                \
        [MOPT_BOX_ART] = 0,       /* ROM browser only */                                \
        [MOPT_MENU_TUNE] = 1,     /* no ROM browser that offers it */                   \
    }

int8_t g_settings_visibility_galagino_game[MOPT_COUNT] = GALAGINO_VISIBILITY(1);
int8_t g_settings_visibility_galagino_menu[MOPT_COUNT] = GALAGINO_VISIBILITY(0);

// The 8:7 modes stretch NES pixels; these games have square-ish pixels, so only
// the 1:1 modes are offered. PicoDVI has no scanlines: they blank every second
// line, and the upright picture needs all of them (see "Framebuffer access").
const uint8_t g_available_screen_modes_galagino[] = {
    0,    // SCANLINE_8_7
    0,    // NOSCANLINE_8_7
    HSTX, // SCANLINE_1_1
    1,    // NOSCANLINE_1_1
};

// ---------------------------------------------------------------------------
// Framebuffer access: the one place the two video back-ends differ.
// Both are a contiguous 16-bit buffer, RGB555 on HSTX and RGB444 on PicoDVI,
// of 320x240 pixels. Except with Tate off: there the canvas is as tall as the
// picture, TALL_W x gal_view_height() (288 or 256), and the driver scales its
// rows to the 480 lines of the display (Frens::setFrameSize), so no row is
// left out: HSTX blends the lines between two rows, PicoDVI shows each row on
// one or two lines. The picture sits in the middle, between columns of 16
// pixels that hold the FPS counter. It fits in the same memory.
// ---------------------------------------------------------------------------
#define TALL_W 256
static_assert(TALL_W * 288 <= SCREENWIDTH * SCREENHEIGHT, "the tall canvas must fit the framebuffer");
static int fbWidth = SCREENWIDTH; // the canvas, and its stride
static int fbHeight = SCREENHEIGHT;

// Switches between the 320x240 canvas and the tall one. Returns true when it
// changed, which leaves the screen black.
static bool setTallCanvas(bool tall)
{
    const int w = tall ? TALL_W : SCREENWIDTH;
    const int h = tall ? gal_view_height() : SCREENHEIGHT;
    if (w == fbWidth && h == fbHeight)
        return false;
    // read with the other stride, the old picture would show as noise
    memset(Frens::getFrameBufferLine(0), 0, SCREENWIDTH * SCREENHEIGHT * sizeof(uint16_t));
    if (!Frens::setFrameSize(w, h))
        panic("Frens::setFrameSize(%d, %d) failed\n", w, h);
    fbWidth = w;
    fbHeight = h;
    return true;
}

// The 320x240 canvas for the settings menu, with the picture on it: it stays
// visible behind the menu. Right after the display has shown a whole picture:
// this takes about as long as it is blanked then, a millisecond.
static void menuCanvas()
{
    if (fbWidth == SCREENWIDTH && fbHeight == SCREENHEIGHT)
        return;
    Frens::waitForVSync();
    if (!Frens::setFrameSize(SCREENWIDTH, SCREENHEIGHT))
        panic("Frens::setFrameSize(%d, %d) failed\n", SCREENWIDTH, SCREENHEIGHT);
    ArcadeUi::toMenuCanvas(Frens::getFrameBufferLine(0), fbWidth, fbHeight);
    fbWidth = SCREENWIDTH;
    fbHeight = SCREENHEIGHT;
}

static inline uint16_t *fbLine(int line)
{
    return Frens::getFrameBufferLine(line);
}

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b)
{
    return FRENS_RGB(r, g, b); // RGB555 (HDMI, LCD) or RGB444 (PicoDVI)
}

// ---------------------------------------------------------------------------
// Text on the framebuffer, for the FPS overlay; the pages are pico_shared's
// (arcade_ui.h), in the graphical menu's look.
// ---------------------------------------------------------------------------
// col/row in 8x8 cells of the canvas (40x30 on the 320x240 one); col < 0
// centres the text.
static void overlayText(int col, int row, const char *s, uint16_t fg, uint16_t bg)
{
    const int cols = fbWidth / FONT_CHAR_WIDTH;
    const int len = (int)strlen(s);
    if (col < 0)
        col = (len < cols) ? (cols - len) / 2 : 0;
    for (int i = 0; i < len && col + i < cols; i++)
    {
        char c = s[i];
        if (c < FONT_FIRST_ASCII || c >= FONT_FIRST_ASCII + FONT_N_CHARS)
            c = ' ';
        for (int line = 0; line < FONT_CHAR_HEIGHT; line++)
        {
            uint16_t *dst = fbLine(row * FONT_CHAR_HEIGHT + line) + (col + i) * FONT_CHAR_WIDTH;
            // leftmost pixel in the low bit
            char slice = getcharslicefrom8x8font(c, line);
            for (int bit = 0; bit < FONT_CHAR_WIDTH; bit++, slice >>= 1)
                *dst++ = (slice & 1) ? fg : bg;
        }
    }
}

#define PROGRAM "picoGalagino"

static void gameDir(int game, char *buf, size_t n)
{
    snprintf(buf, n, ROMROOT "/%s", gal_games[game].folder);
}

// A page of text, on the 320x240 canvas.
static void newPage()
{
    setTallCanvas(false);
    ArcadeUi::page(PROGRAM);
}

// No SD card, or no complete ROM set.
static const char NO_GAMES_MORE[] = ", with USB drive mode"; // after "SELECT Settings"
static void drawNoGamesScreen()
{
    int row = 3;

    newPage();
    ArcadeUi::settingsLine(NO_GAMES_MORE);
    if (!sdOk)
    {
        ArcadeUi::text(1, row++, "No SD card found.", MenuGfx::WARN);
        return;
    }
    ArcadeUi::text(1, row++, "No game found.", MenuGfx::WARN);
    row++;
    ArcadeUi::text(1, row++, "Each game reads its MAME ROM set");
    ArcadeUi::text(1, row++, "from its own folder, for example");
    ArcadeUi::text(3, row++, ROMROOT "/GALAGA/galaga.zip", MenuGfx::FOLDER);
    ArcadeUi::text(1, row++, "as a zip or unzipped. The README");
    ArcadeUi::text(1, row++, "lists the folders and zips.");
    row++;
    ArcadeUi::text(1, row++, "pico-bootLoader's updateAll fills");
    ArcadeUi::text(1, row++, "a card with every set.");
}

// A game whose set looked complete could not be started.
static void drawFailedScreen(int game, uint32_t found)
{
    const gal_game_info_t *g = &gal_games[game];

    setTallCanvas(false);
    if (gal_set_complete((gal_game_id_t)game, found))
    {
        ArcadeUi::failed(PROGRAM, g->title,
                         gal_needs_copy((gal_game_id_t)game) ? "It could not be copied into flash." : "Not enough memory.");
        return;
    }
    char buf[48];
    int row = 3, shown = 0, missing = 0;
    printf("%s could not be started: files are missing\n", g->title);
    ArcadeUi::page(PROGRAM);
    ArcadeUi::settingsLine();
    snprintf(buf, sizeof(buf), "%s could not be started.", g->title);
    ArcadeUi::text(1, row++, buf, MenuGfx::WARN);
    row++;
    ArcadeUi::text(1, row++, "These files could not be read:");
    for (int i = 0; i < g->nfiles; i++)
    {
        if (found & (1u << i))
            continue;
        missing++;
        if (shown < 14)
        {
            ArcadeUi::text(3, row++, g->files[i].name, MenuGfx::FOLDER);
            shown++;
        }
    }
    if (missing > shown)
    {
        snprintf(buf, sizeof(buf), "...and %d more", missing - shown);
        ArcadeUi::text(3, row++, buf);
    }
    ArcadeUi::text(1, 24, "START Continue", MenuGfx::SOFT);
}

// A large game is about to be copied into flash: the board restarts for it.
static void drawCopyScreen(int game)
{
    char buf[48];
    newPage();
    snprintf(buf, sizeof(buf), "%s runs from flash.", gal_games[game].title);
    ArcadeUi::text(-1, 10, buf);
    ArcadeUi::text(-1, 12, "Its ROM set is copied there once:", MenuGfx::SOFT);
    ArcadeUi::text(-1, 13, "the board restarts and copies it,", MenuGfx::SOFT);
    ArcadeUi::text(-1, 14, "which takes a few seconds.", MenuGfx::SOFT);
}

// The loading screen: probeGames() shows each game as it looks for its set,
// in three columns by title, coloured by what it found. Not after the restart
// for a copy into flash, which starts the game at once.
static constexpr int PROBE_COLS = 3;
static constexpr int PROBE_X[PROBE_COLS + 1] = {4, 108, 207, 322}; // as wide as the titles in them
static constexpr int PROBE_ROWS = (GAL_GAME_COUNT + PROBE_COLS - 1) / PROBE_COLS;
static constexpr int PROBE_TOP = 18;   // the first row, below the header; the rows are as high as the font
static constexpr int LEGEND_TOP = 215; // above the footer
static_assert(PROBE_TOP + PROBE_ROWS * FONT_CHAR_HEIGHT <= LEGEND_TOP, "the game list must fit above the legend");
static constexpr MenuGfx::Ink FOUND = MenuGfx::TEXT, IN_FLASH = MenuGfx::FOLDER, MISSING = MenuGfx::SOFT,
                              NO_ROOM = MenuGfx::WARN;
static bool probeShown = false;

static void drawProbeScreen()
{
    probeShown = true;
    newPage();
    const ArcadeUi::Drawing d;
    if (!d)
        return;
    ArcadeUi::footer(sdOk ? "Looking for the ROM sets..." : "No SD card found");
    for (int y = LEGEND_TOP; y < LEGEND_TOP + FONT_CHAR_HEIGHT; y++)
    {
        MenuGfx::Canvas::line(y, MenuGfx::BG);
        MenuGfx::Canvas::text(8, LEGEND_TOP, 64, "found", FOUND);
        MenuGfx::Canvas::text(72, LEGEND_TOP, 140, "in flash", IN_FLASH);
        MenuGfx::Canvas::text(148, LEGEND_TOP, 216, "missing", MISSING);
        MenuGfx::Canvas::text(224, LEGEND_TOP, 316, "needs PSRAM", NO_ROOM);
        MenuGfx::Canvas::show();
    }
}

// Game `game` is known: its row, with the other games in it when those are known
// as well. inks: per game what was found, BG for the games still to come.
static void drawProbeResult(int game, const MenuGfx::Ink *inks)
{
    const ArcadeUi::Drawing d;
    if (!probeShown || !d)
        return;
    const int row = game % PROBE_ROWS;
    const int top = PROBE_TOP + row * FONT_CHAR_HEIGHT;
    for (int y = top; y < top + FONT_CHAR_HEIGHT; y++)
    {
        MenuGfx::Canvas::line(y, MenuGfx::BG);
        for (int col = 0, g = row; col < PROBE_COLS && g < GAL_GAME_COUNT; col++, g += PROBE_ROWS)
            if (inks[g] != MenuGfx::BG)
                MenuGfx::Canvas::text(PROBE_X[col], top, PROBE_X[col + 1] - 3, gal_games[g].title, inks[g]);
        MenuGfx::Canvas::show();
    }
}

// the footer becomes the count
static void drawProbeCount(int playable, int supported)
{
    const ArcadeUi::Drawing d;
    if (!probeShown || !d)
        return;
    char line[48];
    snprintf(line, sizeof(line), "%d of %d games can be played", playable, supported);
    ArcadeUi::footer(line);
}

// ---------------------------------------------------------------------------
// ROM loading through FatFs
// ---------------------------------------------------------------------------
static int ffListDir(void *ctx, const char *dir, gal_dir_cb cb, void *arg)
{
    (void)ctx;
    DIR *d = (DIR *)Frens::f_malloc(sizeof(DIR));
    FILINFO *fno = (FILINFO *)Frens::f_malloc(sizeof(FILINFO));
    int ok = 0;
    if (d && fno && f_opendir(d, dir) == FR_OK)
    {
        ok = 1;
        while (f_readdir(d, fno) == FR_OK && fno->fname[0])
            cb(arg, fno->fname, (uint32_t)fno->fsize, (fno->fattrib & AM_DIR) ? 1 : 0);
        f_closedir(d);
    }
    Frens::f_free(fno);
    Frens::f_free(d);
    return ok;
}

static void *ffOpen(void *ctx, const char *path)
{
    (void)ctx;
    FIL *fil = (FIL *)Frens::f_malloc(sizeof(FIL));
    if (fil && f_open(fil, path, FA_READ) == FR_OK)
        return fil;
    Frens::f_free(fil);
    return nullptr;
}

static uint32_t ffSize(void *ctx, void *file)
{
    (void)ctx;
    return (uint32_t)f_size((FIL *)file);
}

static int ffReadAt(void *ctx, void *file, uint32_t ofs, void *buf, uint32_t len)
{
    (void)ctx;
    UINT br = 0;
    if (f_lseek((FIL *)file, ofs) != FR_OK || f_read((FIL *)file, buf, len, &br) != FR_OK)
        return -1;
    return (int)br;
}

static void ffClose(void *ctx, void *file)
{
    (void)ctx;
    f_close((FIL *)file);
    Frens::f_free(file);
}

// The loader's scratch buffers go where f_malloc puts them: PSRAM on the boards
// that have it. Without PSRAM f_malloc is malloc, and the display and audio
// buffers can leave little of the heap (about 13 KB on the Fruit Jam with Disable
// PSRAM), so a 16 KB loose 1942 file, or a zip entry plus the inflate state, would
// make malloc panic. There they come from the free part of the game's SRAM arena,
// and from the heap only when that is full: when a large game is copied into flash.
// The display runs then as well, for the progress screen, so little may be asked for
// there: load_loose() in romload.c needs no buffer.
static void *ffAlloc(void *ctx, uint32_t size)
{
    (void)ctx;
    if (!Frens::isPsramEnabled())
    {
        void *p = gal_scratch_alloc(size);
        if (p)
            return p;
    }
    return Frens::f_malloc(size);
}

static void ffFree(void *ctx, void *p)
{
    (void)ctx;
    if (!gal_scratch_free(p))
        Frens::f_free(p);
}

static const gal_io_t romIo = {nullptr, ffListDir, ffOpen, ffSize, ffReadAt, ffClose, ffAlloc, ffFree};

// ---------------------------------------------------------------------------
// The flash cache (boards without PSRAM).
//
// A large game runs from flash there; see galagino/gal_flash.c. Its set is
// copied the first time it is started: startGame() notes the game in a watchdog
// scratch register and restarts the board, and initAll() runs prepareFlash()
// once the SD card is mounted, before the display starts, so flash is erased
// and programmed with nothing else running. main() then starts the game at
// once. Copying 1942 takes a few seconds; later starts are immediate.
//
// The cache is the flash pico_shared sets aside for roms on such boards, after
// the program (ROM_FILE_ADDR, maxRomSize). maxRomSize comes from the size the
// flash chip itself reports (storage_get_flash_capacity(), from its JEDEC ID),
// not from PICO_FLASH_SIZE_BYTES, which the board header may set lower than the
// chip; CMakeLists.txt sets PICO_FLASH_SIZE_BYTES to 16 MB so that the SDK's
// flash functions accept every offset of a larger chip.
//
// scratch[0..3]: picoGalagino's own (the SDK uses 4..7 to reboot, pico_shared
// 6 and 7 for pico-bootLoader). scratch[1] holds the game, and whether attract
// mode started it, so that attract mode carries on after the copy; scratch[2]
// and [3] where attract mode stands in its round of the games (the seed of the
// shuffle and the position, gal_menu_attract_order()). They survive the
// watchdog restart, also when pico-bootLoader resumes the application, and are
// cleared by a power cycle.
//
// The restart is made with watchdog_enable(): pico-bootLoader resumes the
// application only after that (watchdog_enable_caused_reboot()), and shows its
// own menu after watchdog_reboot(). initAll() would take the same mark for a
// ROM picked in pico_shared's browser and flash the ROM that browser picked
// last, maybe another application's, over the cache; main() clears the mark
// before initAll() (clearRestartMark()).
// ---------------------------------------------------------------------------
static constexpr uint32_t PENDING_COPY_MAGIC = 0x47414c50u; // "GALP"
static constexpr uint32_t PENDING_ATTRACT = 0x80000000u;    // scratch[1]: started by attract mode
static int copiedGame = -1;   // the game copied at this boot, to start at once
static bool copiedAttract = false; // attract mode had started it
static uint32_t copyFound = 0; // its files found
static bool cacheOpen = false;

static int takePendingCopy(bool *attract)
{
    if (watchdog_hw->scratch[0] != PENDING_COPY_MAGIC)
        return -1;
    const uint32_t game = watchdog_hw->scratch[1] & ~PENDING_ATTRACT;
    *attract = (watchdog_hw->scratch[1] & PENDING_ATTRACT) != 0;
    gal_menu_set_attract_order(watchdog_hw->scratch[2], watchdog_hw->scratch[3]);
    watchdog_hw->scratch[0] = 0;
    return game < GAL_GAME_COUNT ? (int)game : -1;
}

// Before initAll(): no restart of picoGalagino is a ROM picked in the browser: not
// the one for a copy into flash, nor the one that applies Disable PSRAM
// (writeFlashParamsToFlash() in pico_shared). Without this, initAll() runs flashrom()
// on a board without PSRAM, with whatever another emulator left in ROMINFOFILE.
static void clearRestartMark()
{
    watchdog_hw->scratch[4] = 0; // the SDK's watchdog_enable() mark
}

static void flashErase(uint32_t offset, uint32_t len)
{
    Frens::flashEraseSafe(offset, len);
}

// The progress screen during a copy (HDMI/HSTX only, see
// Frens::flashProgressBegin()): bytes programmed against the size of the slot.
static uint32_t copyDone = 0;
static uint32_t copyTotal = 0;

static void flashProgram(uint32_t offset, const uint8_t *data, uint32_t len)
{
    Frens::flashProgramSafe(offset, data, len);
    copyDone += len;
    Frens::flashProgressUpdate(copyDone, copyTotal);
}

static void flashCopying(int game)
{
    static bool led = false;
    led = !led;
    Frens::blinkLed(led);
    printf("Copying %s to flash\n", gal_games[game].title);
    copyDone = 0;
    copyTotal = gal_flash_slot_size((gal_game_id_t)game);
    Frens::flashProgressBegin("Copying game to flash memory", gal_games[game].title);
}

static void openFlashCache()
{
#if GALAGINO_FLASH_CACHE_TEST
    // pico_shared leaves these at 0 with PSRAM; place them as it does without
    if (Frens::isPsramEnabled())
    {
        const uint32_t exp = Frens::storage_get_flash_jedec_id() & 0xff;
        ROM_FILE_ADDR = FLASHPARAM_ADDRESS + FLASH_SECTOR_SIZE;
        maxRomSize = (int)(XIP_BASE + (exp < 32 ? (1u << exp) : 0) - FLASH_RESERVED_TOP - ROM_FILE_ADDR);
    }
#else
    if (Frens::isPsramEnabled())
        return;
#endif
    if (cacheOpen || !ROM_FILE_ADDR || maxRomSize <= 0)
        return;
    uintptr_t end = ROM_FILE_ADDR + (uint32_t)maxRomSize;
    if (end > XIP_BASE + 16 * 1024 * 1024) // the most XIP reaches
        end = XIP_BASE + 16 * 1024 * 1024;
    gal_flash_t fl;
    fl.base = (const uint8_t *)ROM_FILE_ADDR;
    fl.offset = (uint32_t)(ROM_FILE_ADDR - XIP_BASE);
    fl.size = (uint32_t)(end - ROM_FILE_ADDR);
    fl.erase = flashErase;
    fl.program = flashProgram;
    fl.copying = flashCopying;
    gal_flash_open(&fl);
    cacheOpen = true;
    printf("Flash cache: %lu KB at 0x%08lx, holds %llx\n", (unsigned long)(fl.size / 1024),
           (unsigned long)ROM_FILE_ADDR, (unsigned long long)gal_flash_games());
}

// initAll()'s pre-video-init task: a game waiting to be copied is copied now.
static void prepareFlash()
{
    openFlashCache();
    const int game = takePendingCopy(&copiedAttract);
    if (game < 0 || !cacheOpen)
        return;
    char dir[48];
    gameDir(game, dir, sizeof(dir));
    const uint64_t t0 = Frens::time_us();
    copyFound = gal_flash_copy((gal_game_id_t)game, &romIo, dir);
    copiedGame = game;
    const bool ok = gal_flash_holds((gal_game_id_t)game);
    Frens::flashProgressEnd(ok);
    printf("Copied %s to flash in %lu ms: %s\n", gal_games[game].title,
           (unsigned long)((Frens::time_us() - t0) / 1000), ok ? "ok" : "FAILED");
}

// Restarts the board to copy the game into flash; see above.
static void __attribute__((noreturn)) copyAndRestart(int game, bool attract)
{
    drawCopyScreen(game);
    sleep_ms(1500); // long enough to read
    watchdog_hw->scratch[1] = (uint32_t)game | (attract ? PENDING_ATTRACT : 0);
    uint32_t seed, pos;
    gal_menu_attract_order(&seed, &pos);
    watchdog_hw->scratch[2] = seed;
    watchdog_hw->scratch[3] = pos;
    watchdog_hw->scratch[0] = PENDING_COPY_MAGIC;
    // watchdog_enable(), not watchdog_reboot(0,0,0), for pico-bootLoader
    watchdog_enable(1, false);
    while (true)
        tight_loop_contents();
}

// The games that can be played: the complete sets on the card, from the zip
// directories (nothing is loaded), and the games in the flash cache, which need
// no card.
static gal_games_t probeGames()
{
    gal_games_t mask = gal_flash_games();
    char dir[48];
    int supported = 0, playable = 0;
    MenuGfx::Ink inks[GAL_GAME_COUNT] = {}; // BG: not looked for yet
    const auto result = [&](int game, MenuGfx::Ink ink) {
        inks[game] = ink;
        drawProbeResult(game, inks);
    };
    for (int g = 0; g < GAL_GAME_COUNT; g++)
    {
        if (!gal_supported((gal_game_id_t)g))
        {
            result(g, MISSING);
            continue;
        }
        supported++;
        if (mask & GAL_GAME_BIT(g))
        {
            printf("%-16s in flash\n", gal_games[g].title);
            result(g, IN_FLASH);
            playable++;
            continue;
        }
        if (!sdOk)
        {
            result(g, MISSING);
            continue;
        }
        if (!gal_available((gal_game_id_t)g))
        {
            printf("%-16s needs PSRAM or a larger flash\n", gal_games[g].title);
            result(g, NO_ROOM);
            continue;
        }
        gameDir(g, dir, sizeof(dir));
        const uint32_t found = gal_probe((gal_game_id_t)g, &romIo, dir);
        const bool complete = gal_set_complete((gal_game_id_t)g, found);
        printf("%-16s %s\n", gal_games[g].title, complete ? "found" : "not found");
        result(g, complete ? FOUND : MISSING);
        if (complete)
        {
            mask |= GAL_GAME_BIT(g);
            playable++;
        }
    }
    drawProbeCount(playable, supported);
    return mask;
}

// ---------------------------------------------------------------------------
// High scores: a file per game, GAMESAVEDIR/GALAGINO/<folder>.HI, the bytes
// the core reports (galagino.h). Read after a start or reset; written when the
// core reports a change (it looks every 5 seconds), and before the game is
// left, reset or the settings menu opens (which can restart the board).
// ---------------------------------------------------------------------------
#define HISCOREDIR GAMESAVEDIR "/GALAGINO"
static uint8_t hiscoreBuf[GAL_HISCORE_MAX];

static void hiscorePath(char *buf, size_t n, int game)
{
    snprintf(buf, n, HISCOREDIR "/%s.HI", gal_games[game].folder);
}

static void hiscoreLoad()
{
    const int game = gal_running();
    const int size = gal_hiscore_size();
    if (game < 0 || !size || !sdOk)
        return;
    char path[48];
    hiscorePath(path, sizeof(path), game);
    FIL *fil = (FIL *)Frens::f_malloc(sizeof(FIL));
    UINT br = 0;
    if (fil && f_open(fil, path, FA_READ) == FR_OK)
    {
        if (f_size(fil) == (FSIZE_t)size && f_read(fil, hiscoreBuf, size, &br) == FR_OK && (int)br == size)
        {
            gal_hiscore_load(hiscoreBuf);
            printf("High scores read from %s\n", path);
        }
        f_close(fil);
    }
    Frens::f_free(fil);
}

static void hiscoreSave()
{
    const int game = gal_running();
    const int size = gal_hiscore_size();
    if (game < 0 || !size || !sdOk)
        return;
    f_mkdir(GAMESAVEDIR);
    f_mkdir(HISCOREDIR);
    char path[48];
    hiscorePath(path, sizeof(path), game);
    FIL *fil = (FIL *)Frens::f_malloc(sizeof(FIL));
    UINT bw = 0;
    if (fil && f_open(fil, path, FA_WRITE | FA_CREATE_ALWAYS) == FR_OK)
    {
        f_write(fil, hiscoreBuf, size, &bw);
        f_close(fil);
    }
    Frens::f_free(fil);
    printf("High scores %s %s\n", (int)bw == size ? "saved to" : "NOT saved to", path);
}

// Before the game is left or reset: the table as it is now.
static void hiscoreFlush()
{
    if (gal_running() >= 0 && gal_hiscore_flush(hiscoreBuf))
        hiscoreSave();
}

// ---------------------------------------------------------------------------
// The DIP switches: rows of the settings menu while a game that has a table runs
// (menuSetEmulatorOptions in menu.h, the tables in the core), kept in a file per
// game beside its high scores, GAMESAVEDIR/GALAGINO/<folder>.DIP. Saving a change
// restarts the game, which then sees the switches from its start. The menu stops
// the game while it is open, so the rows edit the ports the game reads directly.
// ---------------------------------------------------------------------------
static const gal_dip_t *dips = nullptr;
static int ndips = 0;
static bool dipsChanged = false;
static MenuEmulatorOption dipOptions[MENU_MAX_EMULATOR_OPTIONS];

static void dipPath(char *buf, size_t n, int game)
{
    snprintf(buf, n, HISCOREDIR "/%s.DIP", gal_games[game].folder);
}

static void saveDips()
{
    if (!sdOk)
        return;
    f_mkdir(GAMESAVEDIR);
    f_mkdir(HISCOREDIR);
    char path[48];
    dipPath(path, sizeof(path), gal_running());
    FIL *fil = (FIL *)Frens::f_malloc(sizeof(FIL));
    const bool ok = fil && dipFileSave(fil, path, dips, ndips, gal_dip_ports());
    Frens::f_free(fil);
    printf("DIP switches %s %s\n", ok ? "saved to" : "NOT saved to", path);
}

template <int K>
static int dipGet()
{
    return gal_dip_choice(&dips[K], gal_dip_ports());
}

// Called for every row on SAVE, in order. The file is written at the last row,
// not when the menu returns: saving a change of the clock or of Disable PSRAM
// restarts the board from within the menu, after these calls.
template <int K>
static void dipSet(int choice)
{
    uint8_t *ports = gal_dip_ports();
    const uint8_t was = ports[dips[K].port];
    gal_dip_select(&dips[K], ports, choice);
    if (ports[dips[K].port] != was)
        dipsChanged = true;
    if (K == ndips - 1 && dipsChanged)
        saveDips();
}

static int (*const dipGets[MENU_MAX_EMULATOR_OPTIONS])(void) = {
    dipGet<0>, dipGet<1>, dipGet<2>, dipGet<3>, dipGet<4>, dipGet<5>, dipGet<6>, dipGet<7>,
};
static void (*const dipSets[MENU_MAX_EMULATOR_OPTIONS])(int) = {
    dipSet<0>, dipSet<1>, dipSet<2>, dipSet<3>, dipSet<4>, dipSet<5>, dipSet<6>, dipSet<7>,
};

// After gal_start: the rows of the game. The ports hold the game's defaults, for
// DEFAULT to select, until the choices kept for it are read.
static void startDips()
{
    ndips = gal_dip_rows(&dips);
    if (ndips > MENU_MAX_EMULATOR_OPTIONS)
        ndips = MENU_MAX_EMULATOR_OPTIONS;
    dipsChanged = false;
    if (!ndips)
        return;
    uint8_t *ports = gal_dip_ports();
    for (int k = 0; k < ndips; k++)
        dipOptions[k] = {dips[k].label, dips[k].help, dips[k].count, dips[k].names,
                         gal_dip_choice(&dips[k], ports), dipGets[k], dipSets[k]};
    if (sdOk)
    {
        char path[48];
        dipPath(path, sizeof(path), gal_running());
        FIL *fil = (FIL *)Frens::f_malloc(sizeof(FIL));
        if (fil && dipFileLoad(fil, path, dips, ndips, ports))
            printf("DIP switches read from %s\n", path);
        Frens::f_free(fil);
    }
    menuSetEmulatorOptions(dipOptions, ndips);
}

static void enterMenu()
{
    menuSetEmulatorOptions(nullptr, 0); // the DIP switches are those of a running game
    gal_stop();
    if (!installed)
    {
        // after a game that could not be copied into flash, say
        state = State::NoGames;
        drawNoGamesScreen();
        return;
    }
    gal_menu_init(installed, lastGame);
    state = State::Menu;
}

// attract: the game menu started it by itself (see GALAGINO_ATTRACT_SECONDS)
static void startGame(int game, bool attract)
{
    lastGame = game;
    attractGame = attract;
    attractFrames = 0;
    if (gal_needs_copy((gal_game_id_t)game) && gal_flash_room((gal_game_id_t)game) && sdOk)
        copyAndRestart(game, attract);
    char dir[48];
    gameDir(game, dir, sizeof(dir));
    printf("Starting %s from %s\n", gal_games[game].title, dir);
    const uint64_t t0 = Frens::time_us();
    const uint32_t found = gal_start((gal_game_id_t)game, &romIo, dir);
    printf("  %s in %lu ms, arena %lu of %lu bytes, PSRAM %lu of %lu bytes\n",
           gal_running() == game ? "started" : "FAILED", (unsigned long)((Frens::time_us() - t0) / 1000),
           (unsigned long)gal_arena_peak(), (unsigned long)gal_arena_size(), (unsigned long)gal_psram_peak(),
           (unsigned long)gal_psram_size());
    if (gal_running() == game)
    {
        startDips();
        hiscoreLoad();
        state = State::Game;
        return;
    }
    drawFailedScreen(game, found);
    state = State::Failed;
}

// ---------------------------------------------------------------------------
// Audio: one frame of mono samples to whichever sink is active.
//
// The machine renders a frame's 735 samples in one go, after the frame has
// run. Pushed as a burst into a sink with nothing queued in front of it, the
// sink runs dry just before the next burst arrives and plays a short gap on
// every frame (PicoDVI fills it with silence, the I2S DMA stops): a buzz at
// the frame rate. So the PicoDVI and I2S rings keep a cushion of
// AUDIO_CUSHION samples queued in front of each frame's burst:
//   - when the sink has drained (at start-up, after the settings menu, after a
//     slow frame), the cushion is refilled with silence, once;
//   - when the level has drifted more than AUDIO_TRIM_BAND away from the
//     cushion, the frame pushes one sample less or one more. That matches the
//     sink's clock to the emulated one: one sample per frame is 1360 ppm, far
//     more than the two clocks differ.
// The HSTX data-island queue plays its packets on the clock that also paces
// the frames (see paceFrame()), so it needs no trim. It drops what goes over
// its high watermark of 800 samples, little more than a frame, so it only gets
// a small cushion: HSTX_CUSHION samples when it has run dry.
//
// A frame's sound is pushed at the start of the next frame, right after the
// pace, not when the machine has made it: the time the machine takes varies
// from frame to frame, the start of a frame does not. That keeps the bursts a
// frame apart, which the small HSTX cushion relies on.
//
// Runs from SRAM (noinline, or it would be folded into the flash-resident
// caller). From pico-mooncresta.
// ---------------------------------------------------------------------------
#define AUDIO_CUSHION 512   // ~12 ms
#define AUDIO_TRIM_BAND 192 // drift tolerated before a frame is trimmed
#define HSTX_CUSHION 32     // ~0.7 ms, 8 packets

#if HSTX
// Whether the HDMI queue has run dry, for HSTX_CUSHION. On a board whose sound goes only to
// the PWM output (the PicoPocket handhelds: an SPI LCD without an I2S DAC),
// hstx_di_queue_get_level() is always 0, and a cushion in every frame would leave a gap of
// silence in the sound each frame; there the PWM ring's own level stands in for it.
static inline bool hdmiQueueEmpty()
{
#if FRENS_LCD && !EXT_AUDIO_IS_ENABLED && PWM_AUDIO_IS_ENABLED
    return pwm_audio_queued_frames() == 0;
#else
    return hstx_di_queue_get_level() == 0;
#endif
}
#endif

static inline int16_t applyGain(int x, int gainQ8)
{
    int32_t v = (x * gainQ8) >> 8;
    if (v > 32767)
        v = 32767;
    else if (v < -32768)
        v = -32768;
    return (int16_t)v;
}

// The two ring sinks: the I2S DAC (ext) or, on PicoDVI, the HDMI audio ring.
static inline int ringQueued(bool ext)
{
#if EXT_AUDIO_IS_ENABLED
    if (ext)
        return I2S_AUDIO_RING_SIZE - 1 - EXT_AUDIO_GET_FREE();
#endif
#if !HSTX
    return (int)dvi_->getAudioRingBuffer().getFullReadableSize();
#else
    return 0;
#endif
}

static inline void ringPut(bool ext, int16_t s)
{
#if EXT_AUDIO_IS_ENABLED
    if (ext)
    {
        EXT_AUDIO_ENQUEUE_SAMPLE(s, s);
        return;
    }
#endif
#if !HSTX
    auto &ring = dvi_->getAudioRingBuffer();
    if (ring.getWritableSize() == 0)
        return; // full: dropped
    *ring.getWritePointer() = {s, s};
    ring.advanceWritePointer(1);
#endif
}

static void __noinline __not_in_flash_func(pushAudio)(const int16_t *buf, int n)
{
    const bool mute = !settings.flags.audioEnabled;

#if EXT_AUDIO_IS_ENABLED
#if HSTX
    const bool ext = settings.flags.useExtAudio || Frens::isHeadPhoneJackConnected();
#else
    const bool ext = settings.flags.useExtAudio;
#endif
#else
    const bool ext = false;
#endif

#if HSTX
    if (!ext)
    {
        if (hdmiQueueEmpty())
        {
            for (int i = 0; i < HSTX_CUSHION; i++)
                hstx_push_audio_sample(0, 0);
        }
        for (int i = 0; i < n; i++)
        {
            int16_t s = mute ? 0 : buf[i];
#if ENABLE_VU_METER
            if (settings.flags.enableVUMeter)
                addSampleToVUMeter(s);
#endif
            int16_t g = applyGain(s, DVI_AUDIO_GAIN_Q8);
            hstx_push_audio_sample(g, g);
        }
        return;
    }
#endif

    // the cushion and the drift trim, see above
    const int queued = ringQueued(ext);
    int repeat = 0;
    if (queued < AUDIO_CUSHION / 4)
    {
        for (int i = queued; i < AUDIO_CUSHION; i++)
            ringPut(ext, 0);
    }
    else if (queued > AUDIO_CUSHION + AUDIO_TRIM_BAND)
    {
        n--;
    }
    else if (queued < AUDIO_CUSHION - AUDIO_TRIM_BAND)
    {
        repeat = 1;
    }

    int16_t s = 0;
    for (int i = 0; i < n; i++)
    {
        s = mute ? 0 : buf[i];
#if ENABLE_VU_METER
        if (settings.flags.enableVUMeter)
            addSampleToVUMeter(s);
#endif
        ringPut(ext, applyGain(s, ext ? EXT_AUDIO_GAIN_Q8 : DVI_AUDIO_GAIN_Q8));
    }
    if (repeat)
        ringPut(ext, applyGain(s, ext ? EXT_AUDIO_GAIN_Q8 : DVI_AUDIO_GAIN_Q8));
}

// ---------------------------------------------------------------------------
// Video: draw the frame the machine finished last (or the menu), plus the FPS
// digits. Called right after the frame pace returns, i.e. at the start of
// output VBLANK, so the single-buffered framebuffer is rewritten ahead of
// scan-out.
//
// The borders are painted only when they need it: at the first frame, when the
// orientation changes, after the settings menu or an error screen has drawn
// over the screen, and when the FPS counter is switched off. The counter lives
// in the border, so it is overwritten in place every frame instead of being
// cleared and redrawn.
// ---------------------------------------------------------------------------
static bool bordersValid = false;
static int bordersOrient = -1;
static bool fpsShown = false;

#if GALAGINO_FRAME_STATS
#include "hardware/structs/m33.h"
#include "hardware/clocks.h"

// gal_internal.h's profiling: cycles per part of a frame, from the DWT cycle
// counter
extern "C" uint32_t gal_prof[8];
extern "C" uint32_t gal_cycles(void)
{
    return m33_hw->dwt_cyccnt;
}

static void statsStartCounter()
{
    m33_hw->demcr |= M33_DEMCR_TRCENA_BITS;
    m33_hw->dwt_ctrl |= M33_DWT_CTRL_CYCCNTENA_BITS;
}

static struct
{
    uint32_t frames, emu_sum, emu_max, draw_sum, draw_max;
    uint32_t idle_sum, idle_min, late; // paceFrame(): the wait for the display
} stats = {0, 0, 0, 0, 0, 0, UINT32_MAX, 0};

static void statsAdd(uint32_t emu, uint32_t draw)
{
    stats.emu_sum += emu;
    stats.draw_sum += draw;
    if (emu > stats.emu_max)
        stats.emu_max = emu;
    if (draw > stats.draw_max)
        stats.draw_max = draw;
    if (++stats.frames == 300)
    {
        printf("frame stats: emulate %lu us (max %lu), draw %lu us (max %lu), %lu fps\n",
               (unsigned long)(stats.emu_sum / stats.frames), (unsigned long)stats.emu_max,
               (unsigned long)(stats.draw_sum / stats.frames), (unsigned long)stats.draw_max, (unsigned long)fps);
        // the parts, in us a frame: run_slice, sound, then the game's own
        const uint32_t mhz = clock_get_hz(clk_sys) / 1000000;
        printf("  idle us: avg %lu min %lu, late frames %lu\n", (unsigned long)(stats.idle_sum / stats.frames),
               (unsigned long)stats.idle_min, (unsigned long)stats.late);
        printf("  parts us:");
        for (int i = 0; i < 8; i++)
        {
            printf(" %lu", (unsigned long)(gal_prof[i] / mhz / stats.frames));
            gal_prof[i] = 0;
        }
        printf("\n");
#if !HSTX
        // core1 on the tall canvas: its wait for a free TMDS buffer, which is
        // its spare time, and the lines shown without one (red). Running totals.
        static uint32_t lastWait = 0, lastMissed = 0;
        const uint32_t wait = dvi_->getRowsWaitUs(), missed = dvi_->getMissedLines();
        printf("  core1 on %dx%d: wait us %lu a frame, missed lines %lu\n", fbWidth, fbHeight,
               (unsigned long)((wait - lastWait) / stats.frames), (unsigned long)(missed - lastMissed));
        lastWait = wait;
        lastMissed = missed;
#endif
        memset(&stats, 0, sizeof(stats));
        stats.idle_min = UINT32_MAX;
    }
}
#endif

static uint32_t lastDrawUs = 0;

static void __noinline __not_in_flash_func(presentFrame)()
{
    if (state != State::Menu && state != State::Game)
        return;
    const uint64_t t0 = Frens::time_us();
    gal_orient_t orient = (gal_orient_t)settings.flags.tateMode;
    const bool showFps = settings.flags.displayFrameRate;

    // Tate off: the tall canvas. Also follows the height of the picture from
    // one game to the next. A game for a horizontal monitor (Track & Field) is
    // shown unturned on the 320x240 canvas, whatever Tate mode says.
    if (setTallCanvas(orient == GAL_ORIENT_UPRIGHT && !gal_landscape()))
        bordersValid = false;
    if (fbWidth != SCREENWIDTH)
        orient = GAL_ORIENT_UPRIGHT_FULL;

    const bool borders = !bordersValid || orient != bordersOrient || (fpsShown && !showFps);
    // On an SPI LCD (FRENS_LCD) the menu is drawn only once the panel has the last frame, so it
    // does not tear while it scrolls. Elsewhere display_frame_begin() is always true.
    const bool menuFrame = state == State::Menu && (borders || gal_menu_dirty());
    if (menuFrame && !display_frame_begin())
        return;

    bool repaint = false;
    if (borders)
    {
        gal_render_borders(orient, fbLine(0), fbWidth);
        bordersValid = true;
        bordersOrient = orient;
        repaint = true;
    }
    fpsShown = showFps;

    if (state == State::Menu)
        gal_menu_render(orient, fbLine(0), fbWidth, repaint);
    else
        gal_render(orient, fbLine(0), fbWidth);

    if (showFps)
    {
        char s[3] = {(char)('0' + (fps / 10) % 10), (char)('0' + fps % 10), 0};
        // In the left border: one cell in from the corner a TV that overscans
        // cuts off when upright (48 px), at its edge in tate (16 px) and in the
        // 16-px column of the tall canvas (64 px in from the screen edge).
        overlayText(orient == GAL_ORIENT_UPRIGHT ? 1 : 0, 1, s, rgb(255, 255, 255), rgb(0, 0, 0));
    }
    if (menuFrame)
        display_frame_end();
    lastDrawUs = (uint32_t)(Frens::time_us() - t0);
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------

// One GPIO port's pad in io::GamePadState button bits; see pico-outrun's
// nespadGameBits() for why the pad type is read as "SNES or not".
static uint32_t nespadGameBits(uint16_t n, uint8_t type)
{
    typedef io::GamePadState::Button B;
    uint32_t b = 0;
    if (n & (1u << 2)) b |= B::SELECT;
    if (n & (1u << 3)) b |= B::START;
    if (n & (1u << 4)) b |= B::UP;
    if (n & (1u << 5)) b |= B::DOWN;
    if (n & (1u << 6)) b |= B::LEFT;
    if (n & (1u << 7)) b |= B::RIGHT;
    if (type != NESPAD_TYPE_SNES)
    {
        if (n & (1u << 0)) b |= B::A;
        if (n & (1u << 1)) b |= B::B;
    }
    else
    {
        if (n & (1u << 0)) b |= B::B;
        if (n & (1u << 1)) b |= B::Y;
        if (n & (1u << 8)) b |= B::A;
        if (n & (1u << 9)) b |= B::X;
    }
    return b;
}

// A pad's buttons by role, named as a pad with four face buttons has them in
// the SNES button layout: Y fires, B is the game's second button or fires as
// well, A and X fire (see mapInputs()). As they are for a pad with four face
// buttons in the SNES button layout (snesLayout); else B plays Y, A plays B and
// Y plays A, so that a NES pad or a keyboard fires with B and has the second
// button on A. X stays X.
static uint32_t padRoles(uint32_t bits, bool snesLayout)
{
    typedef io::GamePadState::Button B;
    if (snesLayout)
        return bits;
    uint32_t r = bits & ~(uint32_t)(B::A | B::B | B::Y);
    if (bits & B::B)
        r |= B::Y;
    if (bits & B::A)
        r |= B::B;
    if (bits & B::Y)
        r |= B::A;
    return r;
}

// Every pad source merged into one: the games are played by one player at a
// time (two players take turns on the same controls). Returns the pads' own
// buttons (coin, start, the menus); *roles gets the same by role, which the
// game plays (padRoles(): the Button Layout setting applies to the pads with
// four face buttons). *pad2 is the second USB pad, for its START.
static uint32_t readPads(uint16_t wii, uint32_t *pad2, uint32_t *roles)
{
    typedef io::GamePadState::Button B;
    const bool snesLayout = settings.flags.snesButtonLayout;
    uint32_t b = 0, g = 0;
    // One pad: its buttons, and the same by role.
    auto add = [&b, &g, snesLayout](uint32_t buttons, bool fourFaceButtons) {
        b |= buttons;
        g |= padRoles(buttons, snesLayout && fourFaceButtons);
    };
    auto &gp = io::getCurrentGamePadState(0);
    if (gp.connected)
        add(gp.buttons, gp.snesFaceButtons);
    auto &gp2 = io::getCurrentGamePadState(1);
    *pad2 = gp2.connected ? gp2.buttons : 0;
#if NES_PIN_CLK != -1
    add(nespadGameBits(nespad_states_ext[0], nespad_padtype[0]), nespad_padtype[0] == NESPAD_TYPE_SNES);
#endif
#if NES_PIN_CLK_1 != -1
    add(nespadGameBits(nespad_states_ext[1], nespad_padtype[1]), nespad_padtype[1] == NESPAD_TYPE_SNES);
#endif
    // The handheld's own buttons (HW_CONFIG 20, FRENS_GPIO_GAMEPAD): player 1, with two face
    // buttons, as a NES pad. 0 on a board without them.
    add(io::readGpioGamePad(), false);
    uint32_t w = 0;
    if (wii & (1u << 0)) w |= B::A;
    if (wii & (1u << 1)) w |= B::B;
    if (wii & (1u << 2)) w |= B::SELECT;
    if (wii & (1u << 3)) w |= B::START;
    if (wii & (1u << 4)) w |= B::UP;
    if (wii & (1u << 5)) w |= B::DOWN;
    if (wii & (1u << 6)) w |= B::LEFT;
    if (wii & (1u << 7)) w |= B::RIGHT;
    if (wii & (1u << 8)) w |= B::X;
    if (wii & (1u << 9)) w |= B::Y;
    add(w, true); // the Wii Classic controller has four, as pico-infonesPlus takes it
    *roles = g;
    return b;
}

// Maps the pad onto the cabinet. The face buttons go by role (padRoles()),
// named as a pad with four face buttons has them in the SNES button layout:
//   d-pad       joystick
//   Y           fire
//   B           the game's second button (gal_has_extra_button: 1942's loop),
//               else fire as well
//   A or X      fire, or the third button of a game that has one, which L, R and
//               C are as well (gal_third_button(): Track & Field's jump)
// A NES pad or a keyboard plays Y on its B and B on its A, so B fires and A is
// the second button; so does a pad with four in the NES button layout (the
// Button Layout setting, NES by default), which fires with its Y as well.
//
// A pad with two face buttons has no third one. Where the d-pad is free the core
// takes UP for it; where it is not (Super Basketball's pass), B and A together
// are the third button, and do not play as themselves.
//
// Y and B, when they fire, each have their own rapid fire setting, named for a
// NES pad: Rapid Fire on B for Y, on A for B. So one of them can fire single
// shots and the other automatically. A and X fire single shots.
//
// The rest goes by the pad's own buttons:
//   SELECT      coin            START     1 player   START on a second USB pad: 2 players
//
// SELECT doubles as the modifier of SELECT+START (settings menu), so the coin
// is inserted when SELECT is released, and only if no other button was pressed
// while it was held. A coin switch is a pulse; it is held for a few frames.
//
// START + A toggles the frame rate display, as in the sibling emulators. While
// START is held, the face buttons, which may play A on another role, do not
// play.
static bool selectUsedAsModifier = false;
static uint32_t prevButtons = 0;
static int coinFrames = 0;

// Around the settings menu: its SELECT+START never reaches mapInputs(), and it
// returns with buttons still held (SELECT+START again, which quits the game,
// or the A that chose an option). Those count as seen and SELECT as used as a
// modifier, so releasing them inserts no coin and toggles nothing; a coin would
// also count as a press in the game menu and switch its attract mode off.
static void resetInputs()
{
    selectUsedAsModifier = true;
    prevButtons = ~0u;
    coinFrames = 0;
}

static uint16_t mapInputs(uint32_t buttons, uint32_t roles, uint32_t pad2)
{
    typedef io::GamePadState::Button B;
    static uint32_t frame = 0;
    frame++;
    const uint32_t pushed = buttons & ~prevButtons;

    if ((buttons & B::START) && (pushed & B::A))
        settings.flags.displayFrameRate = !settings.flags.displayFrameRate;

    if (buttons & B::SELECT)
    {
        if (buttons & ~(uint32_t)B::SELECT)
            selectUsedAsModifier = true;
    }
    else if (prevButtons & B::SELECT)
    {
        if (!selectUsedAsModifier)
            coinFrames = 6;
        selectUsedAsModifier = false;
    }
    prevButtons = buttons;

    uint16_t in = 0;
    if (coinFrames > 0)
    {
        coinFrames--;
        in |= GAL_BTN_COIN;
    }
    if (buttons & B::SELECT)
        return in; // a modifier combination, not game input

    if (buttons & B::START)
        in |= GAL_BTN_START;
    if (pad2 & B::START)
        in |= GAL_BTN_START2;
    if (buttons & B::LEFT)
        in |= GAL_BTN_LEFT;
    if (buttons & B::RIGHT)
        in |= GAL_BTN_RIGHT;
    if (buttons & B::UP)
        in |= GAL_BTN_UP;
    if (buttons & B::DOWN)
        in |= GAL_BTN_DOWN;

    // The face buttons by role, none while START is held (START + A toggles
    // the frame rate)
    uint32_t g = roles;
    if (buttons & B::START)
        g &= ~(uint32_t)(B::A | B::B | B::X | B::Y);

    // Rapid fire: 4 frames pressed, 4 released. Only in a game: in the game
    // menu every pulse would be a new press of fire, which starts a game.
    const bool rapidPhase = gal_running() < 0 || (frame & 4) != 0;
    if (const int third = gal_running() >= 0 ? gal_third_button((gal_game_id_t)gal_running()) : 0)
    {
        const uint32_t both = B::Y | B::B, others = B::A | B::X | B::L | B::R | B::C;
        const bool chord = third == GAL_THIRD_CHORD && (g & both) == both;
        if (chord || (g & others))
            in |= GAL_BTN_EXTRA2;
        g &= ~(others | (chord ? both : 0));
    }
    if (((g & B::Y) && (!settings.flags.rapidFireOnB || rapidPhase)) || (g & (B::A | B::X)))
        in |= GAL_BTN_FIRE;
    if (g & B::B)
    {
        if (gal_running() >= 0 && gal_has_extra_button((gal_game_id_t)gal_running()))
            in |= GAL_BTN_EXTRA;
        else if (!settings.flags.rapidFireOnA || rapidPhase)
            in |= GAL_BTN_FIRE;
    }
    return in;
}

// ---------------------------------------------------------------------------
// Wii Classic controller (I2C).
//
// initAll() tries it once at boot, except on WIIPAD_DELAYED_START boards
// without a TLV320 DAC (Murmulator M2), where pico_shared leaves it to its
// menus, and this game never shows the ROM browser. A pad plugged in after
// boot is not picked up on any board either. So it is started here before the
// game, and retried about once a second while no pad answers. A retry without
// a pad costs about 0.3 ms; finding one stalls once for 200 ms (the pad's own
// init delays). From pico-mooncresta.
// ---------------------------------------------------------------------------
#if WII_PIN_SDA >= 0 and WII_PIN_SCL >= 0
static void wiipadPoll()
{
    static int frames = 0;
    if (wiipad_is_connected() || ++frames < 60)
        return;
    frames = 0;
    wiipad_begin();
}
#endif

// ---------------------------------------------------------------------------
// Frame pacing: one game frame per displayed frame, from the display's frame
// counter.
//
// The sound is made at 735 samples a frame, so this is what keeps it at 44.1
// kHz: the HDMI audio packets are clocked from the same 60 Hz display.
// pico_shared's PaceFrames60fps() does not fit either back-end: on HSTX it
// paces at the PC Engine's 59.83 Hz, 0.3% fewer samples than HDMI plays and
// more than the I2S trim in pushAudio() can make up, so both ran dry every few
// seconds; on PicoDVI it busy-waits for core1's vsync flag, which core0 misses
// about half the time.
//
// A frame that overruns a displayed frame is caught up by starting the next
// one at once, so no sound is lost; one more than a frame behind, the missed
// frames are dropped.
// ---------------------------------------------------------------------------
static inline uint32_t displayFrameCounter()
{
    return Frens::Video::frameCount();
}

static void paceFrame(bool init)
{
    static uint32_t target = 0;
    if (init)
    {
        target = displayFrameCounter();
        return;
    }
    target++;
    const int32_t lag = (int32_t)(displayFrameCounter() - target);
#if GALAGINO_FRAME_STATS
    const uint64_t w0 = Frens::time_us();
#endif
    if (lag < 0)
    {
        while ((int32_t)(displayFrameCounter() - target) < 0)
            __compiler_memory_barrier(); // the counter is advanced by core1
    }
    else if (lag > 0)
    {
        target = displayFrameCounter();
#if GALAGINO_FRAME_STATS
        stats.late++;
#endif
    }
#if GALAGINO_FRAME_STATS
    const uint32_t idle = (uint32_t)(Frens::time_us() - w0);
    stats.idle_sum += idle;
    if (idle < stats.idle_min)
        stats.idle_min = idle;
#endif
}

// Attract mode, after a game has run its time: back to the game menu, the game
// just played selected, which runs on to another game at random.
static void attractNext()
{
    printf("Attract mode: next game\n");
    hiscoreFlush();
#if FRENS_ATTRACT_APP
    // Started by pico-bootLoader's attract mode: the next one is the loader's
    // pick, possibly another application.
    if (Frens::attractActive())
        Frens::attractNext();
#endif
    attractGame = false;
    enterMenu();
    if (state == State::Menu)
        gal_menu_attract_now();
    bordersValid = false;
    paceFrame(true);
}

// ---------------------------------------------------------------------------
// Once per frame
// ---------------------------------------------------------------------------
static bool menuWaitRelease = false; // the game menu waits until all buttons are up

// What the game menu gets, by the buttons' names as in the other emulators'
// lists: A plays, whatever the role of A in the games, and so does START. The
// other face buttons only stop attract mode. The sound of the buttons, too.
static uint16_t menuInputs(uint16_t in, uint32_t buttons, uint32_t pad2)
{
    typedef io::GamePadState::Button B;
    static uint16_t last = 0;
    in &= ~(uint16_t)(GAL_BTN_FIRE | GAL_BTN_EXTRA);
    if (!(buttons & B::SELECT)) // SELECT with a button is a combination
    {
        if (buttons & B::A)
            in |= GAL_BTN_FIRE;
        if (buttons & (B::B | B::X | B::Y))
            in |= GAL_BTN_EXTRA;
    }
    if (menuWaitRelease)
    {
        menuWaitRelease = (buttons | pad2) != 0;
        in = 0;
    }
    const uint16_t pressed = in & ~last;
    last = in;
    menuClicks(pressed & (GAL_BTN_UP | GAL_BTN_DOWN | GAL_BTN_LEFT | GAL_BTN_RIGHT),
               pressed & (GAL_BTN_FIRE | GAL_BTN_START));
    return in;
}

static void processPerFrame()
{
    paceFrame(false);

    // the sound of the frame made last time round; see pushAudio()
    if (audioPending)
    {
        pushAudio(audioBuf, SAMPLES_PER_FRAME);
        audioPending = false;
    }

    presentFrame();

    Frens::pollHeadPhoneJack();

#if ENABLE_VU_METER
    // Fruit Jam Button 2 toggles the VU meter, as in the sibling emulators.
    if (isVUMeterToggleButtonPressed())
    {
        settings.flags.enableVUMeter = !settings.flags.enableVUMeter;
        FrensSettings::savesettings();
        turnOffAllLeds();
    }
#endif

    nespad_read_start();
    uint32_t count = Frens::Video::frameCount();
    Frens::blinkLed((count >> 5) & 1);
    nespad_read_finish();

    tuh_task();
    uint16_t wii = 0;
#if WII_PIN_SDA >= 0 and WII_PIN_SCL >= 0
    wiipadPoll();
    wii = wiipad_read(); // boards without the Wii port do not link wiipad at all
#endif

    uint32_t pad2 = 0, roles = 0;
    uint32_t buttons = readPads(wii, &pad2, &roles);

    // only when pressed, not while still held from the settings menu itself
    const uint32_t settingsCombo = io::GamePadState::Button::SELECT | io::GamePadState::Button::START;
    if ((buttons & settingsCombo) == settingsCombo && (prevButtons & settingsCombo) != settingsCombo)
        showSettings = true;

    if (showSettings)
    {
        showSettings = false;
        attractGame = false; // someone is at the board
        resetInputs();
        hiscoreFlush(); // the settings menu can restart the board
        g_settings_visibility =
            (state == State::Game) ? g_settings_visibility_galagino_game : g_settings_visibility_galagino_menu;
        menuCanvas(); // the settings menu draws on the 320x240 canvas
        int rval = showSettingsMenu(true);

        // menu.cpp saves only down the SAVE path; `settings` only ever holds
        // committed values, so writing again can never persist a cancelled edit.
        FrensSettings::savesettings();
        scaleMode8_7_ = Frens::applyScreenMode(settings.screenMode);
        Frens::setVolume(settings.volumeLevel);

        // Without a game there is nothing to return to. Reboot, so a set just
        // copied onto the card in USB drive mode is picked up.
        if (state == State::NoGames)
        {
            printf("Rebooting to look for the ROM sets again...\n");
            watchdog_reboot(0, 0, 0);
            while (true)
                tight_loop_contents();
        }
        if (state == State::Game)
        {
            const bool newDips = dipsChanged;
            dipsChanged = false;
            if (rval == 3) // Quit game: back to the game menu
                enterMenu();
            else if (rval == 5 || newDips) // Reset Game, or the DIP switches changed
            {
                gal_reset();
                hiscoreLoad();
            }
        }
        else if (state == State::Failed)
        {
            enterMenu(); // the settings menu covered the reason; go back
        }
        bordersValid = false; // the menu drew over the whole screen
        menuWaitRelease = true; // the button that closed it does not start a game
        paceFrame(true);
        lastFrameUs = Frens::time_us();
        return;
    }

    uint16_t in = mapInputs(buttons, roles, pad2);
    // Without a game, SELECT pressed and let go alone (a coin in a game) opens
    // the settings menu too, as in the other emulators' lists.
    if (state != State::Game && (in & GAL_BTN_COIN))
    {
        showSettings = true;
        return;
    }
#ifdef GALAGINO_AUTOSTART
    {
        // profiling builds: a coin after 15 s (the longest boot, Xevious's, is
        // over by then), a start, then fire and steer
        static uint32_t frame;
        frame++;
        if (frame >= 900 && frame < 905)
            in |= GAL_BTN_COIN;
        if (frame >= 1000 && frame < 1005)
            in |= GAL_BTN_START;
        if (frame >= 1100)
        {
            if (frame & 8)
                in |= GAL_BTN_FIRE;
            in |= ((frame / 64) & 1) ? GAL_BTN_LEFT : GAL_BTN_RIGHT;
            if ((frame / 128) & 1)
                in |= GAL_BTN_UP;
        }
    }
#endif
    switch (state)
    {
    case State::Game:
    {
        if (attractGame)
        {
            if (buttons | pad2)
            {
                attractGame = false; // a player took over
                printf("Attract mode off\n");
            }
            else if (GALAGINO_ATTRACT_SECONDS > 0 && ++attractFrames >= GALAGINO_ATTRACT_SECONDS * 60u)
            {
                attractNext();
                break;
            }
        }
        const uint64_t t0 = Frens::time_us();
        gal_run_frame(in, audioBuf, SAMPLES_PER_FRAME);
#if GALAGINO_FRAME_STATS
        statsAdd((uint32_t)(Frens::time_us() - t0), lastDrawUs);
#else
        (void)t0;
#endif
        audioPending = true;
        if (gal_hiscore_poll(hiscoreBuf))
            hiscoreSave();
        break;
    }
    case State::Menu:
    {
        in = menuInputs(in, buttons, pad2);
        const int game = gal_menu_frame(in);
        if (game >= 0)
        {
            // a start without any button held is attract mode's: any button
            // stops its pick before it is made
            if (!in)
                printf("Attract mode: %s\n", gal_games[game].title);
            startGame(game, !in);
            bordersValid = false;
            paceFrame(true);
        }
        break;
    }
    case State::Failed:
        ArcadeUi::settingsLine();
        if (buttons | pad2)
            attractGame = false;
        if (in & GAL_BTN_START)
        {
            enterMenu();
            bordersValid = false;
        }
        else if (attractGame && ++attractFrames >= ATTRACT_FAILED_FRAMES)
        {
            attractNext(); // nobody there to press START
        }
        break;
    case State::NoGames:
        ArcadeUi::settingsLine(NO_GAMES_MORE);
#if FRENS_ATTRACT_APP
        if (Frens::attractActive())
            Frens::attractNext(); // nothing to show
#endif
        break;
    }

    if (settings.flags.displayFrameRate)
    {
        uint64_t now = Frens::time_us();
        uint64_t dt = now - lastFrameUs;
        lastFrameUs = now;
        if (dt > 0)
            fps = (uint32_t)((1000000 + dt / 2) / dt);
    }
}

int main()
{
    Frens::setClocksAndStartStdio(CPUFreqKHz, VREG_VOLTAGE_1_20);

    printf("==========================================================================================\n");
    printf("picoGalagino %s\n", SWVERSION);
    printf("Build date: %s %s\n", __DATE__, __TIME__);
    printf("HW_CONFIG=%d  HSTX=%d  CPU freq: %lu kHz\n", HW_CONFIG, HSTX, (unsigned long)(clock_get_hz(clk_sys) / 1000));
    printf("==========================================================================================\n");

#if GALAGINO_FRAME_STATS
    statsStartCounter();
#endif
    FrensSettings::initSettings(FrensSettings::ARCADE);
    gal_init(HSTX ? GAL_FMT_RGB555 : GAL_FMT_RGB444, SAMPLERATE);

    // No ROM is ever selected through the browser; the sets are read below.
    // A large game waiting to be copied into flash is copied inside initAll(),
    // before the display starts (see "The flash cache").
    char dummyRom[FF_MAX_LFN];
    dummyRom[0] = 0;
    clearRestartMark();
    Frens::setPreVideoInitTask(prepareFlash);
    sdOk = Frens::initAll(dummyRom, CPUFreqKHz, 0, 0, AUDIOBUFFERSIZE, false, true);
    Frens::setPreVideoInitTask(nullptr);
    bool unused;
    takePendingCopy(&unused); // without a card it was not taken: forget it

    if (sdOk)
    {
        // loadsettings() inside initAll resets every setting when
        // settings.currentDir does not exist. There is no ROM browser to
        // create it, so make it (FR_EXIST later on is fine) and load again.
        // The game folders are not made: with this many games they would only
        // litter the card. The README and updateAll name them.
        f_mkdir("/roms");
        f_mkdir(ROMROOT);
        FrensSettings::loadsettings();
    }
    // All arcade games share /settings_ARC.dat and with it currentDir. Keep it
    // at /roms/arcade, which every arcade game creates: a game's own folder
    // would make the next game reset its settings when that folder is missing.
    strcpy(settings.currentDir, ROMROOT);
    g_settings_visibility = g_settings_visibility_galagino_menu;
    g_available_screen_modes = g_available_screen_modes_galagino;
    if (!g_available_screen_modes[static_cast<int>(settings.screenMode)])
        settings.screenMode = ScreenMode::NOSCANLINE_1_1;
    scaleMode8_7_ = Frens::applyScreenMode(settings.screenMode);
    // The saved volume, on the DAC or the PWM output (initAll() sets it as well).
    Frens::setVolume(settings.volumeLevel);

#if WII_PIN_SDA >= 0 and WII_PIN_SCL >= 0
    // after initAll(), so after the DAC: see wiipadPoll()
    if (!wiipad_is_connected())
        wiipad_begin();
#endif

    // The large games (1942) do not fit in SRAM; they run from a block of
    // PSRAM on the boards that have it, and from the flash cache on the others.
    if (Frens::isPsramEnabled() && !GALAGINO_FLASH_CACHE_TEST)
        gal_set_psram(Frens::f_malloc(GAL_PSRAM_SIZE), GAL_PSRAM_SIZE);
    openFlashCache(); // without a card initAll() did not; the games in it still play
    if (copiedGame < 0)
    {
        const bool splashShown = ArcadeUi::splash();
        drawProbeScreen();
        // The display takes a few seconds to lock on to the signal initAll()
        // has just started, and the check would be over before it shows. Without
        // the splash screen, which takes longer, wait 180 frames with the
        // loading screen already up.
        const uint32_t displayUp = displayFrameCounter() + (splashShown ? 0 : 180);
        while ((int32_t)(displayFrameCounter() - displayUp) < 0)
            tuh_task();
    }
    installed = probeGames();
    if (probeShown)
        sleep_ms(1500); // long enough to read the loading screen
    if (copiedGame >= 0)
    {
        // just copied into flash: started straight away, as it was chosen
        if (gal_flash_holds((gal_game_id_t)copiedGame))
            startGame(copiedGame, copiedAttract);
        else
        {
            lastGame = copiedGame;
            attractGame = copiedAttract;
            attractFrames = 0;
            drawFailedScreen(copiedGame, copyFound);
            state = State::Failed;
        }
    }
#ifdef GALAGINO_AUTOSTART // profiling builds: the game at once (see CMakeLists.txt)
    else if (installed)
        startGame(GALAGINO_AUTOSTART, false);
#endif
    else if (installed)
    {
        enterMenu();
#if FRENS_ATTRACT_APP
        // pico-bootLoader's attract mode started Galagino: its own attract
        // mode picks the game at once, the reel running to it as usual.
        if (state == State::Menu && Frens::attractActive())
            gal_menu_attract_now();
#endif
    }
    else
    {
        state = State::NoGames;
        drawNoGamesScreen();
    }

    paceFrame(true);
    lastFrameUs = Frens::time_us();
    while (true)
        processPerFrame();
}
