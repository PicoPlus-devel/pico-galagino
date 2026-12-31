# pico-galagino
# Galagino (Pac-Man, Galaga, Donkey Kong, Frogger, Dig Dug, 1942) for RP2350 boards with DVI/HDMI output.

cmake_minimum_required(VERSION 3.13)

set(projectname picoGalagino)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release
        CACHE STRING "Choose the type of build : None Debug Release RelWithDebInfo MinSizeRel."
        FORCE)
endif()
message("* Current build type is : ${CMAKE_BUILD_TYPE}")

# ---------------------------------------------------------------------------
# Hardware / board selection
# ---------------------------------------------------------------------------
if(NOT HW_CONFIG)
    set(HW_CONFIG 8 CACHE STRING "Select the hardware configuration for your board")
endif()

if(NOT USE_HSTX)
    set(USE_HSTX 1 CACHE STRING "Use HSTX for display output when possible")
endif()

include("pico_shared/BoardConfigs.cmake")

if(NOT PICO_BOARD)
    set(PICO_BOARD pico2 CACHE STRING "Board type")
    message("PICO_BOARD not set, using default: ${PICO_BOARD}")
endif()

# RP2350 only. HW_CONFIG 3 and 4 are RP2040-only parts; every other config must
# be built with bld.sh -2.
if(PICO_PLATFORM STREQUAL "rp2040")
    message(FATAL_ERROR
        "picoGalagino is RP2350-only - build with './bld.sh -2 -c <HW_CONFIG>'. "
        "HW_CONFIG 3 and 4 (RP2040-only boards) are not supported.")
endif()

add_definitions(-DNDEBUG)

# ---------------------------------------------------------------------------
# TinyUSB family support + Pico SDK init
# Include family_support.cmake BEFORE pico_sdk_init() so that TinyUSB picks up
# the board-specific configuration (PIO USB VBUSEN pin, DP pin, etc.) from the
# BOARD variable set by BoardConfigs.cmake.
# ---------------------------------------------------------------------------
set(FAMILY rp2040)
include($ENV{PICO_SDK_PATH}/lib/tinyusb/hw/bsp/family_support.cmake)

# Some boards (e.g. adafruit_metro_rp2350) force CFG_TUH_RPI_PIO_USB=1 in their
# board.cmake; strip it when PIO USB is disabled for this build.
if(ENABLE_PIO_USB EQUAL 0 AND TARGET tinyusb_common_base)
    get_target_property(_tu_defs tinyusb_common_base INTERFACE_COMPILE_DEFINITIONS)
    if(_tu_defs)
        list(REMOVE_ITEM _tu_defs "CFG_TUH_RPI_PIO_USB=1")
        set_target_properties(tinyusb_common_base PROPERTIES
            INTERFACE_COMPILE_DEFINITIONS "${_tu_defs}")
    endif()
endif()

project(${projectname} C CXX ASM)

pico_sdk_init()

if(ENABLE_PIO_USB EQUAL 1)
    message("Checking for PIO USB support...")
    check_and_add_pico_pio_usb_support()
endif()
message("PIO USB support: ${ENABLE_PIO_USB}, using PIO: ${PIO_USB_USE_PIO}")

# ---------------------------------------------------------------------------
# Executable
# ---------------------------------------------------------------------------
# galagino/ is the emulator core, plain C with no Pico dependencies; the host
# harness in hosttest/ builds the same files. miniz provides inflate and CRC32
# for reading the ROM sets straight from MAME's zips.
# galagino/z80_ops.h is generated from galagino/z80.lst by tools/z80gen.py and
# is checked in, so the build needs no Python.
set(GALAGINO_CORE_SRC
    galagino/z80.c
    galagino/gal_core.c
    galagino/gal_games.c
    galagino/gal_gfx.c
    galagino/gal_sound.c
    galagino/gal_menu.c
    galagino/game_pacman.c
    galagino/game_galaga.c
    galagino/game_frogger.c
    galagino/game_dkong.c
    galagino/game_digdug.c
    galagino/game_1942.c
    galagino/game_galaxian.c
    galagino/game_universal.c
    galagino/game_phoenix.c
    galagino/game_invaders.c
    galagino/game_bombjack.c
    galagino/game_pbaction.c
    galagino/game_starforce.c
    galagino/game_btime.c
    galagino/game_snk6502.c
    galagino/game_timeplt.c
    galagino/konami_snd.c
    galagino/m6809.c
    galagino/game_tutankhm.c
    galagino/game_circusc.c
    galagino/game_konami8.c
    galagino/vlm5030.c
    galagino/game_mappy.c
    galagino/gal_namcoio.c
    galagino/game_gaplus.c
    galagino/game_gyruss.c
    galagino/game_xevious.c
    galagino/m6502.c
    galagino/i8085.c
    galagino/phoenix.c
    galagino/phoenix_sound.c
    galagino/tms36xx.c
    galagino/mooncresta_sound.c
    galagino/gal_flash.c
    galagino/gal_hiscore.c
    dipfile.c
    galagino/i8048.c
    galagino/romload.c
    third_party/miniz/miniz.c
)

add_executable(${projectname}
    main.cpp
    splash.cpp
    splash_gfx.cpp
    pico_shared/arcade_ui.cpp
    ${GALAGINO_CORE_SRC}
    DefaultSS444.c
    DefaultSS555.c
)

# Only inflate and crc32 are used; everything else in miniz is compiled out.
target_compile_definitions(${projectname} PRIVATE
    MINIZ_NO_STDIO
    MINIZ_NO_TIME
    MINIZ_NO_ARCHIVE_APIS
    MINIZ_NO_DEFLATE_APIS
    MINIZ_NO_ZLIB_APIS
    MINIZ_NO_ZLIB_COMPATIBLE_NAMES
)

# The core runs every frame; build it for speed regardless of the build type.
# Its hot functions are placed in SRAM (GAL_HOT in galagino/gal_port.h), and
# -fno-tree-loop-distribute-patterns keeps GCC from turning their copy loops
# back into calls to memcpy, which lives in flash.
set_source_files_properties(${GALAGINO_CORE_SRC} PROPERTIES
    COMPILE_OPTIONS "-O2;-fno-tree-loop-distribute-patterns")

# The upright picture (Tate off) uses a canvas taller than 240 rows, which the
# video driver scales to the screen: Frens::setFrameSize() in pico_shared, on
# HSTX and PicoDVI, only built when asked for.
target_compile_definitions(${projectname} PRIVATE HSTX_CUSTOM_FRAME_SIZE=1)

# EXTRA_CMAKE_ARGS=-DGALAGINO_FRAME_STATS=1 ./bld.sh ... prints over the serial
# console, every five seconds, the time spent emulating and drawing a frame, the
# time left before the display needs the next one, and the parts the core and
# the game count (gal_prof[] in galagino/gal_internal.h; see main.cpp).
if(GALAGINO_FRAME_STATS)
    target_compile_definitions(${projectname} PRIVATE GALAGINO_FRAME_STATS=1)
endif()

# EXTRA_CMAKE_ARGS="-DGALAGINO_FRAME_STATS=1 -DGALAGINO_AUTOSTART=GAL_GAME_GYRUSS"
# ./bld.sh ... starts that game at once instead of the menu, inserts a coin,
# starts and plays it with fixed inputs, for profiling without anyone at the
# board (see main.cpp). GAL_GAME_* are in galagino/galagino.h.
if(GALAGINO_AUTOSTART)
    target_compile_definitions(${projectname} PRIVATE GALAGINO_AUTOSTART=${GALAGINO_AUTOSTART})
endif()

# EXTRA_CMAKE_ARGS=-DGALAGINO_FLASH_CACHE_TEST=1 ./bld.sh ... runs the large
# games from the flash cache on a board with PSRAM too, as on one without (for
# testing that path on a Fruit Jam; see main.cpp).
if(GALAGINO_FLASH_CACHE_TEST)
    target_compile_definitions(${projectname} PRIVATE GALAGINO_FLASH_CACHE_TEST=1)
endif()

# EXTRA_CMAKE_ARGS=-DGALAGINO_ATTRACT_SECONDS=20 ./bld.sh ... sets how long a
# game started by attract mode runs before the menu picks the next one (default
# 180; 0: it runs on). A short time is for testing that on a board.
if(DEFINED GALAGINO_ATTRACT_SECONDS)
    target_compile_definitions(${projectname} PRIVATE GALAGINO_ATTRACT_SECONDS=${GALAGINO_ATTRACT_SECONDS})
endif()

pico_set_program_name(${projectname} "${projectname}")
pico_set_program_version(${projectname} "0.1")

# ---------------------------------------------------------------------------
# stdio routing
# ---------------------------------------------------------------------------
if(UART_ENABLED EQUAL 0)
    message("Disabling UART output for this board.")
    pico_enable_stdio_uart(${projectname} 0)
else()
    pico_enable_stdio_uart(${projectname} 1)
endif()
pico_enable_stdio_usb(${projectname} 0)

# ---------------------------------------------------------------------------
# What family_configure_target() used to do for us, inlined.
# ---------------------------------------------------------------------------
target_compile_definitions(${projectname} PRIVATE
    FRENS_DIP_SWITCHES=1  # the rows of the settings that a game adds, see pico_shared/menu.h
    PICO_RP2040_USB_DEVICE_ENUMERATION_FIX=1
)

target_compile_options(${projectname} PRIVATE
    -Wno-unused-parameter
    -Wno-unused-function
    -Wno-cast-function-type
    -Wno-maybe-uninitialized
)

# ---------------------------------------------------------------------------
# Board pins and features, from BoardConfigs.cmake
# ---------------------------------------------------------------------------
target_compile_definitions(${projectname} PUBLIC
    DVICONFIG=${DVICONFIG}
    SDCARD_PIN_CS=${SD_CS}
    SDCARD_PIN_SCK=${SD_SCK}
    SDCARD_PIN_MOSI=${SD_MOSI}
    SDCARD_PIN_MISO=${SD_MISO}
    SDCARD_PIO=pio1
    SDCARD_SPI=${SD_SPI}
    NES_PIN_CLK=${NES_CLK}
    NES_PIN_DATA=${NES_DATA}
    NES_PIN_LAT=${NES_LAT}
    NES_PIO=${NES_PIO}
    NES_PIN_CLK_1=${NES_CLK_1}
    NES_PIN_DATA_1=${NES_DATA_1}
    NES_PIN_LAT_1=${NES_LAT_1}
    NES_PIO_1=${NES_PIO_1}
    WII_PIN_SDA=${WII_SDA}
    WII_PIN_SCL=${WII_SCL}
    LED_GPIO_PIN=${LED_GPIO_PIN}
    HW_CONFIG=${HW_CONFIG}
    WIIPAD_I2C=${WIIPAD_I2C}
    USE_I2S_AUDIO=${USE_I2S_AUDIO}
    PICO_AUDIO_I2S_DATA_PIN=${PICO_AUDIO_I2S_DATA_PIN}
    PICO_AUDIO_I2S_CLOCK_PIN_BASE=${PICO_AUDIO_I2S_CLOCK_PIN_BASE}
    PICO_AUDIO_I2S_PIO=${PICO_AUDIO_I2S_PIO}
    PICO_AUDIO_I2S_DMA_IRQ=1
    PICO_AUDIO_I2S_CLOCK_PINS_SWAPPED=${PICO_AUDIO_I2S_CLOCK_PINS_SWAPPED}
    PICO_AUDIO_I2S_RESET_PIN=${PICO_AUDIO_I2S_RESET_PIN}
    PICO_AUDIO_I2S_INTERRUPT_PIN=${PICO_AUDIO_I2S_INTERRUPT_PIN}
    PICO_AUDIO_I2S_INTERRUPT_IS_BUTTON=${PICO_AUDIO_I2S_INTERRUPT_IS_BUTTON}
    CFG_TUH_RPI_PIO_USB=${ENABLE_PIO_USB}
    PIO_USB_USE_PIO=${PIO_USB_USE_PIO}
    PSRAM_CS_PIN=${PSRAM_CS_PIN}
    GPIOHSTXD0=${GPIOHSTXD0}
    GPIOHSTXD1=${GPIOHSTXD1}
    GPIOHSTXD2=${GPIOHSTXD2}
    GPIOHSTXCK=${GPIOHSTXCK}
    GPIOHSTXINVERTED=${GPIOHSTXINVERTED}
    ENABLE_VU_METER=${ENABLE_VU_METER}
    WIIPAD_DELAYED_START=${WIIPAD_DELAYED_START}
    ENABLEDVI=1
    FRENS_FORCE_USB_MSC_IN_SETTINGS=1   # no ROM browser: offer USB drive mode in the in-game settings
    I2S_AUDIO_RING_SIZE=2048            # room for the audio cushion and a whole frame, see pushAudio() in main.cpp
    # The flash cache (main.cpp) ends where the chip itself says it does
    # (storage_get_flash_capacity()); the board header may set less, e.g. 4 MB
    # for pico2. The SDK's flash_range_erase/program hard_assert against this,
    # so it is the most XIP can reach. Spelled as BootPartition.cmake does.
    PICO_FLASH_SIZE_BYTES=0x1000000
)

# ---------------------------------------------------------------------------
# USB drive mode: the "USB drive mode" entry in the settings menu shows the SD
# card on a PC as a mass storage device, which is how the ROM set gets onto the
# card without taking it out of the board.
# ---------------------------------------------------------------------------
option(ENABLE_USB_MSC "Show the SD card on a PC over USB from the settings menu" ON)
if(ENABLE_USB_MSC)
    set(USB_MSC_ENABLED 1)
else()
    set(USB_MSC_ENABLED 0)
endif()
message(STATUS "USB drive mode (mass storage): ${USB_MSC_ENABLED}")
target_compile_definitions(${projectname} PRIVATE FRENS_USB_MSC=${USB_MSC_ENABLED})
if(USB_MSC_ENABLED)
    target_link_libraries(${projectname} PRIVATE tinyusb_device pico_unique_id)
    # Widen the pool of claimable hardware spinlocks from 8 to 12: on PicoDVI
    # builds dvi::DVI and the TinyUSB host stack use most of the default eight,
    # and bringing the device stack up for USB drive mode would run out.
    target_compile_definitions(${projectname} PRIVATE
        PICO_SPINLOCK_ID_STRIPED_FIRST=16
        PICO_SPINLOCK_ID_STRIPED_LAST=19
        PICO_SPINLOCK_ID_CLAIM_FREE_FIRST=20
        PICO_SPINLOCK_ID_CLAIM_FREE_LAST=31
    )
endif()

target_compile_definitions(${projectname} PRIVATE
    PICO_PIO_USE_GPIO_BASE=1
)
# The LCD of HW_CONFIG 19 (FRENS_LCD) takes the HSTX settings: it has the same framebuffer.
if(GPIOHSTXD0 EQUAL 0 AND NOT FRENS_LCD)
    # PicoDVI: its TMDS encoder tables share SCRATCH_X with core1's stack, so
    # keep the SDK's default core1 stack and 3 KB for core0, as the sibling
    # emulators do. A 4 KB core1 stack overflows SCRATCH_X here.
    target_compile_definitions(${projectname} PRIVATE
        PICO_STACK_SIZE=3072
    )
else()
    # HSTX, as in pico-outrun: HSTX_CORE1_STACK_IN_SCRATCH_X is deliberately not
    # set, so core1's stack is not placed directly below core0's, and core0 gets
    # the whole SCRATCH_Y bank.
    target_compile_definitions(${projectname} PUBLIC
        PICO_CORE1_STACK_SIZE=4096
    )
    target_compile_definitions(${projectname} PRIVATE
        PICO_STACK_SIZE=4096
    )
endif()

if(DEFINED PICO_DEFAULT_UART_TX_PIN)
    message(STATUS "Using PICO_DEFAULT_UART_TX_PIN: ${PICO_DEFAULT_UART_TX_PIN}")
    target_compile_definitions(${projectname} PRIVATE
        PICO_DEFAULT_UART_TX_PIN=${PICO_DEFAULT_UART_TX_PIN}
    )
endif()
if(DEFINED PICO_DEFAULT_UART_RX_PIN)
    message(STATUS "Using PICO_DEFAULT_UART_RX_PIN: ${PICO_DEFAULT_UART_RX_PIN}")
    target_compile_definitions(${projectname} PRIVATE
        PICO_DEFAULT_UART_RX_PIN=${PICO_DEFAULT_UART_RX_PIN}
    )
endif()
if(DEFINED PICO_DEFAULT_UART)
    message(STATUS "Using PICO_DEFAULT_UART: ${PICO_DEFAULT_UART}")
    target_compile_definitions(${projectname} PRIVATE
        PICO_DEFAULT_UART=${PICO_DEFAULT_UART}
    )
endif()

# ---------------------------------------------------------------------------
# PIO USB (optional)
# ---------------------------------------------------------------------------
if(ENABLE_PIO_USB EQUAL 1)
    if(NOT PIO_DP_PLUS_PIN EQUAL -1)
        message(STATUS "Using PIO USB DP pin: ${PIO_DP_PLUS_PIN}")
        target_compile_definitions(${projectname} PRIVATE
            PICO_DEFAULT_PIO_USB_DP_PIN=${PIO_DP_PLUS_PIN}
        )
    endif()
    message("Adding target link libraries for PIO USB support.")
    target_link_libraries(${projectname} PRIVATE tinyusb_pico_pio_usb)
endif()

# ---------------------------------------------------------------------------
# Link
# ---------------------------------------------------------------------------
target_link_libraries(${projectname} PRIVATE
    pico_stdlib
    pico_multicore
    hardware_dma
    hardware_pio
    hardware_i2c
    hardware_interp
    hardware_timer
    hardware_clocks
    hardware_pwm
    hardware_flash
    dvi
    util
    tinyusb_host
    tinyusb_board
    pico_shared
    xinput_host
)

if(PICO_BOARD STREQUAL "pico_w" OR PICO_BOARD STREQUAL "pico2_w")
    target_link_libraries(${projectname} PRIVATE pico_cyw43_arch_none)
endif()

target_include_directories(${projectname} PRIVATE
    pico_lib
    pico_shared
    tusb_xinput
    galagino
    third_party/miniz
    .
)

add_subdirectory(pico_lib/dvi)
add_subdirectory(pico_lib/util)
set(FRENS_GFX_MENU 1) # the graphical menu, see pico_shared/menu_gfx.h
add_subdirectory(pico_shared)
add_subdirectory(tusb_xinput xinput_host)

target_link_options(${projectname} PRIVATE -Xlinker --print-memory-usage --data-sections)

# Pico SDK 2.3 adds two small SRAM users that these games do not need; both
# options are unknown to, and ignored by, older SDKs.
#   PICO_THREAD_LOCAL_CORE1_REINITIALIZE=0: no __thread / thread_local variables
#     exist here, so core 1 needs no TLS block of its own (saves 8 bytes on Arm).
#   PICO_SYNC_EXCLUSIVE_ACCESS_EVENT_WORKAROUND=0: RP2350 mutex waits keep
#     spinning as with SDK 2.2 instead of sleeping in __wfe; this only affects
#     power use, and the workaround's RAM code costs 28 (Arm) / 72 (RISC-V) bytes.
target_compile_definitions(${projectname} PRIVATE
    PICO_THREAD_LOCAL_CORE1_REINITIALIZE=0
    PICO_SYNC_EXCLUSIVE_ACCESS_EVENT_WORKAROUND=0
)

# Optional: relink to run from the bootloader's application partition (for use
# with pico-bootLoader). Off by default so standalone builds are unchanged.
# bld.sh -b sets it:
#   -DBUILD_FOR_BOOTLOADER=ON                                -> legacy single partition
#   -DBUILD_FOR_BOOTLOADER=ON -DBUILD_FOR_BOOTLOADER_SLOT=N  -> pinned slot N
if(BUILD_FOR_BOOTLOADER)
    include("pico_shared/BootPartition.cmake")
    if(DEFINED BUILD_FOR_BOOTLOADER_SLOT)
        frens_link_to_pinned_slot(${projectname} ${BUILD_FOR_BOOTLOADER_SLOT})
    else()
        frens_offset_for_bootloader(${projectname})
    endif()
endif()

pico_add_extra_outputs(${projectname})
