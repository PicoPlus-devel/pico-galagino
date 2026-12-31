# History of changes

## v0.4

- The games now run on an Adafruit Fruit Jam with the [Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562) display instead of a monitor, with sound from the speaker or the headphone jack of the Fruit Jam. *Tate mode* works with the Fruit Jam turned on its side. See [Fruit Jam Touch Deck](https://github.com/PicoPlus-devel/pico-galagino#fruit-jam-touch-deck) in the readme.
- A USB controller that briefly stopped responding stayed unresponsive until it was plugged in again. It now recovers by itself.
- **Button layout.** A NES controller now fires with B and uses A for the game's second button (1942: the loop; in the games without one, A fires as well). Controllers with four face buttons follow the new *Button Layout* setting, as in pico-infonesPlus. NES, the default, fires with the bottom button and uses the right one as the second button. SNES fires with Y and uses B as the second button. *Rapid Fire on B* now applies to fire and *Rapid Fire on A* to the second button where it fires.
- **Volume.** *Fruit Jam Volume Control* in the settings menu is now called *Volume* and also sets the level of the Feather RP2350 with the TLV320DAC3100 and the audio jack of the Olimex RP2040-PICO-PC. A short tune plays while it is selected, so you can hear the level.

## v0.3.1

- Includes the changes of v0.3_bl (see [HISTORY.md](https://github.com/PicoPlus-devel/pico-galagino/blob/main/HISTORY.md)), which so far were only in pico-bootLoader's SD-card archive.
- The settings menu now marks SAVE with an asterisk when a DIP switch is changed, as it does for the other settings.

## v0.3_bl

This version is built for [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader) only, and is included in its SD-card archive. It has no release of its own: without pico-bootLoader, keep using v0.3.

- **Attract mode.** pico-bootLoader's new attract mode can now start Galagino: its own attract reel plays at once, and when the time is up it returns to the loader. Press any button to play yourself.
- Built with Pico SDK 2.3.1. This leaves a little more memory free, about 4.4 KB.
- On boards with HSTX video and no PSRAM, a progress bar is now shown while a large game is copied into flash, instead of a blank screen.

## v0.3

- The DIP switches of every game can now be changed in the settings menu while the game runs: coins per credit, lives and, depending on the game, the bonus life, difficulty, demo sounds and more. Saving a change restarts the game. The choices are kept per game on the SD card. The readme lists them.
- New setting *Disable PSRAM*, for testing on a board with PSRAM how the games run without it. Saving a change restarts the board.
- The games now run on the [Pico Computer 3](https://github.com/UKTailwind/Pico-Computer-3): HDMI, sound through HDMI or the audio jack, USB controllers, PSRAM, and NES or SNES controllers and a Wii Classic controller on the I/O header. The pin assignment may still change. See [Pico Computer 3](https://github.com/PicoPlus-devel/pico-infonesPlus#pico-computer-3) in the pico-infonesPlus readme. Thanks to javavi.
- The games now run on a PCB for the Waveshare RP2350-PiZero, designed by szuping: HDMI, sound through HDMI or the audio jack, a USB controller on the PIO-USB port, NES and SNES controller ports, and a socket for an ESP32 module that connects Bluetooth controllers through [BlueRetro](https://github.com/darthcloud/blueretro). The PCB design is not yet available. See [PCB with Waveshare RP2350-PiZero](https://github.com/PicoPlus-devel/pico-infonesPlus#pcb-with-waveshare-rp2350-pizero) in the pico-infonesPlus readme.
- Fixed: Xevious, Gaplus, Mappy and The Tower of Druaga could show missing text or wrong colors when started after another game.
- Fixed: Pengo gave two credits for each coin instead of one.
- Fixed: 1942 missed coins when several were inserted in quick succession.
- NES and SNES controllers on the controller ports are now read with the same timing as a real console, on all boards. Thanks to javavi.
- Under pico-bootLoader, the settings menu entry that goes back to the bootloader is now called **Return to boot loader**.
- Fixed: on boards with HSTX video, with *Display Mode* set to DVI, the picture could randomly drop out, and now and then a single line was shown shifted to the right for one frame.
- Pico Computer 3 (updated 15 November 2026): the NES and SNES controllers on the I/O header moved to other pins. See [Pico Computer 3](https://github.com/PicoPlus-devel/pico-infonesPlus#pico-computer-3) in the pico-infonesPlus readme for the new pins, and download `picoGalagino_PicoComputer3_arm.uf2` again.

## v0.2.1

- At start-up, a screen lists all the games while the board looks for their ROM sets on the SD card. Each title is colored by the result: found, in flash, missing or needs PSRAM. The screen then shows how many games can be played.
- USB controllers are ready as soon as the game menu appears.
- Boards with PicoDVI output now also show every line of the game with *Tate mode* off, instead of leaving some out. The scanline screen mode is no longer offered on these boards.
- With a USB keyboard, Enter selects and Esc goes back in the menus.
- Fixed: on the Adafruit Fruit Jam and other boards with PIO-USB, USB controllers were often not found at start-up.

## v0.2

- 41 more games, from GalaginoPlus: **Ms. Pac-Man**, **Pengo**, **Crush Roller**, **Eyes**, **Mr. TNT**, **Lizard Wizard**, **The Glob**, **Ali Baba and 40 Thieves**, **Van-Van Car**, **Donkey Kong Jr.**, **Donkey Kong 3**, **BurgerTime**, **Bump 'n' Jump**, **Vanguard**, **Fantasy**, **Nibbler**, **Galaxian**, **Moon Cresta**, **Scramble**, **Super Cobra**, **Turtles**, **Amidar**, **Anteater**, **Bagman**, **Lady Bug**, **Mr. Do!**, **Space Invaders**, **Phoenix**, **Bomb Jack**, **Pinball Action**, **Star Force**, **Time Pilot**, **Pooyan**, **Tutankham**, **Roc'n Rope**, **Circus Charlie**, **Mappy**, **The Tower of Druaga**, **Gaplus**, **Gyruss** and **Xevious**. The readme lists their ROM sets and folders.
- High scores are saved on the SD card, in `/SAVES/GALAGINO`, and are back the next time a game is played (from GalaginoPlus).
- On boards without PSRAM, the large games (1942, Bomb Jack, Pinball Action, Star Force, Donkey Kong 3, BurgerTime, Bump 'n' Jump, Tutankham, Roc'n Rope, Circus Charlie, The Tower of Druaga, Gaplus, Gyruss, Xevious) are copied into flash the first time they are started instead of at every start-up with new ROM sets: the board shows a notice, restarts once and starts the game, which takes a few seconds. The other games are read from the SD card when they start.
- In the game menu, left and right move three games at a time.
- After quitting a game, the game menu shows the game just played instead of going back to Galaga.
- Attract mode: when the game menu chooses a game at random, it now runs on like a reel to that game and blinks its logo before starting it. After three minutes the menu chooses the next game, so a board left alone shows one game after another. Every game is shown once, in random order, before any game comes back. Any button stops this.
- Fixed: after quitting a game, the game menu no longer started a random game after 20 seconds without input.
- Fixed: with *Tate mode* on, the game menu showed a diagonal tear while it scrolled.
- pico-bootLoader's updateAll now installs the ROM sets of all these games. The board no longer creates the game folders.
- The release now includes updateAll.exe, which installs the ROM sets on the SD card from a Windows computer: it takes them from a folder of MAME zips and downloads those that are missing. Scripts for Linux and macOS are available as well. The readme explains how to use it.

## v0.1.2

- Fixed: 1942 did not always keep up with 60 frames per second, which made its sound stutter. It now runs at full speed with time to spare.
- Fixed: on boards such as the Adafruit Fruit Jam, the sound of all games dropped out briefly every few seconds, over HDMI as well as on the headphone output.
- Improved: on boards with HSTX video output, such as the Adafruit Fruit Jam, the upright picture (*Tate mode* off) now shows every line of the game instead of leaving some out. Boards with PicoDVI output still leave out some lines.

## v0.1.1

- Fixed: on boards with PSRAM, such as the Adafruit Fruit Jam, start-up stopped with an "Out of memory" error when the 1942 ROM set was on the SD card as unzipped files, the way updateAll installs it.

## v0.1

Initial release.

- Pac-Man, Galaga, Donkey Kong, Frogger, Dig Dug and 1942 with sound, chosen from a menu of the game logos at start-up.
- The game ROMs are not included. Copy the MAME zip of each game to its own folder under `/roms/arcade` on the SD card, as it is or unzipped; the readme lists the sets and the folders. The menu shows the games that are found.
- On boards without PSRAM, the ROM sets are copied into flash once, at start-up: the first start with new sets takes a few seconds longer with a dark screen. Games already copied can then be played without the SD card.
- **Tate mode** setting: the picture is turned upright for a normal screen, or shown unrotated for a monitor turned on its side, either way round. It applies to the menu as well.
- **Quit game** in the settings menu returns to the game menu.
- A and B both fire, each with its own rapid fire setting; in 1942, B is the loop.
- Settings are shared with the other arcade games of this family, in `/settings_ARC.dat`.
- Can be started from pico-bootLoader (v0.7 and later), where it appears in the Arcade category.
