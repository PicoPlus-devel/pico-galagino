/*
 * Konami's 8-bit boards of 1983 to 1986 that share a design: one layer of 8x8
 * tiles over 64 or 32 columns, scrolled by rows or by columns, with 16x16
 * sprites of four bits per pixel, colours through lookup PROMs, SN76489s, and
 * on some a DAC and a VLM5030 for speech. After MAME's drivers in konami/:
 *
 *   Green Beret, Mr. Goemon   gberet.cpp     Z80
 *   Yie Ar Kung-Fu            yiear.cpp      6809, VLM5030
 *   Track & Field             trackfld.cpp   KONAMI-1, Z80, DAC, VLM5030
 *   Hyper Sports, Road Fighter  hyperspt.cpp KONAMI-1, Z80, DAC, VLM5030
 *   Mikie                     mikie.cpp      6809, Z80
 *   Time Pilot '84            tp84.cpp       two 6809, Z80
 *   Shao-lin's Road           shaolins.cpp   6809
 *   Konami's Ping-Pong        pingpong.cpp   Z80
 *   Super Basketball          sbasketb.cpp   KONAMI-1, Z80, DAC, VLM5030
 *   Jail Break                jailbrek.cpp   KONAMI-1, VLM5030
 *
 * Everything here is drawn in the raster's own coordinates, 256x224 at lines
 * 16..239. A game for a horizontal monitor (landscape in its ops) is shown
 * that way; for the others k8_render_band turns the rectangle it is asked for.
 *
 * A frame runs from the vertical blank (line 240) to the next one, which is
 * where the core draws it, so step s of STEPS covers the lines from 240 + 256
 * s / STEPS on. All the games are large: tiles and sprites are read from
 * PSRAM or the flash cache.
 */
#include "gal_internal.h"

#include "m6809.h"
#include "vlm5030.h"

#include <math.h>

#define VIEW_TOP 16
#define LINE_TOP 16 /* the first line shown */
#define TILE_BYTES 32
#define SPR_BYTES 128
#define RAM_SIZE 0x4000
#define SND_CLOCK 3579545
#define VLM_CLOCK 3579545
#define DAC_SLOTS 256 /* per quarter frame */
#define MAX_SPR 128
#define MAX_SNAPS 48
#define TURN_PIXELS (8 * 256) /* the largest band: 224x8, or 8x256 in tate */

typedef struct
{
    int16_t x, y;
    uint16_t code;
    uint8_t color, flags; /* bit 0 flip x, bit 1 flip y */
} k8_sprite_t;

typedef struct
{
    uint16_t code, color;
    uint8_t flags; /* bit 0 flip x, bit 1 flip y, bit 2: behind the sprites only */
} k8_tile_t;

typedef void (*k8_tile_fn)(int i, k8_tile_t *t);

/* a sprite of Time Pilot '84, as it is from line `from` to line `to` */
struct k8_piece
{
    uint8_t x, y, code, attr, from, to;
};
#define MAX_PIECES 96

static struct
{
    m6809_state *cpu, *sub; /* NULL when the main CPU is gal.cpu[0] */
    z80_t *snd;
    uint8_t *ram; /* RAM_SIZE bytes, laid out per game */
    const uint32_t *tiles, *sprites;
    uint16_t *tile_colors, *spr_colors; /* 16 pens each; a tile colour 1 << pen_bits */
    uint8_t pen_bits;
    uint16_t *spr_mask;                 /* transparent pens of each sprite colour */
    uint16_t *tile_mask;                /* and of each tile colour, in front (gberet) */
    k8_sprite_t *spr;
    int nspr;
    uint16_t *turn; /* TURN_PIXELS: a band before it is turned upright */
    uint8_t rot270;
    uint8_t flip; /* the picture turned by 180 degrees: Road Fighter runs with it on */

    /* the frame, as the game describes it */
    int cycles, snd_cycles; /* per frame */
    int steps;

    uint8_t irq_enable, nmi_enable, spritebank, palbank, scroll_x, scroll_y;
    uint8_t latch, sn_latch, irq_line, ticks;

    /* sound */
    gal_sn_t *sn;
    int nsn;
    vlm5030_t *vlm;
    uint16_t *dac_slot; /* the value written in each slot of the quarter frame */
    uint8_t dac;
    int32_t dac_dc; /* its average, taken away: a resting level would clip the speech */
    uint16_t last_addr;
    int32_t run_start, quarter_pos;
    uint64_t snd_total;
    int32_t *mix;

    /* Time Pilot '84: the sprite RAM as it was down to each line */
    uint8_t *snap;
    uint8_t snap_line[MAX_SNAPS]; /* shown up to this line */
    uint16_t *col; /* TURN_PIXELS: a column of its status layer */
    int nsnap;
    struct k8_piece *piece; /* its sprites in this frame, see tp84_prepare */
    int npieces;
    uint8_t sub_poll; /* the cycles of the second CPU's waiting loop */
    int32_t sub_start, sub_pos;
    uint16_t filter[3];
    int32_t filter_y[3];
} k;

/* --- Graphics layouts ---------------------------------------------------------------- */

static const gal_layout_t chr_msb = {
    8, 8, 4, {0, 1, 2, 3}, {0, 4, 8, 12, 16, 20, 24, 28}, {0, 32, 64, 96, 128, 160, 192, 224}, 32 * 8};
static const gal_layout_t spr_msb = {
    16, 16, 4, {0, 1, 2, 3},
    {0, 4, 8, 12, 16, 20, 24, 28, 32, 36, 40, 44, 48, 52, 56, 60},
    {0, 64, 128, 192, 256, 320, 384, 448, 512, 576, 640, 704, 768, 832, 896, 960},
    128 * 8};
/* four 8x8 cells of chr_msb, two by two */
static const gal_layout_t spr_msb_cells = {
    16, 16, 4, {0, 1, 2, 3},
    {0, 4, 8, 12, 16, 20, 24, 28, 256, 260, 264, 268, 272, 276, 280, 284},
    {0, 32, 64, 96, 128, 160, 192, 224, 512, 544, 576, 608, 640, 672, 704, 736},
    128 * 8};

/* two bits in each half of the ROMs; half: the size of a half in bytes */
#define CHR_HALVES(name, half, p0, p1, p2, p3)                                                          \
    static const gal_layout_t name = {8, 8, 4, {p0, p1, p2, p3}, {0, 1, 2, 3, 64, 65, 66, 67},           \
                                      {0, 8, 16, 24, 32, 40, 48, 56}, 16 * 8}
#define SPR_HALVES(name, half, p0, p1, p2, p3)                                                          \
    static const gal_layout_t name = {                                                                  \
        16, 16, 4, {p0, p1, p2, p3},                                                                    \
        {0, 1, 2, 3, 64, 65, 66, 67, 128, 129, 130, 131, 192, 193, 194, 195},                           \
        {0, 8, 16, 24, 32, 40, 48, 56, 256, 264, 272, 280, 288, 296, 304, 312}, 64 * 8}
#define H(half) ((uint32_t)(half) * 8)

/* --- Colours -------------------------------------------------------------------------- */

static uint16_t rgb(int r, int g, int b)
{
    return gal_color((uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)));
}

/* MAME's palette PROM of 32 bytes, bbgggrrr */
static uint16_t prom_bgr(uint8_t c)
{
    const int r = 0x21 * (c & 1) + 0x47 * ((c >> 1) & 1) + 0x97 * ((c >> 2) & 1);
    const int g = 0x21 * ((c >> 3) & 1) + 0x47 * ((c >> 4) & 1) + 0x97 * ((c >> 5) & 1);
    const int b = 0x47 * ((c >> 6) & 1) + 0x97 * ((c >> 7) & 1);
    return rgb(r, g, b);
}

/* the level of each bit of a resistor network with a pull-down (0: none),
 * before MAME's scaling to 255 */
static double net(const int *res, int n, int pulldown, double *w)
{
    double sum = pulldown ? 1.0 / pulldown : 0;
    for (int i = 0; i < n; i++)
        sum += 1.0 / res[i];
    double top = 0;
    for (int i = 0; i < n; i++)
        top += w[i] = 1.0 / res[i] / sum;
    return top;
}

static int level(const double *w, int n, int bits, double scale)
{
    double v = 0;
    for (int i = 0; i < n; i++)
        v += ((bits >> i) & 1) * w[i];
    return (int)(v * scale + 0.5);
}

/* the same PROM through resistors with 1K pull-downs (Track & Field) */
static void prom_bgr_net(const uint8_t *prom, uint16_t *pal)
{
    static const int rg[3] = {1000, 470, 220}, bl[2] = {470, 220};
    double wrg[3], wb[2];
    const double trg = net(rg, 3, 1000, wrg), tb = net(bl, 2, 1000, wb);
    const double scale = 255 / (trg > tb ? trg : tb);
    for (int i = 0; i < 32; i++)
        pal[i] = rgb(level(wrg, 3, prom[i], scale), level(wrg, 3, prom[i] >> 3, scale),
                     level(wb, 2, prom[i] >> 6, scale));
}

/* three PROMs of 256x4, one per gun */
static uint16_t prom_4x3(const uint8_t *prom, const int *res, int pulldown, int i)
{
    double w[4];
    const double scale = 255 / net(res, 4, pulldown, w);
    return rgb(level(w, 4, prom[i], scale), level(w, 4, prom[i + 0x100], scale), level(w, 4, prom[i + 0x200], scale));
}

/* --- CPUs ------------------------------------------------------------------------------ */

/* KONAMI-1: an opcode is stored XORed by a mask chosen by address bits 1 and 3 */
static uint8_t konami1_opcode(m6809_state *s, uint16_t addr)
{
    static const uint8_t mask[4] = {0x22, 0x82, 0x28, 0x88};
    const uint8_t *p = s->rd_page[addr >> 8];
    return (uint8_t)((p ? p[addr & 0xff] : s->read(s, addr)) ^ mask[((addr >> 1) & 1) | ((addr >> 2) & 2)]);
}

static m6809_state *new_6809(int konami1, uint8_t (*rd)(m6809_state *, uint16_t),
                             void (*wr)(m6809_state *, uint16_t, uint8_t))
{
    m6809_state *c = (m6809_state *)gal_fast_alloc(sizeof(m6809_state));
    if (c)
    {
        memset(c, 0, sizeof(*c));
        for (int p = 0; p < 256; p++)
        {
            c->rd_page[p] = gal_zeros;
            c->wr_page[p] = gal_ignored;
        }
        c->watch_irq = 1;
        c->read = rd;
        c->write = wr;
        c->read_opcode = konami1 ? konami1_opcode : NULL;
    }
    return c;
}

static void map_rom(m6809_state *c, int from, int to, const uint8_t *p)
{
    for (int a = from; a < to; a += 0x100, p += 0x100)
        c->rd_page[a >> 8] = p;
}

static void map_ram(m6809_state *c, int from, int to, uint8_t *p)
{
    for (int a = from; a < to; a += 0x100, p += 0x100)
        c->rd_page[a >> 8] = c->wr_page[a >> 8] = p;
}

static void map_io(m6809_state *c, int from, int to)
{
    for (int a = from; a < to; a += 0x100)
    {
        c->rd_page[a >> 8] = NULL;
        c->wr_page[a >> 8] = NULL;
    }
}

/* Most of these programs wait for work in a loop at pc that only looks at a queue in RAM, which
 * their interrupt fills: LDX <n; LDD ,X; ASLA; BCS back, 15 cycles a round, skipped by m6809_run. */
static void wait_loop(m6809_state *c, uint16_t pc)
{
    static const struct { uint8_t at, op; } want[] = {{0, 0x9e}, {2, 0xec}, {4, 0x48}, {5, 0x25}};
    for (int i = 0; i < 4; i++)
    {
        const uint16_t a = (uint16_t)(pc + want[i].at);
        if ((c->read_opcode ? c->read_opcode(c, a) : c->rd_page[a >> 8][a & 0xff]) != want[i].op)
            return;
    }
    if (c->rd_page[(pc + 3) >> 8][(pc + 3) & 0xff] != 0x84 || c->rd_page[(pc + 6) >> 8][(pc + 6) & 0xff] != 0xf9)
        return;
    c->poll_end = (uint16_t)(pc + 7);
    c->poll_cycles = 15;
}

/* The program of a 6809 without encrypted opcodes, from `from` to the end of its memory, read
 * straight from its ROM (rom_direct in m6809.h). To be set again after every reset. */
static void direct_rom(m6809_state *c, uint16_t from)
{
    c->rom_direct = c->rd_page[from >> 8];
    c->rom_base = from;
    c->rom_size = (uint16_t)(0x10000 - from);
}

static void zmap(z80_t *z, int from, int to, const uint8_t *rd, uint8_t *wr)
{
    for (int a = from; a < to; a += 0x100)
    {
        z->rd_page[a >> 8] = rd ? rd + (a - from) : NULL;
        z->wr_page[a >> 8] = wr ? wr + (a - from) : gal_ignored;
    }
}

/* a program copied to SRAM */
static uint8_t *to_fast(const uint8_t *src, uint32_t len)
{
    uint8_t *p = (uint8_t *)gal_fast_alloc(len);
    if (p)
        memcpy(p, src, len);
    return p;
}

static inline void set_bit(uint8_t *v, uint8_t bit, int on)
{
    if (on)
        *v &= (uint8_t)~bit; /* active low */
}

/* MAME's KONAMI8 system port and player 1 */
static uint8_t in_system(void)
{
    uint8_t v = 0xff;
    set_bit(&v, 0x01, gal.buttons & GAL_BTN_COIN);
    set_bit(&v, 0x08, gal.buttons & GAL_BTN_START);
    set_bit(&v, 0x10, gal.buttons & GAL_BTN_START2);
    return v;
}

static uint8_t in_p1(void)
{
    uint8_t v = 0xff;
    set_bit(&v, 0x01, gal.buttons & GAL_BTN_LEFT);
    set_bit(&v, 0x02, gal.buttons & GAL_BTN_RIGHT);
    set_bit(&v, 0x04, gal.buttons & GAL_BTN_UP);
    set_bit(&v, 0x08, gal.buttons & GAL_BTN_DOWN);
    set_bit(&v, 0x10, gal.buttons & GAL_BTN_FIRE);
    set_bit(&v, 0x20, gal.buttons & GAL_BTN_EXTRA);
    set_bit(&v, 0x40, gal.buttons & GAL_BTN_EXTRA2);
    return v;
}

/* --- Sound board: a Z80, SN76489, DAC and VLM5030 --------------------------------------- */

static uint32_t snd_now(z80_t *cpu)
{
    return (uint32_t)(k.snd_total + (uint64_t)(k.run_start - cpu->icount));
}

/* The sound programs spend half their time in a loop on the timer that this read is part of:
 * LD A,(timer); AND n; JR Z or NZ,back, 32 cycles; Time Pilot '84's with LD HL,nn; AND (HL), 42
 * cycles; Road Fighter's first one with an EI in front, 36. While the timer stays at v, 1 << shift
 * cycles from one value to the next, a round is like the last one: the rounds up to its next
 * value, or up to the end of the run, are skipped. */
static inline uint8_t snd_byte(const z80_t *cpu, uint16_t addr)
{
    const uint8_t *const p = cpu->rd_page[addr >> 8];
    return p ? p[addr & 0xff] : 0;
}

static uint8_t timer_read(z80_t *cpu, int shift, uint8_t v)
{
    const uint16_t pc = cpu->pc.w; /* behind the LD */
    /* an interrupt that waits for this instruction to end would leave the loop */
    if (cpu->service_attention || snd_byte(cpu, (uint16_t)(pc - 3)) != 0x3a)
        return v;
    int len, cycles, fetches;
    uint8_t masked;
    const uint8_t op = snd_byte(cpu, pc);
    if (op == 0xe6)
    {
        masked = v & snd_byte(cpu, (uint16_t)(pc + 1));
        len = 2, cycles = 32, fetches = 3;
    }
    else if (op == 0x21 && snd_byte(cpu, (uint16_t)(pc + 3)) == 0xa6)
    {
        masked = v & snd_byte(cpu, (uint16_t)(snd_byte(cpu, (uint16_t)(pc + 1)) | snd_byte(cpu, (uint16_t)(pc + 2)) << 8));
        len = 4, cycles = 42, fetches = 4;
    }
    else
        return v;
    if (snd_byte(cpu, (uint16_t)(pc + len)) != (masked ? 0x20 : 0x28))
        return v;
    /* back to the LD, or to an EI in front of it */
    const int back = 0x100 - snd_byte(cpu, (uint16_t)(pc + len + 1)) - (len + 5);
    if (back == 1 && snd_byte(cpu, (uint16_t)(pc - 4)) == 0xfb)
        cycles += 4, fetches++;
    else if (back)
        return v;
    const int32_t left = (1 << shift) - (int32_t)(snd_now(cpu) & ((1u << shift) - 1));
    const int32_t n = ((left < cpu->icount ? left : cpu->icount) - 1) / cycles;
    if (n > 0)
    {
        cpu->icount -= n * cycles;
        cpu->r = (uint8_t)(cpu->r + n * fetches);
    }
    return v;
}

static void dac_write(z80_t *cpu, uint8_t value)
{
    const int32_t pos = k.quarter_pos + (k.run_start - cpu->icount);
    int slot = (int)((int64_t)pos * DAC_SLOTS / (k.snd_cycles / 4));
    if (slot >= DAC_SLOTS)
        slot = DAC_SLOTS - 1;
    k.dac_slot[slot] = value;
}

static void run_sound(int step)
{
    z80_t *z = k.snd;
    const int len = (step + 1) * k.snd_cycles / k.steps - step * k.snd_cycles / k.steps;
    k.run_start = z->icount + len;
    z80_run(z, len);
    const int32_t ran = k.run_start - z->icount;
    k.snd_total += (uint32_t)ran;
    k.quarter_pos += ran;
}

static int step_cycles(int step)
{
    return (step + 1) * k.cycles / k.steps - step * k.cycles / k.steps;
}

/* the vertical blank interrupt, after the last step */
static void vblank_6809(void)
{
    if (k.irq_enable)
        m6809_irq(k.cpu);
}

static void run_plain(int q)
{
    k.quarter_pos = 0;
    for (int i = 0; i < k.steps / 4; i++)
    {
        const int step = q * (k.steps / 4) + i;
        m6809_run(k.cpu, step_cycles(step));
        if (k.snd)
            run_sound(step);
    }
    if (q == 3)
        vblank_6809();
}

/* SN76489s, then the DAC at 0.4 and the speech at 1.0 of a chip's scale */
static void k8_sound(int16_t *out, int n)
{
    gal_sn_render(k.sn, k.nsn, k.nsn == 1 ? 192 : 144, out, n);
    if (!k.dac_slot && !k.vlm)
        return;
    memset(k.mix, 0, n * sizeof(int32_t));
    if (k.vlm)
        vlm5030_render(k.vlm, k.mix, n);
    for (int i = 0; i < n; i++)
    {
        int32_t v = out[i] + k.mix[i] * 48;
        if (k.dac_slot)
        {
            const uint16_t w = k.dac_slot[i * DAC_SLOTS / n];
            if (w != 0xffff)
                k.dac = (uint8_t)w;
            const int32_t d = (int)k.dac * 77 * 256;
            k.dac_dc += (d - k.dac_dc) >> 10;
            v += (d - k.dac_dc) >> 8;
        }
        out[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
    if (k.dac_slot)
        for (int i = 0; i < DAC_SLOTS; i++)
            k.dac_slot[i] = 0xffff;
}

/* --- Set-up and reset, the common parts --------------------------------------------------- */

static int k8_begin(int cycles, int steps, int tile_pens, int spr_pens)
{
    memset(&k, 0, sizeof(k));
    k.cycles = cycles;
    k.steps = steps;
    k.ram = (uint8_t *)gal_fast_alloc(RAM_SIZE);
    k.tile_colors = (uint16_t *)gal_fast_alloc(tile_pens * 2);
    k.spr_colors = (uint16_t *)gal_fast_alloc(spr_pens * 2);
    k.spr_mask = (uint16_t *)gal_fast_alloc(spr_pens / 16 * 2);
    k.spr = (k8_sprite_t *)gal_fast_alloc(MAX_SPR * sizeof(k8_sprite_t));
    k.turn = (uint16_t *)gal_fast_alloc(TURN_PIXELS * 2);
    if (!k.ram || !k.tile_colors || !k.spr_colors || !k.spr_mask || !k.spr || !k.turn)
        return 0;
    k.pen_bits = 4;
    for (int i = 0; i < spr_pens / 16; i++)
        k.spr_mask[i] = 1; /* pen 0 */
    return 1;
}

/* the tiles and sprites: the derived tables of the flash cache, or converted now */
static int k8_gfx(uint8_t *const *regions, const gal_layout_t *tl, int ntiles, const gal_layout_t *sl, int nspr)
{
    if (regions[GAL_MAX_REGIONS])
    {
        k.tiles = (const uint32_t *)regions[GAL_MAX_REGIONS];
        k.sprites = (const uint32_t *)regions[GAL_MAX_REGIONS + 1];
        return 1;
    }
    uint32_t *t = (uint32_t *)gal_alloc(ntiles * TILE_BYTES);
    uint32_t *s = (uint32_t *)gal_alloc(nspr * SPR_BYTES);
    if (!t || !s)
        return 0;
    gal_conv_4bpp(regions[1], tl, 0, ntiles, GAL_ROT0, t);
    gal_conv_4bpp(regions[2], sl, 0, nspr, GAL_ROT0, s);
    k.tiles = t;
    k.sprites = s;
    return 1;
}

static int k8_snd(const uint8_t *rom, uint32_t size, double hz, uint8_t (*rd)(z80_t *, uint16_t),
                  void (*wr)(z80_t *, uint16_t, uint8_t), int ram_ofs, int ram_size)
{
    uint8_t *p = to_fast(rom, size);
    if (!p)
        return 0;
    k.snd = &gal.cpu[1];
    k.snd_cycles = (int)(SND_CLOCK / hz);
    zmap(k.snd, 0x0000, 0x4000, NULL, NULL);
    for (uint32_t a = 0; a < 0x4000; a += 0x100)
        k.snd->rd_page[a >> 8] = a < size ? p + a : gal_zeros;
    for (int a = 0; a < 0x2000; a += 0x100)
        k.snd->rd_page[(0x4000 + a) >> 8] = k.snd->wr_page[(0x4000 + a) >> 8] = k.ram + ram_ofs + (a % ram_size);
    for (int pg = 0x60; pg < 0x100; pg++)
    {
        k.snd->rd_page[pg] = NULL;
        k.snd->wr_page[pg] = NULL;
    }
    k.snd->read = rd;
    k.snd->write = wr;
    return 1;
}

static int k8_chips(int nsn, int dac, const uint8_t *vlm_rom, uint32_t vlm_size)
{
    k.nsn = nsn;
    k.sn = (gal_sn_t *)gal_fast_alloc(nsn * sizeof(gal_sn_t));
    if (!k.sn)
        return 0;
    if (dac && !(k.dac_slot = (uint16_t *)gal_fast_alloc(DAC_SLOTS * 2)))
        return 0;
    if (vlm_rom)
    {
        k.vlm = (vlm5030_t *)gal_fast_alloc(sizeof(vlm5030_t));
        if (!k.vlm)
            return 0;
        vlm5030_init(k.vlm, vlm_rom, vlm_size, VLM_CLOCK, gal.samplerate);
    }
    k.mix = (int32_t *)gal_fast_alloc((gal.samplerate / 60 / 4 + 32) * sizeof(int32_t));
    return k.mix != NULL;
}

static void k8_reset(void)
{
    memset(k.ram, 0, RAM_SIZE);
    k.irq_enable = k.nmi_enable = k.spritebank = k.palbank = k.scroll_x = k.scroll_y = 0;
    k.latch = k.sn_latch = k.irq_line = k.ticks = k.flip = 0;
    k.last_addr = 0;
    k.dac = 0x80;
    k.dac_dc = 0x80 * 77 * 256;
    k.snd_total = 0;
    k.nspr = 0;
    k.nsnap = 0;
    k.sub_pos = 0;
    memset(k.filter, 0, sizeof(k.filter));
    memset(k.filter_y, 0, sizeof(k.filter_y));
    if (k.dac_slot)
        for (int i = 0; i < DAC_SLOTS; i++)
            k.dac_slot[i] = 0xffff;
    if (k.cpu)
    {
        m6809_reset(k.cpu);
        k.cpu->icount = 0;
        k.cpu->irq_pending = k.cpu->nmi_pending = k.cpu->firq_pending = 0;
    }
    if (k.sub)
    {
        m6809_reset(k.sub);
        k.sub->icount = 0;
        k.sub->irq_pending = k.sub->nmi_pending = k.sub->firq_pending = 0;
    }
    if (!k.cpu)
    {
        z80_init(&gal.cpu[0]);
        z80_reset(&gal.cpu[0]);
    }
    if (k.snd)
    {
        z80_init(k.snd);
        z80_reset(k.snd);
    }
    if (k.vlm)
    {
        k.vlm->pin_st = k.vlm->pin_rst = k.vlm->pin_vcu = 0;
        vlm5030_reset(k.vlm);
    }
}

/* --- Drawing ----------------------------------------------------------------------------- */

/* A layer of `cols` x 32 tiles. Row r is shifted left by sx[r] (NULL: sx0) and
 * column c up by sy[c] (NULL: sy0), as MAME's tilemaps; at most one of the two
 * tables is set. front: only the tiles in front of the sprites, their pens of
 * k.tile_mask left out. With k.flip (sx only) the layer is turned by 180 degrees
 * and shifted the other way. */
/* An 8x8 tile without transparent pens at px, py, as far as it is in the band: gal_draw_4bpp for
 * the two layers below, where most of the drawing time goes. */
static void __attribute__((noinline)) GAL_HOT(draw_tile)(const gal_band_t *b, int px, int py, const uint32_t *rows,
                                                         int flags, const uint16_t *colors)
{
    const int c0 = px < b->x0 ? b->x0 - px : 0, c1 = px + 8 > b->x0 + b->w ? b->x0 + b->w - px : 8;
    const int r0 = py < b->y0 ? b->y0 - py : 0, r1 = py + 8 > b->y0 + b->h ? b->y0 + b->h - py : 8;
    const int n = c1 - c0, next = (flags & 2) ? -1 : 1, w = b->w;
    if (n <= 0)
        return;
    rows += (flags & 2) ? 7 - r0 : r0;
    uint16_t *d = b->buf + (py + r0 - b->y0) * w + (px + c0 - b->x0);
    for (int r = r0; r < r1; r++, rows += next, d += w)
    {
        uint32_t pix = *rows;
        if (flags & 1)
            pix = gal_rev4(pix);
        pix >>= 4 * c0;
        switch (n)
        {
        case 8:
            d[7] = colors[(pix >> 28) & 15]; /* fall through */
        case 7:
            d[6] = colors[(pix >> 24) & 15]; /* fall through */
        case 6:
            d[5] = colors[(pix >> 20) & 15]; /* fall through */
        case 5:
            d[4] = colors[(pix >> 16) & 15]; /* fall through */
        case 4:
            d[3] = colors[(pix >> 12) & 15]; /* fall through */
        case 3:
            d[2] = colors[(pix >> 8) & 15]; /* fall through */
        case 2:
            d[1] = colors[(pix >> 4) & 15]; /* fall through */
        default:
            d[0] = colors[pix & 15];
        }
    }
}

static void GAL_HOT(draw_layer)(const gal_band_t *b, k8_tile_fn fn, int cols, const int16_t *sx, int sx0,
                                const int16_t *sy, int sy0, int front)
{
    const int wm = cols * 8 - 1;
    k8_tile_t t;
    if (sy)
    {
        /* by columns, no shift in x */
        for (int col = b->x0 >> 3; col <= (b->x0 + b->w - 1) >> 3; col++)
        {
            const int s = sy[col];
            for (int y = b->y0 - ((b->y0 + s) & 7); y < b->y0 + b->h; y += 8)
            {
                const int row = ((y + s) & 255) >> 3;
                fn(row * cols + col, &t);
                draw_tile(b, 8 * col, y, k.tiles + 8 * t.code, t.flags, k.tile_colors + (t.color << k.pen_bits));
            }
        }
        return;
    }
    const int flip = k.flip;
    for (int y = b->y0 - ((b->y0 + sy0) & 7); y < b->y0 + b->h; y += 8)
    {
        const int row = (((y + sy0) & 255) >> 3) ^ (flip ? 31 : 0);
        const int s = sx ? sx[row] : sx0;
        for (int x = b->x0 - ((b->x0 + s) & 7); x < b->x0 + b->w; x += 8)
        {
            fn(row * cols + (((flip ? 248 - x - s : x + s) & wm) >> 3), &t);
            if (flip)
                t.flags ^= 3;
            if (front)
            {
                if (!(t.flags & 4))
                    gal_draw_4bpp_mask(b, x, y, 8, k.tiles + 8 * t.code, t.flags & 1, (t.flags & 2) != 0,
                                       k.tile_colors + (t.color << k.pen_bits), k.tile_mask[t.color]);
                continue;
            }
            draw_tile(b, x, y, k.tiles + 8 * t.code, t.flags, k.tile_colors + (t.color << k.pen_bits));
        }
    }
}

static void add_sprite(int code, int color, int fx, int fy, int x, int y)
{
    if (k.nspr >= MAX_SPR)
        return;
    k8_sprite_t *s = &k.spr[k.nspr++];
    s->code = (uint16_t)code;
    s->color = (uint8_t)color;
    s->flags = (uint8_t)((fx ? 1 : 0) | (fy ? 2 : 0));
    s->x = (int16_t)x;
    s->y = (int16_t)y;
}

static void GAL_HOT(draw_sprites)(const gal_band_t *b)
{
    for (int i = 0; i < k.nspr; i++)
    {
        const k8_sprite_t *s = &k.spr[i];
        gal_draw_4bpp_mask(b, s->x, s->y, 16, k.sprites + 32 * s->code, s->flags & 1, (s->flags & 2) != 0,
                           k.spr_colors + 16 * s->color, k.spr_mask[s->color]);
    }
}

/* the picture in the raster's coordinates, per game */
static void (*raster)(const gal_band_t *b);

/* the upright picture: MAME's ROT90 shows the raster's (x, y) at (239 - y,
 * x + 16), its ROT270 at (y - 16, 271 - x) */
typedef uint32_t __attribute__((may_alias, aligned(2))) two_pixels;

static void GAL_HOT(k8_render_upright)(const gal_band_t *b)
{
    uint16_t *const buf = k.turn;
    gal_band_t r = {.buf = buf, .w = b->h, .h = b->w};
    if (k.rot270)
    {
        r.x0 = 271 - (b->y0 + b->h - 1);
        r.y0 = b->x0 + 16;
    }
    else
    {
        r.x0 = b->y0 - VIEW_TOP;
        r.y0 = 239 - (b->x0 + b->w - 1);
    }
    raster(&r);
    /* turned in blocks of two by two pixels; all bands are a multiple of eight wide and high */
    const int up = k.rot270 ? r.w : -r.w; /* from one pixel of a line to the next */
    for (int y = 0; y < b->h; y += 2)
    {
        two_pixels *d0 = (two_pixels *)(b->buf + y * b->w), *d1 = (two_pixels *)(b->buf + (y + 1) * b->w);
        const uint16_t *s = k.rot270 ? buf + (b->h - 2 - y) : buf + (r.h - 1) * r.w + y;
        if (k.rot270)
            for (int x = 0; x < b->w; x += 2, s += 2 * up)
            {
                const uint32_t p = *(const two_pixels *)s, q = *(const two_pixels *)(s + up);
                *d0++ = (p >> 16) | (q & 0xffff0000u);
                *d1++ = (p & 0xffff) | (q << 16);
            }
        else
            for (int x = 0; x < b->w; x += 2, s += 2 * up)
            {
                const uint32_t p = *(const two_pixels *)s, q = *(const two_pixels *)(s + up);
                *d0++ = (p & 0xffff) | (q << 16);
                *d1++ = (p >> 16) | (q & 0xffff0000u);
            }
    }
}

static void GAL_HOT(k8_render_landscape)(const gal_band_t *b)
{
    raster(b);
}

/* the scrolls of the layer, set by prepare_frame */
static int16_t scroll[32];

/* --- High scores --------------------------------------------------------------------------- */

static uint8_t k8_hs_read(uint16_t addr)
{
    const uint8_t *p = k.cpu ? k.cpu->rd_page[addr >> 8] : gal.cpu[0].rd_page[addr >> 8];
    return p ? p[addr & 0xff] : 0;
}

static void k8_hs_write(uint16_t addr, uint8_t v)
{
    uint8_t *p = k.cpu ? k.cpu->wr_page[addr >> 8] : gal.cpu[0].wr_page[addr >> 8];
    if (p)
        p[addr & 0xff] = v;
}

static const char *const lives_names_2357[] = {"2", "3", "5", "7"};
static const uint8_t lives_values[] = {0x03, 0x02, 0x01, 0x00};
static const char *const lives_names_1235[] = {"1", "2", "3", "5"};
static const char *const difficulty_names[] = {"Easy", "Normal", "Hard", "Hardest"};
static const uint8_t difficulty_values[] = {0x60, 0x40, 0x20, 0x00};
static const uint8_t demo_values[] = {0x80, 0x00};
#define DEMO_ROW GAL_DIP_ROW("Demo sounds", "Sound in attract", 1, 0x80, gal_dip_off_on, demo_values)

/* Track & Field and Hyper Sports keep their records in battery-backed RAM */
static const gal_hiscore_region_t no_hs[0];
#define K8_OPS(game, first, second, hs, dip, extra2, ...)                                                      \
    .init = game##_init, .reset = game##_reset, .run_slice = game##_run, .prepare_frame = game##_prepare,       \
    .sound = game##_sound, .view_top = VIEW_TOP, .view_h = 256, .large = 1, .nderived = 2, .derived_src = {1, 2},   \
    .derived_size = {(first) * TILE_BYTES, (second) * SPR_BYTES}, .derive = game##_derive, .hiscore = hs,       \
    .nhiscore = sizeof(hs) / sizeof(gal_hiscore_region_t), .hs_read = k8_hs_read, .hs_write = k8_hs_write, .dips = dip,        \
    .ndips = sizeof(dip) / sizeof(dip[0]), .extra_button = 1, .third_button = extra2, __VA_ARGS__
#define LANDSCAPE .landscape = 1, .render_band = k8_render_landscape
#define UPRIGHT .render_band = k8_render_upright

#define gberet_sound k8_sound
#define mrgoemon_sound k8_sound
#define yiear_sound k8_sound
#define trackfld_sound k8_sound
#define hyperspt_sound k8_sound
#define roadf_sound k8_sound
#define mikie_sound k8_sound
#define shaolins_sound k8_sound
#define pingpong_sound k8_sound
#define sbasketb_sound k8_sound
#define jailbrek_sound k8_sound

#define DERIVE(game, tl, sl)                                                                        \
    static void game##_derive(int i, const uint8_t *src, uint32_t ofs, uint8_t *out, uint32_t len)  \
    {                                                                                               \
        const int eb = i ? SPR_BYTES : TILE_BYTES;                                                  \
        gal_conv_4bpp(src, i ? &(sl) : &(tl), ofs / eb, len / eb, GAL_ROT0, (uint32_t *)out);       \
    }

/* ============================================================================================
 * Green Beret and Mr. Goemon: a Z80 at 3.072 MHz, an NMI eight times a frame
 * and an IRQ, from a counter of 16 lines. RAM: c000-dfff, then e000-e0ff.
 * ========================================================================================= */

#define GB_COLOR 0x0000
#define GB_VIDEO 0x0800
#define GB_SPR2 0x1000
#define GB_SPR 0x1100
#define GB_SCROLL 0x2000

static uint8_t gb_read(z80_t *cpu, uint16_t addr)
{
    switch (addr)
    {
    case 0xf200:
        return gal.dip[1];
    case 0xf400:
        return gal.dip[2];
    case 0xf600:
        return gal.dip[0];
    case 0xf602:
        return in_p1();
    case 0xf603:
        return in_system();
    default:
        return addr >= 0xe000 && addr < 0xe040 ? k.ram[GB_SCROLL + (addr & 0xff)] : 0xff;
    }
}

static void gb_write(z80_t *cpu, uint16_t addr, uint8_t v)
{
    if (addr >= 0xe000 && addr < 0xe040)
    {
        k.ram[GB_SCROLL + (addr & 0xff)] = v;
        return;
    }
    switch (addr)
    {
    case 0xe043:
        k.spritebank = v;
        break;
    case 0xe044:
    {
        const uint8_t ack = (uint8_t)(~v & k.irq_enable);
        if (ack & 1)
            z80_set_nmi_line(cpu, 0);
        if (ack & 6)
            z80_set_irq_line(cpu, 0);
        k.irq_enable = v & 7;
        break;
    }
    case 0xf000:
        if (k.palbank) /* Mr. Goemon: the ROM bank at f800 */
        {
            const uint8_t *bank = cpu->rd_page[0x80] + 0x4000 + 0x800 * (v >> 5);
            for (int p = 0; p < 8; p++)
                cpu->rd_page[0xf8 + p] = bank + 256 * p;
        }
        break;
    case 0xf200:
        k.sn_latch = v;
        break;
    case 0xf400:
        gal_sn_write(&k.sn[0], k.sn_latch);
        break;
    default:
        break;
    }
}

static void gb_tile(int i, k8_tile_t *t)
{
    const uint8_t a = k.ram[GB_COLOR + i];
    t->code = (uint16_t)(k.ram[GB_VIDEO + i] + ((a & 0x40) << 2));
    t->color = a & 0x0f;
    t->flags = (uint8_t)(((a >> 4) & 3) | ((a & 0x80) ? 4 : 0));
}

static void gb_raster(const gal_band_t *b)
{
    draw_layer(b, gb_tile, 64, scroll, 0, NULL, 0, 0);
    draw_sprites(b);
    draw_layer(b, gb_tile, 64, scroll, 0, NULL, 0, 1);
    /* columns 0 and 31 are blanked */
    if (b->x0 < 8 || b->x0 + b->w > 248)
        for (int y = 0; y < b->h; y++)
            for (int x = 0; x < b->w; x++)
                if (b->x0 + x < 8 || b->x0 + x >= 248)
                    b->buf[y * b->w + x] = 0;
}

static int gb_set_up(uint8_t *const *regions, uint32_t rom_size, int goemon)
{
    if (!k8_begin((int)(3072000 / 60.6), 16, 256, 256) || !k8_gfx(regions, &chr_msb, 512, &spr_msb_cells, 512) ||
        !k8_chips(1, 0, NULL, 0))
        return 0;
    uint8_t *rom = to_fast(regions[0], rom_size);
    k.tile_mask = (uint16_t *)gal_fast_alloc(16 * 2);
    if (!rom || !k.tile_mask)
        return 0;
    memset(k.tile_mask, 0, 16 * 2);
    const uint8_t *prom = regions[3];
    uint16_t pal[32];
    for (int i = 0; i < 32; i++)
        pal[i] = prom_bgr(prom[i]);
    for (int i = 0; i < 256; i++)
    {
        k.tile_colors[i] = pal[(prom[0x20 + i] & 0x0f) | 0x10];
        k.spr_colors[i] = pal[prom[0x120 + i] & 0x0f];
        if (!(i & 15))
            k.spr_mask[i >> 4] = 0;
        if (!(prom[0x20 + i] & 0x0f))
            k.tile_mask[i >> 4] |= (uint16_t)(1u << (i & 15));
        if (!(prom[0x120 + i] & 0x0f))
            k.spr_mask[i >> 4] |= (uint16_t)(1u << (i & 15));
    }
    z80_t *z = &gal.cpu[0];
    zmap(z, 0x0000, 0xc000, rom, NULL);
    zmap(z, 0xc000, 0xe000, k.ram, k.ram);
    for (int p = 0xe0; p < 0x100; p++)
        z->rd_page[p] = z->wr_page[p] = NULL;
    z->read = gb_read;
    z->write = gb_write;
    raster = gb_raster;
    (void)goemon;
    return 1;
}

static int gberet_init(uint8_t *const *regions)
{
    gal.dip[0] = 0xff; /* 1C1C */
    gal.dip[1] = 0x4a; /* 3 lives, upright, 50K 100K, normal, demo sounds */
    gal.dip[2] = 0x0f;
    return gb_set_up(regions, 0xc000, 0);
}

static int mrgoemon_init(uint8_t *const *regions)
{
    gal.dip[0] = 0xff;
    gal.dip[1] = 0x5a;
    gal.dip[2] = 0x0f;
    return gb_set_up(regions, 0x10000, 1);
}

static void gberet_reset(void)
{
    k8_reset();
    gal_sn_init(&k.sn[0], 0, 1536000);
}

static void mrgoemon_reset(void)
{
    gberet_reset();
    k.palbank = 1;
    gb_write(&gal.cpu[0], 0xf000, 0);
}

static void gberet_run(int q)
{
    z80_t *z = &gal.cpu[0];
    for (int i = 0; i < 4; i++)
    {
        /* every 16 lines, the bits of the counter that go from 0 to 1 */
        const uint8_t rise = (uint8_t)(~k.ticks & (k.ticks + 1));
        k.ticks++;
        if (rise & k.irq_enable & 1)
            z80_set_nmi_line(z, 1);
        if ((rise & (k.irq_enable << 2) & 8) || (rise & (k.irq_enable << 2) & 16))
            z80_set_irq_line(z, 1);
        z80_run(z, step_cycles(4 * q + i));
    }
}
#define mrgoemon_run gberet_run

static void gberet_prepare(void)
{
    const uint8_t *sr = k.ram + ((k.spritebank & 8) ? GB_SPR2 : GB_SPR);
    for (int r = 0; r < 32; r++)
        scroll[r] = (int16_t)((k.ram[GB_SCROLL + r] | (k.ram[GB_SCROLL + 0x20 + r] << 8)) & 0x1ff);
    k.nspr = 0;
    for (int o = 0; o < 0xc0; o += 4)
        if (sr[o + 3])
        {
            const int a = sr[o + 1];
            add_sprite(sr[o] + ((a & 0x40) << 2), a & 15, a & 0x10, a & 0x20, sr[o + 2] - 2 * (a & 0x80), sr[o + 3]);
        }
}
#define mrgoemon_prepare gberet_prepare
DERIVE(gberet, chr_msb, spr_msb_cells)
#define mrgoemon_derive gberet_derive

static const gal_hiscore_region_t gberet_hs[] = {{0xd900, 0x3c, 0x03, 0x13}, {0xdb06, 0x03, 0x03, 0x00}};
static const char *const gb_bonus_names[] = {"30k 70k, every 70k", "40k 80k, every 80k", "50k 100k, every 100k",
                                             "50k 200k, every 200k"};
static const char *const go_bonus_names[] = {"20k, every 60k", "30k, every 70k", "40k, every 80k", "50k, every 90k"};
static const uint8_t bonus4_values[] = {0x18, 0x10, 0x08, 0x00};
static const gal_dip_t gberet_dips[] = {
    KONAMI_COINAGE_ROW(0),
    GAL_DIP_ROW("Lives", "Lives at start", 1, 0x03, lives_names_2357, lives_values),
    GAL_DIP_ROW("Bonus life", "Extra life at", 1, 0x18, gb_bonus_names, bonus4_values),
    GAL_DIP_ROW("Difficulty", "Game difficulty", 1, 0x60, difficulty_names, difficulty_values),
    DEMO_ROW,
};
static const gal_dip_t mrgoemon_dips[] = {
    KONAMI_COINAGE_ROW(0),
    GAL_DIP_ROW("Lives", "Lives at start", 1, 0x03, lives_names_2357, lives_values),
    GAL_DIP_ROW("Bonus life", "Extra life at", 1, 0x18, go_bonus_names, bonus4_values),
    GAL_DIP_ROW("Difficulty", "Game difficulty", 1, 0x60, difficulty_names, difficulty_values),
    DEMO_ROW,
};
const gal_game_ops_t gal_gberet_ops = {K8_OPS(gberet, 512, 512, gberet_hs, gberet_dips, 0, LANDSCAPE)};
const gal_game_ops_t gal_mrgoemon_ops = {K8_OPS(mrgoemon, 512, 512, gberet_hs, mrgoemon_dips, 0, LANDSCAPE)};

/* ============================================================================================
 * Yie Ar Kung-Fu: a 6809 at 1.536 MHz, an NMI at 480 Hz for the music.
 * RAM: 5000-5fff.
 * ========================================================================================= */

CHR_HALVES(ya_chr, 0x2000, 4, 0, H(0x2000) + 4, H(0x2000));
SPR_HALVES(ya_spr, 0x8000, 4, 0, H(0x8000) + 4, H(0x8000));

static uint8_t ya_read(m6809_state *s, uint16_t addr)
{
    switch (addr)
    {
    case 0x0000:
        return vlm5030_bsy_r(k.vlm) ? 1 : 0;
    case 0x4c00:
        return gal.dip[1];
    case 0x4d00:
        return gal.dip[2];
    case 0x4e00:
        return in_system();
    case 0x4e01:
        return in_p1();
    case 0x4e02:
        return 0xff;
    case 0x4e03:
        return gal.dip[0];
    default:
        return 0;
    }
}

static void ya_write(m6809_state *s, uint16_t addr, uint8_t v)
{
    switch (addr)
    {
    case 0x4000:
        k.nmi_enable = v & 2;
        k.irq_enable = v & 4;
        break;
    case 0x4800:
        k.sn_latch = v;
        break;
    case 0x4900:
        gal_sn_write(&k.sn[0], k.sn_latch);
        break;
    case 0x4a00:
        vlm5030_st_w(k.vlm, (v >> 1) & 1);
        vlm5030_rst_w(k.vlm, (v >> 2) & 1);
        break;
    case 0x4b00:
        vlm5030_data_w(k.vlm, v);
        break;
    default:
        break;
    }
}

static void ya_tile(int i, k8_tile_t *t)
{
    const uint8_t a = k.ram[0x800 + 2 * i];
    t->code = (uint16_t)(k.ram[0x801 + 2 * i] | ((a & 0x10) << 4));
    t->color = 0;
    t->flags = (uint8_t)(((a & 0x80) ? 1 : 0) | ((a & 0x40) ? 2 : 0));
}

static void ya_raster(const gal_band_t *b)
{
    draw_layer(b, ya_tile, 32, NULL, 0, NULL, 0, 0);
    draw_sprites(b);
}

static int yiear_init(uint8_t *const *regions)
{
    gal.dip[0] = 0xff;
    gal.dip[1] = 0x5b; /* 1 life in MAME; 30K 80K, normal, demo sounds */
    gal.dip[1] = 0x59; /* 3 lives */
    gal.dip[2] = 0xff;
    uint8_t *rom;
    if (!k8_begin((int)(1536000 / 60.58), 16, 16, 16) || !k8_gfx(regions, &ya_chr, 512, &ya_spr, 512) ||
        !k8_chips(1, 0, regions[4], 0x2000) || !(rom = to_fast(regions[0], 0x8000)) ||
        !(k.cpu = new_6809(0, ya_read, ya_write)))
        return 0;
    for (int i = 0; i < 16; i++)
    {
        k.spr_colors[i] = prom_bgr(regions[3][i]);
        k.tile_colors[i] = prom_bgr(regions[3][16 + i]);
    }
    map_io(k.cpu, 0x0000, 0x0100);
    map_io(k.cpu, 0x4000, 0x5000);
    map_ram(k.cpu, 0x5000, 0x6000, k.ram);
    map_rom(k.cpu, 0x8000, 0x10000, rom);
    wait_loop(k.cpu, 0x807c);
    raster = ya_raster;
    return 1;
}

static void yiear_reset(void)
{
    k8_reset();
    gal_sn_init(&k.sn[0], 0, 1536000);
    direct_rom(k.cpu, 0x8000);
}

static void yiear_run(int q)
{
    for (int i = 0; i < 4; i++)
    {
        const int step = 4 * q + i;
        if (!(step & 1) && k.nmi_enable)
            m6809_nmi(k.cpu);
        m6809_run(k.cpu, step_cycles(step));
    }
    if (q == 3)
        vblank_6809();
}

static void yiear_prepare(void)
{
    const uint8_t *s0 = k.ram, *s1 = k.ram + 0x400;
    k.nspr = 0;
    for (int o = 0x2e; o >= 0; o -= 2)
        add_sprite(s1[o + 1] + 256 * (s0[o] & 1), 0, !(s0[o] & 0x40), s0[o] & 0x80, s1[o],
                   240 - s0[o + 1] + (o < 0x26 ? 1 : 0));
}
DERIVE(yiear, ya_chr, ya_spr)

static const gal_hiscore_region_t yiear_hs[] = {{0x5520, 0x8c, 0x00, 0x10}, {0x521c, 0x03, 0x00, 0x40}};
static const char *const ya_bonus_names[] = {"30k 80k", "40k 90k"};
static const uint8_t bonus8_values[] = {0x08, 0x00};
static const uint8_t ya_diff_values[] = {0x30, 0x10, 0x20, 0x00};
static const gal_dip_t yiear_dips[] = {
    KONAMI_COINAGE_ROW(0),
    GAL_DIP_ROW("Lives", "Lives at start", 1, 0x03, lives_names_1235, lives_values),
    GAL_DIP_ROW("Bonus life", "Extra life at", 1, 0x08, ya_bonus_names, bonus8_values),
    GAL_DIP_ROW("Difficulty", "Game difficulty", 1, 0x30, difficulty_names, ya_diff_values),
    DEMO_ROW,
};
const gal_game_ops_t gal_yiear_ops = {K8_OPS(yiear, 512, 512, yiear_hs, yiear_dips, 0, LANDSCAPE)};

/* ============================================================================================
 * The Track & Field sound board, in its two address maps
 * ========================================================================================= */

static uint8_t tf_snd_read(z80_t *cpu, uint16_t addr)
{
    switch (addr >> 13)
    {
    case 3:
        return k.latch;
    case 4:
        return timer_read(cpu, 10, (uint8_t)((snd_now(cpu) >> 10) & 0x0f));
    case 6:
        gal_sn_write(&k.sn[0], k.sn_latch);
        return 0xff;
    case 7:
        return (addr & 7) == 2 ? (vlm5030_bsy_r(k.vlm) ? 0x10 : 0) : 0xff;
    default:
        return 0xff;
    }
}

static void tf_snd_write(z80_t *cpu, uint16_t addr, uint8_t v)
{
    switch (addr >> 13)
    {
    case 5:
        k.sn_latch = v;
        break;
    case 6:
        gal_sn_write(&k.sn[0], k.sn_latch);
        break;
    case 7:
        switch (addr & 7)
        {
        case 0:
            dac_write(cpu, v);
            break;
        case 3:
        {
            const uint16_t a = addr & 0x380, ch = a ^ k.last_addr;
            if (ch & 0x100)
                vlm5030_st_w(k.vlm, a & 0x100);
            if (ch & 0x200)
                vlm5030_rst_w(k.vlm, a & 0x200);
            k.last_addr = a;
            break;
        }
        case 4:
            vlm5030_data_w(k.vlm, v);
            break;
        default:
            break;
        }
        break;
    default:
        break;
    }
}

static uint8_t hs_snd_read(z80_t *cpu, uint16_t addr)
{
    if (addr == 0x6000)
        return k.latch;
    if (addr == 0x8000)
        return timer_read(cpu, 10, (uint8_t)(((snd_now(cpu) >> 10) & 3) | (k.vlm && vlm5030_bsy_r(k.vlm) ? 4 : 0)));
    return 0xff;
}

static void hs_snd_write(z80_t *cpu, uint16_t addr, uint8_t v)
{
    if (addr >= 0xc000 && addr < 0xe000)
    {
        if (!k.vlm)
            return;
        const uint16_t a = addr & 0x1fff, ch = a ^ k.last_addr;
        if (ch & 0x10)
            vlm5030_st_w(k.vlm, a & 0x10);
        if (ch & 0x20)
            vlm5030_rst_w(k.vlm, a & 0x20);
        k.last_addr = a;
        return;
    }
    switch (addr)
    {
    case 0xa000:
        if (k.vlm)
            vlm5030_data_w(k.vlm, v);
        break;
    case 0xe000:
        dac_write(cpu, v);
        break;
    case 0xe001:
        k.sn_latch = v;
        break;
    case 0xe002:
        gal_sn_write(&k.sn[0], k.sn_latch);
        break;
    default:
        break;
    }
}

/* bits of the main latch these boards share: 1 the sound CPU's interrupt, 7 ours */
static void main_latch(int bit, int v)
{
    if (bit == 1)
    {
        if (v && !k.irq_line)
            z80_hold_irq(k.snd, 0xff);
        k.irq_line = (uint8_t)v;
    }
    else if (bit == 7)
    {
        k.irq_enable = (uint8_t)v;
        if (!v)
            k.cpu->irq_pending = 0;
    }
}

/* the players of Track & Field and Hyper Sports: run, jump, run */
static uint8_t in_athlete(void)
{
    uint8_t v = 0xff;
    set_bit(&v, 0x04, gal.buttons & (GAL_BTN_FIRE | GAL_BTN_LEFT));
    set_bit(&v, 0x02, gal.buttons & (GAL_BTN_EXTRA2 | GAL_BTN_UP));
    set_bit(&v, 0x01, gal.buttons & (GAL_BTN_EXTRA | GAL_BTN_RIGHT));
    return v;
}

/* the lookups of trackfld and hyperspt: sprites first, into colours 0-15 */
static void tf_colors(const uint8_t *prom)
{
    uint16_t pal[32];
    prom_bgr_net(prom, pal);
    for (int i = 0; i < 256; i++)
    {
        k.spr_colors[i] = pal[prom[0x20 + i] & 0x0f];
        k.tile_colors[i] = pal[(prom[0x120 + i] & 0x0f) | 0x10];
        if (!(i & 15))
            k.spr_mask[i >> 4] = 0;
        if (!(prom[0x20 + i] & 0x0f))
            k.spr_mask[i >> 4] |= (uint16_t)(1u << (i & 15));
    }
}

/* ============================================================================================
 * Track & Field: a KONAMI-1 at 1.536 MHz. RAM: 1800-1fff at 0000, 2800-2fff at
 * 0800, 3000-3fff at 1000, the sound CPU's at 2000.
 * ========================================================================================= */

SPR_HALVES(tf_spr, 0x4000, H(0x4000) + 4, H(0x4000), 4, 0);

static uint8_t tf_read(m6809_state *s, uint16_t addr)
{
    switch (addr & 0xff80)
    {
    case 0x1200:
        return gal.dip[1];
    case 0x1280:
        switch (addr & 3)
        {
        case 0:
            return in_system();
        case 1:
            return in_athlete();
        case 2:
            return 0xff;
        default:
            return gal.dip[0];
        }
    default:
        return 0;
    }
}

static void tf_write(m6809_state *s, uint16_t addr, uint8_t v)
{
    if ((addr & 0xff80) == 0x1080)
        main_latch(addr & 7, v & 1);
    else if ((addr & 0xff80) == 0x1100)
        k.latch = v;
}

static void tf_tile(int i, k8_tile_t *t)
{
    const uint8_t a = k.ram[0x1800 + i];
    t->code = (uint16_t)((k.ram[0x1000 + i] + 4 * (a & 0xc0)) % 768);
    t->color = a & 0x0f;
    t->flags = (a >> 4) & 3;
}

static void tf_raster(const gal_band_t *b)
{
    draw_layer(b, tf_tile, 64, scroll, 0, NULL, 0, 0);
    draw_sprites(b);
}

static int trackfld_init(uint8_t *const *regions)
{
    gal.dip[0] = 0xff;
    gal.dip[1] = 0x59; /* 1 life, the game goes on after the last event, normal, demo sounds */
    uint8_t *rom;
    if (!k8_begin(1536000 / 60, 16, 256, 256) || !k8_gfx(regions, &chr_msb, 768, &tf_spr, 256) ||
        !k8_chips(1, 1, regions[5], 0x2000) || !(rom = to_fast(regions[0], 0xa000)) ||
        !(k.cpu = new_6809(1, tf_read, tf_write)) ||
        !k8_snd(regions[4], 0x2000, 60, tf_snd_read, tf_snd_write, 0x2000, 0x400))
        return 0;
    tf_colors(regions[3]);
    map_io(k.cpu, 0x1000, 0x1300);
    map_ram(k.cpu, 0x1800, 0x2000, k.ram);
    map_ram(k.cpu, 0x2800, 0x3000, k.ram + 0x800);
    map_ram(k.cpu, 0x3000, 0x4000, k.ram + 0x1000);
    map_rom(k.cpu, 0x6000, 0x10000, rom);
    wait_loop(k.cpu, 0x6160);
    raster = tf_raster;
    return 1;
}

static void trackfld_reset(void)
{
    k8_reset();
    gal_sn_init(&k.sn[0], 0, SND_CLOCK / 2);
}
#define trackfld_run run_plain

static void trackfld_prepare(void)
{
    const uint8_t *s2 = k.ram, *s1 = k.ram + 0x400;
    for (int r = 0; r < 32; r++)
        scroll[r] = (int16_t)(s2[0x40 + r] + 256 * (s1[0x40 + r] & 1));
    k.nspr = 0;
    for (int o = 0x3e; o >= 0; o -= 2)
    {
        const int a = s2[o], code = (s1[o + 1] + ((a & 1) << 8)) % 256, y = 241 - s2[o + 1];
        add_sprite(code, a & 15, !(a & 0x40), a & 0x80, s1[o] - 1, y);
        add_sprite(code, a & 15, !(a & 0x40), a & 0x80, s1[o] - 1 - 256, y);
    }
}
DERIVE(trackfld, chr_msb, tf_spr)

static const char *const one_two_names[] = {"1", "2"};
static const uint8_t bit0_values[] = {0x01, 0x00};
static const char *const after_names[] = {"Game over", "Game continues"};
static const uint8_t bit1_values[] = {0x02, 0x00};
static const gal_dip_t trackfld_dips[] = {
    KONAMI_COINAGE_ROW(0),
    GAL_DIP_ROW("Lives", "Lives at start", 1, 0x01, one_two_names, bit0_values),
    GAL_DIP_ROW("Last event", "After the last event", 1, 0x02, after_names, bit1_values),
    GAL_DIP_ROW("Difficulty", "Game difficulty", 1, 0x60, difficulty_names, difficulty_values),
    DEMO_ROW,
};
const gal_game_ops_t gal_trackfld_ops = {
    K8_OPS(trackfld, 768, 256, no_hs, trackfld_dips, GAL_THIRD_UP, LANDSCAPE)};

/* ============================================================================================
 * Hyper Sports and Road Fighter: a KONAMI-1 at 1.536 MHz. RAM: 1000-10ff at
 * 0000, 2000-3fff at 1000, the sound CPU's at 3000.
 * ========================================================================================= */

CHR_HALVES(hy_chr, 0x4000, H(0x4000) + 4, H(0x4000), 4, 0);
SPR_HALVES(hy_spr, 0x8000, H(0x8000) + 4, H(0x8000), 4, 0);
CHR_HALVES(rf_chr, 0x6000, H(0x6000) + 4, H(0x6000), 4, 0);
#define rf_spr tf_spr

static uint8_t hy_read(m6809_state *s, uint16_t addr)
{
    switch (addr)
    {
    case 0x1600:
        return gal.dip[1];
    case 0x1680:
        return in_system();
    case 0x1681:
        return in_athlete();
    case 0x1682:
        return 0xff;
    case 0x1683:
        return gal.dip[0];
    default:
        return 0;
    }
}

static uint8_t rf_read(m6809_state *s, uint16_t addr)
{
    if (addr == 0x1682)
        return 0xbf; /* the program does not start with bit 6 set (MAME's port notes) */
    return addr == 0x1681 ? in_p1() : hy_read(s, addr);
}

static void hy_write(m6809_state *s, uint16_t addr, uint8_t v)
{
    if (addr == 0x1480)
        k.flip = v & 1;
    else if ((addr & 0xfff8) == 0x1480)
        main_latch(addr & 7, v & 1);
    else if (addr == 0x1500)
        k.latch = v;
}

static void hy_tile(int i, k8_tile_t *t)
{
    const uint8_t a = k.ram[0x1800 + i];
    t->code = (uint16_t)(k.ram[0x1000 + i] + ((a & 0x80) << 1) + ((a & 0x40) << 3));
    t->color = a & 0x0f;
    t->flags = (a >> 4) & 3;
}

static void rf_tile(int i, k8_tile_t *t)
{
    const uint8_t a = k.ram[0x1800 + i];
    t->code = (uint16_t)((k.ram[0x1000 + i] + ((a & 0x80) << 1) + ((a & 0x60) << 4)) % 1536);
    t->color = a & 0x0f;
    t->flags = (a >> 4) & 1;
}

static void hy_raster(const gal_band_t *b)
{
    draw_layer(b, hy_tile, 64, scroll, 0, NULL, 0, 0);
    draw_sprites(b);
}

static void rf_raster(const gal_band_t *b)
{
    draw_layer(b, rf_tile, 64, scroll, 0, NULL, 0, 0);
    draw_sprites(b);
}

static int hy_set_up(uint8_t *const *regions, uint8_t (*rd)(m6809_state *, uint16_t), uint32_t snd_size,
                     const uint8_t *vlm)
{
    uint8_t *rom;
    if (!k8_chips(1, 1, vlm, 0x2000) || !(rom = to_fast(regions[0], 0xc000)) || !(k.cpu = new_6809(1, rd, hy_write)) ||
        !k8_snd(regions[4], snd_size, 60, hs_snd_read, hs_snd_write, 0x3000, 0x1000))
        return 0;
    tf_colors(regions[3]);
    map_ram(k.cpu, 0x1000, 0x1100, k.ram);
    map_io(k.cpu, 0x1400, 0x1700);
    map_ram(k.cpu, 0x2000, 0x4000, k.ram + 0x1000);
    map_rom(k.cpu, 0x4000, 0x10000, rom);
    return 1;
}

static int hyperspt_init(uint8_t *const *regions)
{
    gal.dip[0] = 0xff;
    gal.dip[1] = 0x49; /* over after the last event, upright, demo sounds, normal */
    if (!k8_begin(1536000 / 60, 16, 256, 256) || !k8_gfx(regions, &hy_chr, 1024, &hy_spr, 512) ||
        !hy_set_up(regions, hy_read, 0x4000, regions[5]))
        return 0;
    wait_loop(k.cpu, 0x41b1);
    raster = hy_raster;
    return 1;
}

static int roadf_init(uint8_t *const *regions)
{
    gal.dip[0] = 0xff;
    gal.dip[1] = 0x2d; /* no continue, opponents and fuel normal, demo sounds */
    if (!k8_begin(1536000 / 60, 16, 256, 256) || !k8_gfx(regions, &rf_chr, 1536, &rf_spr, 256) ||
        !hy_set_up(regions, rf_read, 0x2000, NULL))
        return 0;
    wait_loop(k.cpu, 0x40bb);
    raster = rf_raster;
    return 1;
}
#define hyperspt_reset trackfld_reset
#define roadf_reset trackfld_reset
#define hyperspt_run run_plain
#define roadf_run run_plain

static int hy_nsprites = 512;

static void hyperspt_prepare(void)
{
    hy_nsprites = raster == rf_raster ? 256 : 512;
    for (int r = 0; r < 32; r++)
        scroll[r] = (int16_t)(k.ram[0xc0 + 2 * r] + (k.ram[0xc1 + 2 * r] & 1) * 256);
    k.nspr = 0;
    for (int o = 0xbc; o >= 0; o -= 4)
    {
        const uint8_t *s = k.ram + o;
        const int code = (s[2] + 8 * (s[0] & 0x20)) % hy_nsprites;
        /* flipped, the sprites are turned in y only; the program does x itself */
        const int fy = ((s[0] & 0x80) != 0) ^ k.flip, y = k.flip ? s[1] + 1 : 241 - s[1];
        add_sprite(code, s[0] & 15, !(s[0] & 0x40), fy, s[3], y);
        add_sprite(code, s[0] & 15, !(s[0] & 0x40), fy, s[3] - 256, y);
    }
}
#define roadf_prepare hyperspt_prepare
DERIVE(hyperspt, hy_chr, hy_spr)
DERIVE(roadf, rf_chr, rf_spr)

static const gal_hiscore_region_t roadf_hs[] = {{0x3bd0, 0x10a, 0x01, 0x01}, {0x3066, 0x03, 0x01, 0x00}};
static const uint8_t hy_diff_values[] = {0xf0, 0x40, 0x30, 0x00};
static const uint8_t bit2_values[] = {0x04, 0x00};
static const gal_dip_t hyperspt_dips[] = {
    KONAMI_COINAGE_ROW(0),
    GAL_DIP_ROW("Last event", "After the last event", 1, 0x01, after_names, bit0_values),
    GAL_DIP_ROW("Difficulty", "Game difficulty", 1, 0xf0, difficulty_names, hy_diff_values),
    GAL_DIP_ROW("Demo sounds", "Sound in attract", 1, 0x04, gal_dip_off_on, bit2_values),
};
static const char *const opponents_names[] = {"Few", "Normal", "Many", "Great many"};
static const uint8_t opponents_values[] = {0x06, 0x04, 0x02, 0x00};
static const char *const fuel_names[] = {"Slow", "Normal", "Fast", "Very fast"};
static const uint8_t fuel_values[] = {0x30, 0x20, 0x10, 0x00};
static const gal_dip_t roadf_dips[] = {
    KONAMI_COINAGE_ROW(0),
    GAL_DIP_ROW("Continue", "Allow continue", 1, 0x01, gal_dip_off_on, bit0_values),
    GAL_DIP_ROW("Opponents", "Number of cars", 1, 0x06, opponents_names, opponents_values),
    GAL_DIP_ROW("Fuel use", "Fuel consumption", 1, 0x30, fuel_names, fuel_values),
    DEMO_ROW,
};
const gal_game_ops_t gal_hyperspt_ops = {
    K8_OPS(hyperspt, 1024, 512, no_hs, hyperspt_dips, GAL_THIRD_UP, LANDSCAPE)};
const gal_game_ops_t gal_roadf_ops = {K8_OPS(roadf, 1536, 256, roadf_hs, roadf_dips, 0, UPRIGHT)};

/* ============================================================================================
 * Mikie: a 6809 at 1.536 MHz and a Z80. RAM: 0000-00ff at 0000, 2800-3fff at
 * 0800, the sound CPU's at 2000.
 * ========================================================================================= */

#define MK_SPR(bank)                                                                                        \
    {                                                                                                       \
        16, 16, 4, {8 * (bank), 8 * (bank) + 4, H(0x8000) + 8 * (bank), H(0x8000) + 8 * (bank) + 4},        \
            {256, 257, 258, 259, 128, 129, 130, 131, 0, 1, 2, 3, 384, 385, 386, 387},                       \
            {0, 16, 32, 48, 64, 80, 96, 112, 512, 528, 544, 560, 576, 592, 608, 624}, 128 * 8               \
    }
static const gal_layout_t mk_spr[2] = {MK_SPR(0), MK_SPR(1)};
static const int res_4bit[4] = {2200, 1000, 470, 220};

static uint8_t mk_read(m6809_state *s, uint16_t addr)
{
    switch (addr)
    {
    case 0x2400:
        return in_system();
    case 0x2401:
        return in_p1();
    case 0x2402:
        return 0xff;
    case 0x2403:
        return gal.dip[2];
    case 0x2500:
        return gal.dip[0];
    case 0x2501:
        return gal.dip[1];
    default:
        return 0;
    }
}

static void mk_write(m6809_state *s, uint16_t addr, uint8_t v)
{
    if ((addr & 0xfff8) == 0x2000)
    {
        if ((addr & 7) == 2)
            main_latch(1, v & 1);
        else if ((addr & 7) == 7)
            main_latch(7, v & 1);
    }
    else if (addr == 0x2200)
        k.palbank = v & 7;
    else if (addr == 0x2400)
        k.latch = v;
}

static uint8_t mk_snd_read(z80_t *cpu, uint16_t addr)
{
    if (addr == 0x8003)
        return k.latch;
    if (addr == 0x8005)
        return timer_read(cpu, 9, (uint8_t)(snd_now(cpu) >> 9));
    return 0xff;
}

static void mk_snd_write(z80_t *cpu, uint16_t addr, uint8_t v)
{
    if (addr == 0x8002)
        gal_sn_write(&k.sn[0], v);
    else if (addr == 0x8004)
        gal_sn_write(&k.sn[1], v);
}

static void mk_tile(int i, k8_tile_t *t)
{
    const uint8_t a = k.ram[0x1800 + i];
    t->code = (uint16_t)(k.ram[0x1c00 + i] + ((a & 0x20) << 3));
    t->color = (uint16_t)((a & 0x0f) + 16 * k.palbank);
    t->flags = (uint8_t)(((a & 0x40) ? 1 : 0) | ((a & 0x80) ? 2 : 0) | ((a & 0x10) ? 0 : 4));
}

static void mk_raster(const gal_band_t *b)
{
    draw_layer(b, mk_tile, 32, NULL, 0, NULL, 0, 0);
    draw_sprites(b);
    draw_layer(b, mk_tile, 32, NULL, 0, NULL, 0, 1);
}

/* Mikie's and Shao-lin's Road's colours: eight banks of 32, the tiles in the
 * upper half of each */
static void mk_colors(const uint8_t *prom, const int *res, int pulldown)
{
    for (int j = 0; j < 8; j++)
        for (int i = 0; i < 256; i++)
        {
            k.tile_colors[256 * j + i] = prom_4x3(prom, res, pulldown, (j << 5) | 0x10 | (prom[0x300 + i] & 15));
            k.spr_colors[256 * j + i] = prom_4x3(prom, res, pulldown, (j << 5) | (prom[0x400 + i] & 15));
        }
}

static int mikie_init(uint8_t *const *regions)
{
    gal.dip[0] = 0xff;
    gal.dip[1] = 0x7b; /* 3 lives, upright, 20K 70K, easy, demo sounds */
    gal.dip[2] = 0xfe;
    uint8_t *rom;
    if (!k8_begin((int)(1536000 / 60.59), 16, 2048, 2048) || !k8_gfx(regions, &chr_msb, 512, &mk_spr[0], 512) ||
        !k8_chips(2, 0, NULL, 0) || !(rom = to_fast(regions[0], 0xa000)) || !(k.cpu = new_6809(0, mk_read, mk_write)) ||
        !k8_snd(regions[4], 0x2000, 60.59, mk_snd_read, mk_snd_write, 0x2000, 0x400))
        return 0;
    if (!regions[GAL_MAX_REGIONS]) /* the second half of each 128 bytes */
        gal_conv_4bpp(regions[2], &mk_spr[1], 0, 256, GAL_ROT0, (uint32_t *)(uintptr_t)k.sprites + 256 * 32);
    k.tile_mask = (uint16_t *)gal_fast_alloc(128 * 2);
    if (!k.tile_mask)
        return 0;
    memset(k.tile_mask, 0, 128 * 2);
    mk_colors(regions[3], res_4bit, 470);
    map_ram(k.cpu, 0x0000, 0x0100, k.ram);
    map_io(k.cpu, 0x2000, 0x2600);
    map_ram(k.cpu, 0x2800, 0x4000, k.ram + 0x800);
    map_rom(k.cpu, 0x6000, 0x10000, rom);
    k.rot270 = 1;
    raster = mk_raster;
    return 1;
}

static void mikie_reset(void)
{
    k8_reset();
    gal_sn_init(&k.sn[0], 0, SND_CLOCK / 2);
    gal_sn_init(&k.sn[1], 0, SND_CLOCK);
}
#define mikie_run run_plain

static void mikie_prepare(void)
{
    k.nspr = 0;
    for (int o = 0; o < 0x90; o += 4)
    {
        const uint8_t *s = k.ram + 0x800 + o;
        const int code = (s[2] & 0x3f) + ((s[2] & 0x80) >> 1) + ((s[0] & 0x40) << 1) + ((s[2] & 0x40) ? 256 : 0);
        add_sprite(code, (s[0] & 15) + 16 * k.palbank, !(s[0] & 0x10), s[0] & 0x20, s[3], 244 - s[1]);
    }
}

static void mikie_derive(int i, const uint8_t *src, uint32_t ofs, uint8_t *out, uint32_t len)
{
    if (!i)
        gal_conv_4bpp(src, &chr_msb, ofs / TILE_BYTES, len / TILE_BYTES, GAL_ROT0, (uint32_t *)out);
    else
        for (uint32_t n = ofs / SPR_BYTES; n < (ofs + len) / SPR_BYTES; n++, out += SPR_BYTES)
            gal_conv_4bpp(src, &mk_spr[n >> 8], n & 255, 1, GAL_ROT0, (uint32_t *)out);
}

static const gal_hiscore_region_t mikie_hs[] = {{0x2a00, 0x2d, 0x1d, 0x00}, {0x29f0, 0x04, 0x00, 0x00},
                                                {0x297c, 0x04, 0x00, 0x00}};
static const char *const lives_names_3457[] = {"3", "4", "5", "7"};
static const char *const mk_bonus_names[] = {"20k 70k, every 50k", "30k 90k, every 60k", "30k only", "40k only"};
static const gal_dip_t mikie_dips[] = {
    KONAMI_COINAGE_ROW(0),
    GAL_DIP_ROW("Lives", "Lives at start", 1, 0x03, lives_names_3457, lives_values),
    GAL_DIP_ROW("Bonus life", "Extra life at", 1, 0x18, mk_bonus_names, bonus4_values),
    GAL_DIP_ROW("Difficulty", "Game difficulty", 1, 0x60, difficulty_names, difficulty_values),
    DEMO_ROW,
};
const gal_game_ops_t gal_mikie_ops = {K8_OPS(mikie, 512, 512, mikie_hs, mikie_dips, 0, UPRIGHT)};

/* ============================================================================================
 * Shao-lin's Road: a 6809 at 1.536 MHz with two SN76489 of its own, an NMI
 * every 32 lines. RAM: 2800-3fff at 0800.
 * ========================================================================================= */

CHR_HALVES(sh_chr, 0x2000, H(0x2000) + 4, H(0x2000), 4, 0);
#define sh_spr tf_spr

static int32_t main_pos, main_start; /* the main CPU's cycles since line 240 */

static int main_line(m6809_state *s)
{
    return (240 + (int)((int64_t)(main_pos + (main_start - s->icount)) * 264 / k.cycles)) % 264;
}

static uint8_t sh_read(m6809_state *s, uint16_t addr)
{
    if ((addr & 0xff00) == 0x0200)
        return (uint8_t)main_line(s);
    switch (addr)
    {
    case 0x0500:
        return gal.dip[1];
    case 0x0600:
        return gal.dip[2];
    case 0x0700:
        return in_system();
    case 0x0701:
        return in_p1();
    case 0x0702:
        return 0xff;
    case 0x0703:
        return gal.dip[0];
    default:
        return 0;
    }
}

static void sh_write(m6809_state *s, uint16_t addr, uint8_t v)
{
    switch (addr)
    {
    case 0x0000:
        k.nmi_enable = v;
        break;
    case 0x0300:
        gal_sn_write(&k.sn[0], v);
        break;
    case 0x0400:
        gal_sn_write(&k.sn[1], v);
        break;
    case 0x1800:
        k.palbank = v & 7;
        break;
    case 0x2000:
        k.scroll_y = v;
        k.spritebank = 1; /* scrolled since the reset: MAME adds a line from here on */
        break;
    default:
        break;
    }
}

static void sh_tile(int i, k8_tile_t *t)
{
    const uint8_t a = k.ram[0x1800 + i];
    t->code = (uint16_t)(k.ram[0x1c00 + i] + ((a & 0x40) << 2));
    t->color = (uint16_t)((a & 0x0f) + 16 * k.palbank);
    t->flags = (a & 0x20) ? 2 : 0;
}

static void sh_raster(const gal_band_t *b)
{
    draw_layer(b, sh_tile, 32, NULL, 0, scroll, 0, 0);
    draw_sprites(b);
}

static int shaolins_init(uint8_t *const *regions)
{
    gal.dip[0] = 0xff;
    gal.dip[1] = 0x5a; /* 3 lives, upright, 30K 70K, medium, demo sounds */
    gal.dip[2] = 0x0f;
    uint8_t *rom;
    if (!k8_begin(25344, 33, 2048, 2048) || !k8_gfx(regions, &sh_chr, 512, &sh_spr, 256) ||
        !k8_chips(2, 0, NULL, 0) || !(rom = to_fast(regions[0], 0xa000)) || !(k.cpu = new_6809(0, sh_read, sh_write)))
        return 0;
    mk_colors(regions[3], res_4bit, 470);
    for (int j = 0; j < 8; j++)
        for (int c = 0; c < 16; c++)
        {
            k.spr_mask[16 * j + c] = 0;
            for (int p = 0; p < 16; p++)
                if (!(regions[3][0x400 + 16 * c + p] & 15))
                    k.spr_mask[16 * j + c] |= (uint16_t)(1u << p);
        }
    map_io(k.cpu, 0x0000, 0x0900);
    map_io(k.cpu, 0x1000, 0x1100);
    map_io(k.cpu, 0x1800, 0x1900);
    map_io(k.cpu, 0x2000, 0x2100);
    map_ram(k.cpu, 0x2800, 0x4000, k.ram + 0x800);
    map_rom(k.cpu, 0x6000, 0x10000, rom);
    raster = sh_raster;
    return 1;
}

static void shaolins_reset(void)
{
    k8_reset();
    gal_sn_init(&k.sn[0], 0, 1536000);
    gal_sn_init(&k.sn[1], 0, 3072000);
}

static void shaolins_run(int q)
{
    for (int step = q * 33 / 4; step < (q + 1) * 33 / 4; step++) /* eight lines each of 264, from line 240 */
    {
        if (step == 0)
        {
            main_pos = 0;
            m6809_irq(k.cpu);
        }
        else if (((240 + 8 * step) % 264 & 31) == 0 && (k.nmi_enable & 2))
            m6809_nmi(k.cpu);
        const int len = step_cycles(step);
        main_start = k.cpu->icount + len;
        m6809_run(k.cpu, len);
        main_pos += main_start - k.cpu->icount;
    }
}

static void shaolins_prepare(void)
{
    const uint8_t *s0 = k.ram + 0x800, *s1 = k.ram + 0x1000;
    for (int c = 0; c < 32; c++)
        scroll[c] = (int16_t)(c >= 4 && k.spritebank ? k.scroll_y + 1 : 0);
    k.nspr = 0;
    for (int o = 46; o >= 0; o -= 2)
        add_sprite(s1[o + 1], (s0[o] & 15) | (k.palbank << 4), !(s0[o] & 0x40), s0[o] & 0x80, s1[o], 241 - s0[o + 1]);
}
DERIVE(shaolins, sh_chr, sh_spr)

static const gal_hiscore_region_t shaolins_hs[] = {
    {0x2af1, 0x02, 0x02, 0x58}, {0x2af3, 0x01, 0x00, 0x00}, {0x2b00, 0x3e, 0x1d, 0x01}, {0x2b3e, 0x02, 0x00, 0x00}};
static const char *const sh_bonus_names[] = {"30k, every 70k", "40k, every 80k", "40k", "50k"};
static const gal_dip_t shaolins_dips[] = {
    KONAMI_COINAGE_ROW(0),
    GAL_DIP_ROW("Lives", "Lives at start", 1, 0x03, lives_names_2357, lives_values),
    GAL_DIP_ROW("Bonus life", "Extra life at", 1, 0x18, sh_bonus_names, bonus4_values),
    GAL_DIP_ROW("Difficulty", "Game difficulty", 1, 0x60, difficulty_names, difficulty_values),
    DEMO_ROW,
};
const gal_game_ops_t gal_shaolins_ops = {K8_OPS(shaolins, 512, 256, shaolins_hs, shaolins_dips, 0, UPRIGHT)};

/* ============================================================================================
 * Konami's Ping-Pong: a Z80 at 3.072 MHz, an NMI every 32 lines, two bits per
 * pixel. RAM: 8000-87ff at 0000, 9000-97ff at 0800.
 * ========================================================================================= */

static const gal_layout_t pp_chr = {8, 8, 2, {4, 0}, {3, 2, 1, 0, 67, 66, 65, 64}, {0, 8, 16, 24, 32, 40, 48, 56}, 16 * 8};
static const gal_layout_t pp_spr = {
    16, 16, 2, {4, 0},
    {195, 194, 193, 192, 131, 130, 129, 128, 67, 66, 65, 64, 3, 2, 1, 0},
    {0, 8, 16, 24, 32, 40, 48, 56, 256, 264, 272, 280, 288, 296, 304, 312}, 64 * 8};

static uint8_t pp_read(z80_t *cpu, uint16_t addr)
{
    uint8_t v = 0xff;
    switch (addr)
    {
    case 0xa800:
        set_bit(&v, 0x80, gal.buttons & GAL_BTN_COIN);
        set_bit(&v, 0x10, gal.buttons & GAL_BTN_START);
        set_bit(&v, 0x08, gal.buttons & GAL_BTN_START2);
        return v;
    case 0xa880:
        set_bit(&v, 0x80, gal.buttons & GAL_BTN_FIRE);
        set_bit(&v, 0x40, gal.buttons & GAL_BTN_RIGHT);
        set_bit(&v, 0x20, gal.buttons & GAL_BTN_LEFT);
        set_bit(&v, 0x10, gal.buttons & GAL_BTN_EXTRA);
        return v;
    case 0xa900:
        return gal.dip[0];
    case 0xa980:
        return gal.dip[1];
    default:
        return 0xff;
    }
}

static void pp_write(z80_t *cpu, uint16_t addr, uint8_t v)
{
    if (addr == 0xa000)
        k.irq_enable = v & 0x0c;
    else if (addr == 0xa400)
        gal_sn_write(&k.sn[0], v);
}

static void pp_tile(int i, k8_tile_t *t)
{
    const uint8_t a = k.ram[i];
    t->code = (uint16_t)(k.ram[0x400 + i] + ((a & 0x20) << 3));
    t->color = a & 0x1f;
    t->flags = (a >> 6) & 3;
}

static void pp_raster(const gal_band_t *b)
{
    draw_layer(b, pp_tile, 32, NULL, 0, NULL, 0, 0);
    /* the sprites are shown on lines 32..231 */
    gal_band_t c = *b;
    if (c.y0 < 32)
    {
        c.buf += (32 - c.y0) * c.w;
        c.h -= 32 - c.y0;
        c.y0 = 32;
    }
    if (c.y0 + c.h > 232)
        c.h = 232 - c.y0;
    if (c.h > 0)
        draw_sprites(&c);
}

static int pingpong_init(uint8_t *const *regions)
{
    gal.dip[0] = 0xff;
    gal.dip[1] = 0xfa; /* demo sounds, normal */
    uint8_t *rom;
    if (!k8_begin(51200, 33, 32 * 16, 32 * 16) || !k8_gfx(regions, &pp_chr, 512, &pp_spr, 128) ||
        !k8_chips(1, 0, NULL, 0) || !(rom = to_fast(regions[0], 0x8000)))
        return 0;
    const uint8_t *prom = regions[3];
    memset(k.tile_colors, 0, 32 * 16 * 2);
    memset(k.spr_colors, 0, 32 * 16 * 2);
    for (int c = 0; c < 32; c++)
    {
        k.spr_mask[c] = 0;
        for (int p = 0; p < 4; p++)
        {
            const uint8_t s = prom[0x120 + 4 * c + p];
            const int e = (s & 0xf0) | ((s & 1) << 3) | ((s & 2) << 1) | ((s & 4) >> 1) | ((s & 8) >> 3);
            k.tile_colors[16 * c + p] = prom_bgr(prom[(prom[0x20 + 4 * c + p] & 15) | 0x10]);
            k.spr_colors[16 * c + p] = prom_bgr(prom[e & 31]);
            if (!e)
                k.spr_mask[c] |= (uint16_t)(1u << p);
        }
    }
    z80_t *z = &gal.cpu[0];
    for (int p = 0; p < 256; p++)
    {
        z->rd_page[p] = gal_zeros;
        z->wr_page[p] = gal_ignored;
    }
    zmap(z, 0x0000, 0x8000, rom, NULL);
    zmap(z, 0x8000, 0x8800, k.ram, k.ram);
    zmap(z, 0x9000, 0x9800, k.ram + 0x800, k.ram + 0x800);
    for (int p = 0xa0; p < 0xb0; p++)
        z->rd_page[p] = z->wr_page[p] = NULL;
    z->read = pp_read;
    z->write = pp_write;
    raster = pp_raster;
    return 1;
}

static void pingpong_reset(void)
{
    k8_reset();
    gal_sn_init(&k.sn[0], 0, 2304000);
}

static void pingpong_run(int q)
{
    z80_t *z = &gal.cpu[0];
    for (int step = q * 33 / 4; step < (q + 1) * 33 / 4; step++) /* as Shaolin's Road */
    {
        if (step == 0)
        {
            if (k.irq_enable & 4)
                z80_hold_irq(z, 0xff);
        }
        else if (((240 + 8 * step) % 264 & 31) == 0 && (k.irq_enable & 8))
        {
            z80_set_nmi_line(z, 1);
            z80_set_nmi_line(z, 0);
        }
        z80_run(z, step_cycles(step));
    }
}

static void pingpong_prepare(void)
{
    k.nspr = 0;
    for (int o = 0x4c; o >= 0; o -= 4)
    {
        const uint8_t *s = k.ram + 0x803 + o;
        add_sprite(s[2] & 0x7f, s[0] & 0x1f, s[0] & 0x40, s[0] & 0x80, s[3], 241 - s[1]);
    }
}
DERIVE(pingpong, pp_chr, pp_spr)

static const gal_hiscore_region_t pingpong_hs[] = {
    {0x94b1, 0x3c, 0x02, 0x23}, {0x949e, 0x03, 0x02, 0x00}, {0x846d, 0x06, 0x10, 0x00}};
static const uint8_t pp_diff_values[] = {0x06, 0x02, 0x04, 0x00};
static const gal_dip_t pingpong_dips[] = {
    GAL_DIP_ROW("Difficulty", "Game difficulty", 1, 0x06, difficulty_names, pp_diff_values),
    GAL_DIP_ROW("Demo sounds", "Sound in attract", 1, 0x01, gal_dip_off_on, bit0_values),
};
const gal_game_ops_t gal_pingpong_ops = {K8_OPS(pingpong, 512, 128, pingpong_hs, pingpong_dips, 0, LANDSCAPE)};

/* ============================================================================================
 * Super Basketball: a KONAMI-1 at 1.4 MHz. RAM: 2000-3bff at 0000, the sound
 * CPU's at 2000.
 * ========================================================================================= */

static uint8_t sb_read(m6809_state *s, uint16_t addr)
{
    switch (addr)
    {
    case 0x3e00:
        return in_system();
    case 0x3e01:
        return in_p1();
    case 0x3e02:
        return 0xff;
    case 0x3e80:
        return gal.dip[1];
    case 0x3f00:
        return gal.dip[0];
    default:
        return 0;
    }
}

static void sb_write(m6809_state *s, uint16_t addr, uint8_t v)
{
    if ((addr & 0xfff8) == 0x3c80)
    {
        if ((addr & 7) == 1)
            main_latch(7, v & 1);
        else if ((addr & 7) == 5)
            k.spritebank = v & 1;
        return;
    }
    switch (addr)
    {
    case 0x3c20:
        k.palbank = v;
        break;
    case 0x3d00:
        k.latch = v;
        break;
    case 0x3d80:
        z80_hold_irq(k.snd, 0xff);
        break;
    case 0x3f80:
        k.scroll_y = v;
        break;
    default:
        break;
    }
}

static void sb_tile(int i, k8_tile_t *t)
{
    const uint8_t a = k.ram[0x1000 + i];
    t->code = (uint16_t)(k.ram[0x1400 + i] + ((a & 0x20) << 3));
    t->color = a & 0x0f;
    t->flags = (a >> 6) & 3;
}

static void sb_raster(const gal_band_t *b)
{
    draw_layer(b, sb_tile, 32, NULL, 0, scroll, 0, 0);
    draw_sprites(b);
}

static int sbasketb_init(uint8_t *const *regions)
{
    gal.dip[0] = 0xff;
    gal.dip[1] = 0x68; /* 60 seconds, upright, 70-78, easy, demo sounds */
    static const int res[4] = {2000, 1000, 470, 220};
    uint8_t *rom;
    if (!k8_begin(1400000 / 60, 16, 256, 4096) || !k8_gfx(regions, &chr_msb, 512, &spr_msb, 384) ||
        !k8_chips(1, 1, regions[5], 0x2000) || !(rom = to_fast(regions[0], 0xa000)) ||
        !(k.cpu = new_6809(1, sb_read, sb_write)) ||
        !k8_snd(regions[4], 0x2000, 60, hs_snd_read, hs_snd_write, 0x2000, 0x400))
        return 0;
    const uint8_t *prom = regions[3];
    for (int i = 0; i < 256; i++)
    {
        k.tile_colors[i] = prom_4x3(prom, res, 1000, (prom[0x300 + i] & 15) | 0xf0);
        for (int j = 0; j < 16; j++)
            k.spr_colors[256 * j + i] = prom_4x3(prom, res, 1000, (j << 4) | (prom[0x400 + i] & 15));
    }
    map_ram(k.cpu, 0x2000, 0x3c00, k.ram);
    map_io(k.cpu, 0x3c00, 0x4000);
    map_rom(k.cpu, 0x6000, 0x10000, rom);
    raster = sb_raster;
    return 1;
}

static void sbasketb_reset(void)
{
    k8_reset();
    gal_sn_init(&k.sn[0], 1, SND_CLOCK / 2);
}
#define sbasketb_run run_plain

static void sbasketb_prepare(void)
{
    for (int c = 0; c < 32; c++)
        scroll[c] = c >= 6 ? k.scroll_y : 0;
    k.nspr = 0;
    const uint8_t *s = k.ram + 0x1800 + (k.spritebank ? 0x100 : 0);
    for (int i = 0; i < 64; i++, s += 4)
        if (s[2] || s[3])
            add_sprite((s[0] | ((s[1] & 0x20) << 3)) % 384, (s[1] & 15) + 16 * (k.palbank & 15), s[1] & 0x40,
                       s[1] & 0x80, s[2], s[3]);
}
DERIVE(sbasketb, chr_msb, spr_msb)

static const gal_hiscore_region_t sbasketb_hs[] = {{0x2a26, 0x194, 0xef, 0x14}, {0x20ac, 0x03, 0x00, 0x00}};
static const char *const time_names[] = {"30", "40", "50", "60"};
static const uint8_t time_values[] = {0x03, 0x01, 0x02, 0x00};
static const char *const score_names[] = {"70-78", "100-115"};
static const gal_dip_t sbasketb_dips[] = {
    KONAMI_COINAGE_ROW(0),
    GAL_DIP_ROW("Game time", "Seconds", 1, 0x03, time_names, time_values),
    GAL_DIP_ROW("Start score", "Starting score", 1, 0x08, score_names, bonus8_values),
    GAL_DIP_ROW("Difficulty", "Game difficulty", 1, 0x60, difficulty_names, difficulty_values),
    DEMO_ROW,
};
const gal_game_ops_t gal_sbasketb_ops = {K8_OPS(sbasketb, 512, 384, sbasketb_hs, sbasketb_dips, GAL_THIRD_CHORD, UPRIGHT)};

/* ============================================================================================
 * Jail Break: a KONAMI-1 at 1.536 MHz, an NMI at 500 Hz. RAM: 0000-20ff.
 * ========================================================================================= */

static uint8_t jb_read(m6809_state *s, uint16_t addr)
{
    if (addr >= 0x2000 && addr < 0x2040)
        return k.ram[addr];
    switch (addr)
    {
    case 0x3100:
        return gal.dip[1];
    case 0x3200:
        return gal.dip[2];
    case 0x3300:
        return in_system();
    case 0x3301:
        return in_p1();
    case 0x3302:
        return 0xff;
    case 0x3303:
        return gal.dip[0];
    case 0x6000:
        return vlm5030_bsy_r(k.vlm) ? 1 : 0;
    default:
        return addr == 0x2042 ? k.ram[addr] : 0;
    }
}

static void jb_write(m6809_state *s, uint16_t addr, uint8_t v)
{
    if (addr >= 0x2000 && addr < 0x2043)
    {
        k.ram[addr] = v;
        return;
    }
    switch (addr)
    {
    case 0x2044:
        k.nmi_enable = v & 1;
        k.irq_enable = v & 2;
        break;
    case 0x3100:
        gal_sn_write(&k.sn[0], v);
        break;
    case 0x4000:
        vlm5030_st_w(k.vlm, (v >> 1) & 1);
        vlm5030_rst_w(k.vlm, (v >> 2) & 1);
        break;
    case 0x5000:
        vlm5030_data_w(k.vlm, v);
        break;
    default:
        break;
    }
}

static void jb_tile(int i, k8_tile_t *t)
{
    const uint8_t a = k.ram[i];
    t->code = (uint16_t)(k.ram[0x800 + i] + ((a & 0xc0) << 2));
    t->color = a & 0x0f;
    t->flags = 0;
}

static void jb_raster(const gal_band_t *b)
{
    if (k.ram[0x2042] & 4)
        draw_layer(b, jb_tile, 64, NULL, 0, scroll, 0, 0);
    else
        draw_layer(b, jb_tile, 64, scroll, 0, NULL, 0, 0);
    draw_sprites(b);
    if (b->x0 < 8 || b->x0 + b->w > 248)
        for (int y = 0; y < b->h; y++)
            for (int x = 0; x < b->w; x++)
                if (b->x0 + x < 8 || b->x0 + x >= 248)
                    b->buf[y * b->w + x] = 0;
}

static int jailbrek_init(uint8_t *const *regions)
{
    gal.dip[0] = 0xff;
    gal.dip[1] = 0x59; /* 3 lives, upright, 30K 70K, difficult, demo sounds */
    gal.dip[2] = 0x0f;
    uint8_t *rom;
    /* the speech ROM has the same data in both halves */
    if (!k8_begin((int)(1536000 / 60.606), 16, 256, 256) || !k8_gfx(regions, &chr_msb, 1024, &spr_msb_cells, 512) ||
        !k8_chips(1, 0, regions[4], 0x2000) || !(rom = to_fast(regions[0], 0x8000)) ||
        !(k.cpu = new_6809(1, jb_read, jb_write)))
        return 0;
    const uint8_t *prom = regions[3];
    uint16_t pal[32];
    for (int i = 0; i < 32; i++)
        pal[i] = rgb((prom[i] & 15) * 17, (prom[i] >> 4) * 17, (prom[0x20 + i] & 15) * 17);
    for (int i = 0; i < 256; i++)
    {
        k.tile_colors[i] = pal[(prom[0x40 + i] & 15) | 0x10];
        k.spr_colors[i] = pal[prom[0x140 + i] & 15];
        if (!(i & 15))
            k.spr_mask[i >> 4] = 0;
        if (!(prom[0x140 + i] & 15))
            k.spr_mask[i >> 4] |= (uint16_t)(1u << (i & 15));
    }
    map_ram(k.cpu, 0x0000, 0x2000, k.ram);
    map_io(k.cpu, 0x2000, 0x2100);
    map_io(k.cpu, 0x3000, 0x3400);
    map_io(k.cpu, 0x4000, 0x4100);
    map_io(k.cpu, 0x5000, 0x5100);
    map_io(k.cpu, 0x6000, 0x6100);
    map_rom(k.cpu, 0x8000, 0x10000, rom);
    wait_loop(k.cpu, 0x8073);
    raster = jb_raster;
    return 1;
}
#define jailbrek_reset gberet_reset
#define jailbrek_run yiear_run

static void jailbrek_prepare(void)
{
    const int columns = (k.ram[0x2042] >> 2) & 1; /* of 16 pixels, as MAME has them */
    for (int i = 0; i < 32; i++)
    {
        const int e = i >> columns;
        scroll[i] = (int16_t)((k.ram[0x2000 + e] | (k.ram[0x2020 + e] << 8)) & 0x1ff);
    }
    k.nspr = 0;
    for (int o = 0; o < 0xc0; o += 4)
    {
        const uint8_t *s = k.ram + 0x1000 + o;
        add_sprite(s[0] + ((s[1] & 0x40) << 2), s[1] & 15, s[1] & 0x10, s[1] & 0x20, s[2] - ((s[1] & 0x80) << 1), s[3]);
    }
}
DERIVE(jailbrek, chr_msb, spr_msb_cells)

static const gal_hiscore_region_t jailbrek_hs[] = {{0x1620, 0x50, 0x00, 0x11}, {0x157e, 0x03, 0x00, 0x30}};
static const char *const jb_bonus_names[] = {"30k, every 70k", "40k, every 80k"};
static const uint8_t jb_diff_values[] = {0x30, 0x20, 0x10, 0x00};
static const gal_dip_t jailbrek_dips[] = {
    KONAMI_COINAGE_ROW(0),
    GAL_DIP_ROW("Lives", "Lives at start", 1, 0x03, lives_names_1235, lives_values),
    GAL_DIP_ROW("Bonus life", "Extra life at", 1, 0x08, jb_bonus_names, bonus8_values),
    GAL_DIP_ROW("Difficulty", "Game difficulty", 1, 0x30, difficulty_names, jb_diff_values),
    DEMO_ROW,
};
const gal_game_ops_t gal_jailbrek_ops = {K8_OPS(jailbrek, 1024, 512, jailbrek_hs, jailbrek_dips, 0, LANDSCAPE)};

/* ============================================================================================
 * Time Pilot '84: two 6809 at 1.536 MHz that share 2 KB, and a Z80 with three
 * SN76489 behind RC filters. The second CPU rewrites the sprites while the
 * picture is drawn, so their RAM is kept as it was down to each line. RAM:
 * 4000-57ff at 0000, the second CPU's 6000-67ff at 1800, the sound CPU's at 2000.
 * ========================================================================================= */

static const gal_layout_t tp_chr = {8, 8, 2, {4, 0}, {0, 1, 2, 3, 64, 65, 66, 67}, {0, 8, 16, 24, 32, 40, 48, 56}, 16 * 8};
#define tp_spr tf_spr
#define TP_SPR 0x1fa0 /* 67a0 */
#define TP_SPR_LEN 0x60

static uint8_t tp_read(m6809_state *s, uint16_t addr)
{
    switch (addr)
    {
    case 0x2800:
        return in_system();
    case 0x2820:
        return in_p1();
    case 0x2840:
        return 0xff;
    case 0x2860:
        return gal.dip[0];
    case 0x3000:
        return gal.dip[1];
    default:
        return 0;
    }
}

static void tp_write(m6809_state *s, uint16_t addr, uint8_t v)
{
    if ((addr & 0xfff8) == 0x3000)
    {
        if (!(addr & 7))
            main_latch(7, v & 1);
        return;
    }
    switch (addr)
    {
    case 0x2800:
        k.palbank = v;
        break;
    case 0x3800:
        z80_hold_irq(k.snd, 0xff);
        break;
    case 0x3a00:
        k.latch = v;
        break;
    case 0x3c00:
        k.scroll_x = v;
        break;
    case 0x3e00:
        k.scroll_y = v;
        break;
    default:
        break;
    }
}

static int sub_line(m6809_state *s)
{
    return (240 + (int)((int64_t)(k.sub_pos + (k.sub_start - s->icount)) * 256 / k.cycles)) & 255;
}

static uint8_t tp_sub_read(m6809_state *s, uint16_t addr)
{
    return addr == 0x2000 ? (uint8_t)sub_line(s) : 0;
}

static void tp_sub_write(m6809_state *s, uint16_t addr, uint8_t v)
{
    if (addr == 0x4000)
    {
        k.nmi_enable = v & 1; /* the second CPU's interrupt */
        if (!(v & 1))
            s->irq_pending = 0;
    }
    else if (addr >= 0x6700 && addr < 0x6800)
    {
        uint8_t *p = k.ram + 0x1800 + (addr & 0x7ff);
        const int line = sub_line(s);
        /* lines 16..239 are shown; what was there was drawn down to this one */
        if (addr >= 0x67a0 && line >= LINE_TOP && line < 240 && *p != v && k.nsnap < MAX_SNAPS &&
            (!k.nsnap || k.snap_line[k.nsnap - 1] < line))
        {
            memcpy(k.snap + TP_SPR_LEN * k.nsnap, k.ram + TP_SPR, TP_SPR_LEN);
            k.snap_line[k.nsnap++] = (uint8_t)line;
        }
        *p = v;
    }
}

static uint8_t tp_snd_read(z80_t *cpu, uint16_t addr)
{
    if (addr == 0x6000)
        return k.latch;
    if (addr == 0x8000)
        return timer_read(cpu, 10, (uint8_t)((snd_now(cpu) >> 10) & 0x0f));
    return 0xff;
}

static void tp_snd_write(z80_t *cpu, uint16_t addr, uint8_t v)
{
    if (addr >= 0xa000 && addr < 0xa200)
    {
        /* the capacitors switched in, in units of 47 nF */
        k.filter[0] = (uint16_t)(((addr & 0x08) ? 1 : 0) + ((addr & 0x10) ? 10 : 0));
        k.filter[1] = (addr & 0x080) ? 10 : 0;
        k.filter[2] = (addr & 0x100) ? 10 : 0;
    }
    else if (addr == 0xc001)
        gal_sn_write(&k.sn[0], v);
    else if (addr == 0xc003)
        gal_sn_write(&k.sn[1], v);
    else if (addr == 0xc004)
        gal_sn_write(&k.sn[2], v);
}

static void tp_tile_at(int i, int layer, k8_tile_t *t)
{
    const uint8_t a = k.ram[0x800 + layer + i];
    t->code = (uint16_t)(((a & 0x30) << 4) | k.ram[layer + i]);
    t->color = (uint16_t)(((k.palbank & 7) << 6) | ((k.palbank & 0x18) << 1) | (a & 0x0f));
    t->flags = a >> 6;
}

static void tp_bg(int i, k8_tile_t *t)
{
    tp_tile_at(i, 0, t);
}

static void tp_fg(int i, k8_tile_t *t)
{
    tp_tile_at(i, 0x400, t);
}

static void tp_sprites(const gal_band_t *b, const uint8_t *sr)
{
    const int pal = (k.palbank & 7) << 4;
    for (int o = 0x5c; o >= 0; o -= 4)
    {
        const uint8_t *s = sr + o;
        const int color = pal | (s[2] & 15);
        gal_draw_4bpp_mask(b, s[0], 240 - s[3], 16, k.sprites + 32 * s[1], !(s[2] & 0x40), (s[2] & 0x80) != 0,
                           k.spr_colors + 16 * color, k.spr_mask[color]);
    }
}

static void tp_raster(const gal_band_t *b)
{
    draw_layer(b, tp_bg, 32, NULL, k.scroll_x, NULL, k.scroll_y, 0);
    const int pal = (k.palbank & 7) << 4;
    for (int i = 0; i < k.npieces; i++)
    {
        const struct k8_piece *s = &k.piece[i];
        if (s->x >= b->x0 + b->w || s->x + 16 <= b->x0)
            continue;
        const int from = s->from > b->y0 ? s->from : b->y0, end = s->to + 1 < b->y0 + b->h ? s->to + 1 : b->y0 + b->h;
        if (from >= end)
            continue;
        const gal_band_t c = {b->buf + (from - b->y0) * b->w, b->x0, from, b->w, end - from};
        const int color = pal | (s->attr & 15);
        gal_draw_4bpp_mask(&c, s->x, 240 - s->y, 16, k.sprites + 32 * s->code, !(s->attr & 0x40), (s->attr & 0x80) != 0,
                           k.spr_colors + 16 * color, k.spr_mask[color]);
    }
    int from = k.npieces < 0 ? b->y0 : b->y0 + b->h;
    const int end = b->y0 + b->h;
    for (int i = 0; i <= k.nsnap && from < end; i++)
    {
        const int last = i < k.nsnap ? k.snap_line[i] : 255;
        const int to = last + 1 < end ? last + 1 : end;
        if (to <= from)
            continue;
        const gal_band_t c = {b->buf + (from - b->y0) * b->w, b->x0, from, b->w, to - from};
        tp_sprites(&c, i < k.nsnap ? k.snap + TP_SPR_LEN * i : k.ram + TP_SPR);
        from = to;
    }
    /* the status columns on both sides */
    if (b->x0 < 16 || b->x0 + b->w > 240)
        for (int side = 0; side < 2; side++)
        {
            /* drawn a column of eight at a time, through a band of its own */
            uint16_t *const col = k.col;
            for (int c = side ? 240 : 0; c < (side ? 256 : 16); c += 8)
            {
                if (c + 8 <= b->x0 || c >= b->x0 + b->w)
                    continue;
                const gal_band_t t = {col, c, b->y0, 8, b->h};
                draw_layer(&t, tp_fg, 32, NULL, 0, NULL, 0, 0);
                for (int y = 0; y < b->h; y++)
                    for (int x = 0; x < 8; x++)
                        if (c + x >= b->x0 && c + x < b->x0 + b->w)
                            b->buf[y * b->w + c + x - b->x0] = col[8 * y + x];
            }
        }
}

static int tp84_init(uint8_t *const *regions)
{
    gal.dip[0] = 0xff;
    gal.dip[1] = 0x32; /* 3 lives, upright, 20K 60K, hard, demo sounds */
    static const int res[4] = {1000, 470, 220, 100};
    uint8_t *rom, *rom_sub;
    if (!k8_begin(25600, 64, 512 * 4, 2048) || !k8_gfx(regions, &tp_chr, 1024, &tp_spr, 256) ||
        !k8_chips(3, 0, NULL, 0) || !(rom = to_fast(regions[0], 0x8000)) || !(rom_sub = to_fast(regions[5], 0x2000)) ||
        !(k.cpu = new_6809(0, tp_read, tp_write)) || !(k.sub = new_6809(0, tp_sub_read, tp_sub_write)) ||
        !k8_snd(regions[4], 0x2000, 60, tp_snd_read, tp_snd_write, 0x2000, 0x400) ||
        !(k.snap = (uint8_t *)gal_fast_alloc(MAX_SNAPS * TP_SPR_LEN)) ||
        !(k.piece = (struct k8_piece *)gal_fast_alloc(MAX_PIECES * sizeof(struct k8_piece))) ||
        !(k.col = (uint16_t *)gal_fast_alloc(TURN_PIXELS * 2)))
        return 0;
    k.pen_bits = 2; /* its tiles have two bits per pixel, and 512 colours */
    const uint8_t *prom = regions[3];
    /* a tile's colour: four bits of its attribute, bank bits 3-4 above, 0-2 on top */
    for (int c = 0; c < 512; c++)
        for (int p = 0; p < 4; p++)
            k.tile_colors[4 * c + p] =
                prom_4x3(prom, res, 470, 0x80 | ((c >> 6) << 4) | (prom[0x300 + ((4 * c + p) & 255)] & 15));
    for (int j = 0; j < 8; j++)
        for (int i = 0; i < 256; i++)
        {
            k.spr_colors[256 * j + i] = prom_4x3(prom, res, 470, (j << 4) | (prom[0x400 + i] & 15));
            if (!(i & 15))
                k.spr_mask[16 * j + (i >> 4)] = 0;
            if (!(prom[0x400 + i] & 15))
                k.spr_mask[16 * j + (i >> 4)] |= (uint16_t)(1u << (i & 15));
        }
    map_io(k.cpu, 0x2000, 0x4000);
    map_ram(k.cpu, 0x4000, 0x5800, k.ram);
    map_rom(k.cpu, 0x8000, 0x10000, rom);
    map_io(k.sub, 0x2000, 0x2100);
    map_io(k.sub, 0x4000, 0x4100);
    map_ram(k.sub, 0x6000, 0x6800, k.ram + 0x1800);
    k.sub->wr_page[0x67] = NULL;
    map_ram(k.sub, 0x8000, 0x8800, k.ram + 0x1000);
    map_rom(k.sub, 0xe000, 0x10000, rom_sub);
    /* The main program's wait for work: CLRA; LDX $523a; LDD ,X; ASLA; BCC work; BRA back, 21
     * cycles a round. The second one's wait for line 224, with nothing to do on the way: 50 (see
     * tp84_run). */
    static const uint8_t wait[] = {0x4f, 0xbe, 0x52, 0x3a, 0xec, 0x84, 0x48, 0x24, 0xe0, 0x20, 0xf5};
    if (!memcmp(rom + 0x03af, wait, sizeof(wait)))
    {
        k.cpu->poll_end = 0x83ba;
        k.cpu->poll_cycles = 21;
    }
    static const uint8_t line[] = {0xb6, 0x20, 0x00, 0x8b, 0x20, 0x24, 0x8c};
    k.sub_poll = memcmp(rom_sub + 0x1171, line, sizeof(line)) ? 0 : 50;
    k.sub->poll_end = 0xf178;
    raster = tp_raster;
    return 1;
}

static void tp84_reset(void)
{
    k8_reset();
    for (int i = 0; i < 3; i++)
        gal_sn_init(&k.sn[i], 0, SND_CLOCK / 2);
    direct_rom(k.cpu, 0x8000);
    direct_rom(k.sub, 0xe000);
}

static void tp84_run(int q)
{
    k.quarter_pos = 0;
    if (q == 0)
    {
        k.nsnap = 0;
        k.sub_pos = 0;
    }
    for (int i = 0; i < 16; i++)
    {
        const int step = 16 * q + i, len = step_cycles(step);
        m6809_run(k.cpu, len);
        k.sub_start = k.sub->icount + len;
        /* its loop ends when it reads a line from 224 on: skipped in a run from line 0 to 223 */
        k.sub->poll_cycles = (int64_t)k.sub_pos * 256 >= 16 * k.cycles &&
                                     (int64_t)(k.sub_pos + k.sub_start) * 256 < 240 * k.cycles ? k.sub_poll : 0;
        m6809_run(k.sub, len);
        k.sub_pos += k.sub_start - k.sub->icount;
        run_sound(step);
    }
    if (q == 3)
    {
        vblank_6809();
        if (k.nmi_enable)
            m6809_irq(k.sub);
    }
}

/* The sprites as the picture shows them: each one from line to line, as long as the second CPU
 * left it alone. Mostly that is one piece per sprite, where the sprite RAM was kept for dozens of
 * lines. Without room for all of them (npieces -1) the raster goes by the kept RAM. */
static void tp84_prepare(void)
{
    k.npieces = 0;
    for (int o = 0x5c; o >= 0; o -= 4)
    {
        int from = 0;
        for (int i = 0; i <= k.nsnap; i++)
        {
            const uint8_t *const s = (i < k.nsnap ? k.snap + TP_SPR_LEN * i : k.ram + TP_SPR) + o;
            if (i < k.nsnap && !memcmp(s, (i + 1 < k.nsnap ? k.snap + TP_SPR_LEN * (i + 1) : k.ram + TP_SPR) + o, 4))
                continue;
            const int last = i < k.nsnap ? k.snap_line[i] : 255, y = 240 - s[3];
            const int a = from > y ? from : y, b = last < y + 15 ? last : y + 15;
            from = last + 1;
            if (a > b)
                continue;
            if (k.npieces == MAX_PIECES)
            {
                k.npieces = -1;
                return;
            }
            k.piece[k.npieces++] = (struct k8_piece){s[0], s[3], s[1], s[2], (uint8_t)a, (uint8_t)b};
        }
    }
}
DERIVE(tp84, tp_chr, tp_spr)

/* each chip through its RC filter: 762 ohm against the capacitors */
static void tp84_sound(int16_t *out, int n)
{
    memset(k.mix, 0, n * sizeof(int32_t));
    for (int c = 0; c < 3; c++)
    {
        gal_sn_render(&k.sn[c], 1, 144, out, n);
        const double rc = 762 * 47e-9 * k.filter[c];
        const int32_t a = k.filter[c] ? (int32_t)(65536 * (1 - exp(-1 / (rc * gal.samplerate)))) : 65536;
        for (int i = 0; i < n; i++)
        {
            k.filter_y[c] += (int32_t)(((int64_t)((int32_t)out[i] * 256 - k.filter_y[c]) * a) >> 16);
            k.mix[i] += k.filter_y[c] >> 8;
        }
    }
    for (int i = 0; i < n; i++)
        out[i] = (int16_t)(k.mix[i] > 32767 ? 32767 : k.mix[i] < -32768 ? -32768 : k.mix[i]);
}

static const gal_hiscore_region_t tp84_hs[] = {{0x57a0, 0x1e, 0x00, 0x54}, {0x5736, 0x03, 0x00, 0x00}};
static const char *const tp_bonus_names[] = {"10k, every 50k", "20k, every 60k", "30k, every 70k", "40k, every 80k"};
static const gal_dip_t tp84_dips[] = {
    KONAMI_COINAGE_ROW(0),
    GAL_DIP_ROW("Lives", "Lives at start", 1, 0x03, lives_names_2357, lives_values),
    GAL_DIP_ROW("Bonus life", "Extra life at", 1, 0x18, tp_bonus_names, bonus4_values),
    GAL_DIP_ROW("Difficulty", "Game difficulty", 1, 0x60, difficulty_names, difficulty_values),
    DEMO_ROW,
};
const gal_game_ops_t gal_tp84_ops = {K8_OPS(tp84, 1024, 256, tp84_hs, tp84_dips, 0, UPRIGHT)};
