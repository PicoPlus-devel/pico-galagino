# pico-galagino

**pico-galagino** runs 59 arcade games of the late 1970s to the mid-1980s on RP2350-based microcontroller boards, with video and audio over DVI/HDMI, among them **Pac-Man**, **Galaga**, **Donkey Kong**, **Frogger**, **Dig Dug**, **1942**, **Space Invaders**, **Mr. Do!**, **BurgerTime**, **Time Pilot**, **Mappy**, **Xevious**, **Track & Field** and **Green Beret**; [Game data](#game-data) lists them all. Besides HDMI, LCD screens are supported, starting with the [Fruit Jam Touch Deck](#fruit-jam-touch-deck) and the [PicoPocket handhelds](#picopocket-and-picopocket-royale). It is a port of [Galagino](https://github.com/harbaum/galagino) by Till Harbaum, an emulator of arcade games for the ESP32, and of its fork [GalaginoPlus](https://github.com/VirtualClaudioBoy/GalaginoPlus), with CPU cores from [MAME](https://www.mamedev.org/) and GalaginoPlus. A game is chosen from Galagino's menu of game logos at start-up.

It uses the same menu, display, audio and controller framework as this family of emulators:

- NES: [pico-infonesPlus](https://github.com/PicoPlus-devel/pico-infonesPlus)
- Super Nintendo: [pico-snesPlus](https://github.com/PicoPlus-devel/pico-snesPlus)
- Sega Master System / Game Gear: [pico-smsplus](https://github.com/PicoPlus-devel/pico-smsplus)
- Game Boy / Game Boy Color: [pico-peanutGB](https://github.com/PicoPlus-devel/pico-peanutGB)
- Sega Mega Drive / Genesis: [pico-genesisPlus](https://github.com/PicoPlus-devel/pico-genesisPlus)
- OutRun: [pico-outrun](https://github.com/PicoPlus-devel/pico-outrun)
- Phoenix: [pico-phoenix](https://github.com/PicoPlus-devel/pico-phoenix)
- Moon Cresta: [pico-mooncresta](https://github.com/PicoPlus-devel/pico-mooncresta)

pico-galagino runs standalone, or as an application of [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader) (v0.7 and later), where it appears in the **Arcade** category.

**The ROM sets of the games are not included and must be supplied by the user.** They are copyright of their manufacturers and are not distributed with this project. `updateAll.exe`, included in every release, installs the sets on the SD card from a Windows computer: it takes them from a folder of MAME zips and downloads those that are missing. Scripts for Linux and macOS are available as well. See [Game data](#game-data).

***

## Getting started

1. **Flash the emulator.** Download the `.uf2` for your board from the [Releases](https://github.com/PicoPlus-devel/pico-galagino/releases) page; the possible configurations are listed under [Supported hardware](#supported-hardware), with the file name for each board and a link to the wiring instructions. Hold BOOTSEL, connect the board over USB, and copy the `.uf2` onto the `RP2350` drive that appears.
2. **Prepare the SD card.** Format a microSD card as FAT32 (recommended) or exFAT. Create a folder for each game in `/roms/arcade`, such as `/roms/arcade/PACMAN`; [Game data](#game-data) lists the games with their folders. The board does not create the folders itself.
3. **Copy the ROM sets.** Copy the MAME zip of each game, such as `puckman.zip` for Pac-Man, into the folder of that game, with a card reader, or through *USB drive mode* in the settings menu, which **SELECT** opens from the screen that reports the missing files. One game is enough. The ROM sets are not part of this project, and holding the rights to them is the user's responsibility; [Game data](#game-data) describes which versions are accepted and how the files are recognised, and how `updateAll`, included in every release, installs the sets from a Windows computer.
4. **Play.** Insert the card and power on the board. The game menu shows the games whose sets are complete: **UP** and **DOWN** select a game, and **A** or **START** starts it. Press **SELECT** to insert a coin and **START** to play.

***

## Screenshots

The [graphical menu](#graphical-menu) of the program:

<table>
  <tr>
    <td><img width="250" alt="The splash screen, with an arcade cabinet and the credits" src="docs/screenshots/menu-splash.png" /></td>
    <td><img width="250" alt="The settings menu over a running game" src="docs/screenshots/menu-settings.png" /></td>
    <td><img width="250" alt="The DIP switches of the game in the settings menu" src="docs/screenshots/menu-dips.png" /></td>
  </tr>
  <tr>
    <td align="center">Splash screen</td>
    <td align="center">Settings over the running game</td>
    <td align="center">DIP switches</td>
  </tr>
</table>

The game menu and the 59 games, in the order of [Game data](#game-data), as the emulator draws them, at twice the original size, with *Tate mode* off. For the two tate orientations, see [Display and tate mode](#display-and-tate-mode).

<table>
  <tr>
    <td><img width="320" alt="The game menu: the Frogger, Galaga and Galaxian logos, Galaga selected" src="docs/screenshots/menu.png" /></td>
    <td><img width="320" alt="Pac-Man in the maze, chased by the four ghosts" src="docs/screenshots/pacman.png" /></td>
    <td><img width="320" alt="Galaga: the fighter below a formation of aliens in a starfield" src="docs/screenshots/galaga.png" /></td>
  </tr>
  <tr>
    <td align="center">The game menu</td>
    <td align="center">Pac-Man</td>
    <td align="center">Galaga</td>
  </tr>
  <tr>
    <td><img width="320" alt="Donkey Kong: the girders, Donkey Kong with his barrels, Pauline and Mario" src="docs/screenshots/dkong.png" /></td>
    <td><img width="320" alt="Frogger: the river with logs and turtles above the road with its traffic" src="docs/screenshots/frogger.png" /></td>
    <td><img width="320" alt="Dig Dug: tunnels through the layers of earth, with Pookas and Fygars" src="docs/screenshots/digdug.png" /></td>
  </tr>
  <tr>
    <td align="center">Donkey Kong</td>
    <td align="center">Frogger</td>
    <td align="center">Dig Dug</td>
  </tr>
  <tr>
    <td><img width="320" alt="1942: the player's plane on the deck of the aircraft carrier" src="docs/screenshots/1942.png" /></td>
    <td><img width="320" alt="Ms. Pac-Man in the first maze, chased by the ghosts" src="docs/screenshots/mspacman.png" /></td>
    <td><img width="320" alt="Pengo: the penguin in the maze of ice blocks, with the Sno-Bees" src="docs/screenshots/pengo.png" /></td>
  </tr>
  <tr>
    <td align="center">1942</td>
    <td align="center">Ms. Pac-Man</td>
    <td align="center">Pengo</td>
  </tr>
  <tr>
    <td><img width="320" alt="Crush Roller: the paint roller in the maze, part of it painted green" src="docs/screenshots/crush.png" /></td>
    <td><img width="320" alt="Eyes: the maze of dots, with the eyes" src="docs/screenshots/eyes.png" /></td>
    <td><img width="320" alt="Mr. TNT: the maze of paths between the stone blocks" src="docs/screenshots/mrtnt.png" /></td>
  </tr>
  <tr>
    <td align="center">Crush Roller</td>
    <td align="center">Eyes</td>
    <td align="center">Mr. TNT</td>
  </tr>
  <tr>
    <td><img width="320" alt="Lizard Wizard: the wizard on the ground beside the tower, with fireballs falling" src="docs/screenshots/lizwiz.png" /></td>
    <td><img width="320" alt="The Glob: the building with its floors and elevators" src="docs/screenshots/theglob.png" /></td>
    <td><img width="320" alt="Ali Baba and 40 Thieves: the brick maze with Ali Baba and the thieves" src="docs/screenshots/alibaba.png" /></td>
  </tr>
  <tr>
    <td align="center">Lizard Wizard</td>
    <td align="center">The Glob</td>
    <td align="center">Ali Baba and 40 Thieves</td>
  </tr>
  <tr>
    <td><img width="320" alt="Galaxian: the alien convoy above the player's ship" src="docs/screenshots/galaxian.png" /></td>
    <td><img width="320" alt="Moon Cresta: the rocket below a group of Cold Eye aliens" src="docs/screenshots/mooncrst.png" /></td>
    <td><img width="320" alt="Scramble: the ship over the mountains, with a rocket on the ground" src="docs/screenshots/scramble.png" /></td>
  </tr>
  <tr>
    <td align="center">Galaxian</td>
    <td align="center">Moon Cresta</td>
    <td align="center">Scramble</td>
  </tr>
  <tr>
    <td><img width="320" alt="Super Cobra: the helicopter between the ground and the roof of a cave" src="docs/screenshots/scobra.png" /></td>
    <td><img width="320" alt="Turtles: the maze of houses, with the turtle and the beetles" src="docs/screenshots/turtles.png" /></td>
    <td><img width="320" alt="Amidar: the grid of paths with the warriors at the top" src="docs/screenshots/amidar.png" /></td>
  </tr>
  <tr>
    <td align="center">Super Cobra</td>
    <td align="center">Turtles</td>
    <td align="center">Amidar</td>
  </tr>
  <tr>
    <td><img width="320" alt="Anteater: the anteater above the ant hill and its tunnels" src="docs/screenshots/anteater.png" /></td>
    <td><img width="320" alt="Van-Van Car: the maze of roads between the trees" src="docs/screenshots/vanvan.png" /></td>
    <td><img width="320" alt="Lady Bug: the maze with its turnstile gates" src="docs/screenshots/ladybug.png" /></td>
  </tr>
  <tr>
    <td align="center">Anteater</td>
    <td align="center">Van-Van Car</td>
    <td align="center">Lady Bug</td>
  </tr>
  <tr>
    <td><img width="320" alt="Mr. Do!: the garden with its cherries, apples and tunnels" src="docs/screenshots/mrdo.png" /></td>
    <td><img width="320" alt="Bagman: the mine with its ladders and bags of gold" src="docs/screenshots/bagman.png" /></td>
    <td><img width="320" alt="Space Invaders: the rows of invaders above the four shields and the laser base" src="docs/screenshots/invaders.png" /></td>
  </tr>
  <tr>
    <td align="center">Mr. Do!</td>
    <td align="center">Bagman</td>
    <td align="center">Space Invaders</td>
  </tr>
  <tr>
    <td><img width="320" alt="Phoenix: the first wave of birds above the player's ship" src="docs/screenshots/phoenix.png" /></td>
    <td><img width="320" alt="Bomb Jack: Jack among the bombs in front of the Sphinx and a pyramid" src="docs/screenshots/bombjack.png" /></td>
    <td><img width="320" alt="Pinball Action: the pinball table" src="docs/screenshots/pbaction.png" /></td>
  </tr>
  <tr>
    <td align="center">Phoenix</td>
    <td align="center">Bomb Jack</td>
    <td align="center">Pinball Action</td>
  </tr>
  <tr>
    <td><img width="320" alt="Star Force: the player's ship over a space fortress" src="docs/screenshots/starforc.png" /></td>
    <td><img width="320" alt="Donkey Kong Jr.: the vines and platforms, Donkey Kong in his cage at the top" src="docs/screenshots/dkongjr.png" /></td>
    <td><img width="320" alt="Donkey Kong 3: Donkey Kong between the vines of the greenhouse, with the bees" src="docs/screenshots/dkong3.png" /></td>
  </tr>
  <tr>
    <td align="center">Star Force</td>
    <td align="center">Donkey Kong Jr.</td>
    <td align="center">Donkey Kong 3</td>
  </tr>
  <tr>
    <td><img width="320" alt="BurgerTime: the girders and ladders with the parts of the burgers" src="docs/screenshots/btime.png" /></td>
    <td><img width="320" alt="Bump 'n' Jump: the road with the player's car among the other cars" src="docs/screenshots/bnj.png" /></td>
    <td><img width="320" alt="Vanguard: the ship in a cave, with enemy ships and an explosion" src="docs/screenshots/vanguard.png" /></td>
  </tr>
  <tr>
    <td align="center">BurgerTime</td>
    <td align="center">Bump 'n' Jump</td>
    <td align="center">Vanguard</td>
  </tr>
  <tr>
    <td><img width="320" alt="Fantasy: the balloon over the sea and an island" src="docs/screenshots/fantasy.png" /></td>
    <td><img width="320" alt="Nibbler: the snake in the maze" src="docs/screenshots/nibbler.png" /></td>
    <td><img width="320" alt="Time Pilot: the plane among the clouds and the biplanes of 1910" src="docs/screenshots/timeplt.png" /></td>
  </tr>
  <tr>
    <td align="center">Fantasy</td>
    <td align="center">Nibbler</td>
    <td align="center">Time Pilot</td>
  </tr>
  <tr>
    <td><img width="320" alt="Pooyan: the wolves coming down on balloons, the mother pig in the lift on the right" src="docs/screenshots/pooyan.png" /></td>
    <td><img width="320" alt="Tutankham: the explorer in the tomb, with its creatures" src="docs/screenshots/tutankhm.png" /></td>
    <td><img width="320" alt="Roc'n Rope: the cliffs with their ledges, the explorer and the dinosaurs" src="docs/screenshots/rocnrope.png" /></td>
  </tr>
  <tr>
    <td align="center">Pooyan</td>
    <td align="center">Tutankham</td>
    <td align="center">Roc'n Rope</td>
  </tr>
  <tr>
    <td><img width="320" alt="Circus Charlie: Charlie riding the lion towards a ring of fire" src="docs/screenshots/circusc.png" /></td>
    <td><img width="320" alt="Mappy: the mansion with its floors, trampolines, doors and the cats" src="docs/screenshots/mappy.png" /></td>
    <td><img width="320" alt="The Tower of Druaga: Gilgamesh in the maze of the first floor, with the slimes" src="docs/screenshots/todruaga.png" /></td>
  </tr>
  <tr>
    <td align="center">Circus Charlie</td>
    <td align="center">Mappy</td>
    <td align="center">The Tower of Druaga</td>
  </tr>
  <tr>
    <td><img width="320" alt="Gaplus: a formation of aliens above the player's ship" src="docs/screenshots/gaplus.png" /></td>
    <td><img width="320" alt="Gyruss: the ship on its circle, with a wave of enemies coming in" src="docs/screenshots/gyruss.png" /></td>
    <td><img width="320" alt="Xevious: the Solvalou over the forest, with a ground target" src="docs/screenshots/xevious.png" /></td>
  </tr>
  <tr>
    <td align="center">Gaplus</td>
    <td align="center">Gyruss</td>
    <td align="center">Xevious</td>
  </tr>
  <tr>
    <td><img width="320" alt="Green Beret: the soldier on the first bridge, attacked from both sides" src="docs/screenshots/gberet.png" /></td>
    <td><img width="320" alt="Hyper Sports: skeet shooting, the shooter waiting for the first target" src="docs/screenshots/hyperspt.png" /></td>
    <td><img width="320" alt="Jail Break: a police officer in a street with escaped convicts" src="docs/screenshots/jailbrek.png" /></td>
  </tr>
  <tr>
    <td align="center">Green Beret</td>
    <td align="center">Hyper Sports</td>
    <td align="center">Jail Break</td>
  </tr>
  <tr>
    <td><img width="320" alt="Konami's Ping-Pong: the table with the two bats" src="docs/screenshots/pingpong.png" /></td>
    <td><img width="320" alt="Mikie: the class room with the pupils at their desks and the teacher" src="docs/screenshots/mikie.png" /></td>
    <td><img width="320" alt="Mr. Goemon: Goemon in mid-air, swinging his pipe" src="docs/screenshots/mrgoemon.png" /></td>
  </tr>
  <tr>
    <td align="center">Konami's Ping-Pong</td>
    <td align="center">Mikie</td>
    <td align="center">Mr. Goemon</td>
  </tr>
  <tr>
    <td><img width="320" alt="Road Fighter: the red car on a forking road at 337 km/h" src="docs/screenshots/roadf.png" /></td>
    <td><img width="320" alt="Shao-lin's Road: the temple with its three floors, a kick scoring 1000 points" src="docs/screenshots/shaolins.png" /></td>
    <td><img width="320" alt="Super Basketball: the players around the centre circle" src="docs/screenshots/sbasketb.png" /></td>
  </tr>
  <tr>
    <td align="center">Road Fighter</td>
    <td align="center">Shao-lin's Road</td>
    <td align="center">Super Basketball</td>
  </tr>
  <tr>
    <td><img width="320" alt="Time Pilot '84: the ship among tanks and aircraft over a city" src="docs/screenshots/tp84.png" /></td>
    <td><img width="320" alt="Track &amp; Field: the long jump, taken off at 42 degrees" src="docs/screenshots/trackfld.png" /></td>
    <td><img width="320" alt="Yie Ar Kung-Fu: Oolong hits Buchu" src="docs/screenshots/yiear.png" /></td>
  </tr>
  <tr>
    <td align="center">Time Pilot '84</td>
    <td align="center">Track &amp; Field</td>
    <td align="center">Yie Ar Kung-Fu</td>
  </tr>
</table>

***

## GalaginoPlus

pico-galagino follows [GalaginoPlus](https://github.com/VirtualClaudioBoy/GalaginoPlus) by VirtualClaudioBoy, a fork of Galagino with 48 games, and plays 47 of them. Scrambled Egg is left out: its set is not available from the source updateAll downloads from. The twelve Konami games after Xevious in [Game data](#game-data), from Green Beret to Yie Ar Kung-Fu, are not in GalaginoPlus: they were made by Jose ([SolverTwins](https://github.com/SolverTwins)) for his [pico-bootLoader-extra](https://github.com/SolverTwins/pico-bootLoader-extra). Phoenix and Moon Cresta use the same folders and sets as [pico-phoenix](https://github.com/PicoPlus-devel/pico-phoenix) and [pico-mooncresta](https://github.com/PicoPlus-devel/pico-mooncresta).

***

## Game data

Each game needs one MAME ROM set, the same set Galagino is built from. Copy each set to its folder on the SD card:

| Game | MAME set | Zip file | Folder | Files |
| --- | --- | --- | --- | --- |
| Pac-Man | `pacman` (Midway), a clone of `puckman` | `puckman.zip` (merged) or `pacman.zip` | `/roms/arcade/PACMAN` | 10 |
| Galaga | `galaga` (Namco rev. B) | `galaga.zip` | `/roms/arcade/GALAGA` | 13 |
| Donkey Kong | `dkong` (US set 1) | `dkong.zip` | `/roms/arcade/DONKEYKONG` | 15 |
| Frogger | `frogger` | `frogger.zip` | `/roms/arcade/FROGGER` | 9 |
| Dig Dug | `digdug` (rev 2) | `digdug.zip` | `/roms/arcade/DIGDUG` | 19 |
| 1942 | `1942` (Revision B) | `1942.zip` | `/roms/arcade/1942` | 25 |
| Ms. Pac-Man | `mspacman` | `mspacman.zip` | `/roms/arcade/MSPACMAN` | 13 |
| Pengo | `pengoja` (315-5010 type, rev. C) | `pengo.zip` | `/roms/arcade/PENGO` | 14 |
| Crush Roller | `crush` (set 1) | `crush.zip` | `/roms/arcade/CRUSHROLLER` | 10 |
| Eyes | `eyes` (US, set 1) | `eyes.zip` | `/roms/arcade/EYES` | 10 |
| Mr. TNT | `mrtnt` | `mrtnt.zip` | `/roms/arcade/MRTNT` | 10 |
| Lizard Wizard | `lizwiz` | `lizwiz.zip` | `/roms/arcade/LIZARDWIZARD` | 12 |
| The Glob | `theglobp` (Pac-Man hardware), a clone of `suprglob` | `suprglob.zip` (merged) or `theglobp.zip` | `/roms/arcade/THEGLOB` | 8 |
| Ali Baba and 40 Thieves | `alibaba` | `alibaba.zip` | `/roms/arcade/ALIBABA` | 15 |
| Galaxian | `galaxian` (Namco set 1) | `galaxian.zip` | `/roms/arcade/GALAXIAN` | 8 |
| Moon Cresta | `mooncrst` (Nichibutsu) | `mooncrst.zip` | `/roms/arcade/MOONCRESTA` | 13 |
| Scramble | `scramble` | `scramble.zip` | `/roms/arcade/SCRAMBLE` | 14 |
| Super Cobra | `scobra` | `scobra.zip` | `/roms/arcade/SUPERCOBRA` | 12 |
| Turtles | `turtles` | `turtles.zip` | `/roms/arcade/TURTLES` | 10 |
| Amidar | `amidar1` (older), a clone of `amidar` | `amidar.zip` | `/roms/arcade/AMIDAR` | 9 |
| Anteater | `anteater` | `anteater.zip` | `/roms/arcade/ANTEATER` | 9 |
| Van-Van Car | `vanvan` | `vanvan.zip` | `/roms/arcade/VANVANCAR` | 9 |
| Lady Bug | `ladybug` | `ladybug.zip` | `/roms/arcade/LADYBUG` | 13 |
| Mr. Do! | `mrdo` | `mrdo.zip` | `/roms/arcade/MRDO` | 13 |
| Bagman | `bagmanm2` (on Moon Cresta hardware), a clone of `bagman` | `bagman.zip` (merged) or `bagmanm2.zip` | `/roms/arcade/BAGMAN` | 6 |
| Space Invaders | `invaders` | `invaders.zip` | `/roms/arcade/SPACEINVADERS` | 4 |
| Phoenix | `phoenix` (Amstar, set 1) | `phoenix.zip` | `/roms/arcade/PHOENIX` | 14 |
| Bomb Jack | `bombjack` | `bombjack.zip` | `/roms/arcade/BOMBJACK` | 16 |
| Pinball Action | `pbaction` | `pbaction.zip` | `/roms/arcade/PINBALLACTION` | 14 |
| Star Force | `starforc` | `starforc.zip` | `/roms/arcade/STARFORCE` | 19 |
| Donkey Kong Jr. | `dkongjrj` (Japan), a clone of `dkongjr` | `dkongjr.zip` (merged) or `dkongjrj.zip` | `/roms/arcade/DONKEYKONGJR` | 13 |
| Donkey Kong 3 | `dkong3` | `dkong3.zip` | `/roms/arcade/DONKEYKONG3` | 15 |
| BurgerTime | `btime` (Data East set 1) | `btime.zip` | `/roms/arcade/BURGERTIME` | 15 |
| Bump 'n' Jump | `bnjm` (Midway), a clone of `brubber` | `brubber.zip` (merged) | `/roms/arcade/BUMPNJUMP` | 9 |
| Vanguard | `vanguard` (SNK, set 1) | `vanguard.zip` | `/roms/arcade/VANGUARD` | 14 |
| Fantasy | `fantasyu` (US) | `fantasyu.zip` | `/roms/arcade/FANTASY` | 16 |
| Nibbler | `nibbler6` (rev. 6), a clone of `nibbler` | `nibbler.zip` (merged) | `/roms/arcade/NIBBLER` | 16 |
| Time Pilot | `timeplt` | `timeplt.zip` | `/roms/arcade/TIMEPILOT` | 11 |
| Pooyan | `pooyan` | `pooyan.zip` | `/roms/arcade/POOYAN` | 13 |
| Tutankham | `tutankhm` | `tutankhm.zip` | `/roms/arcade/TUTANKHAM` | 17 |
| Roc'n Rope | `rocnrope` | `rocnrope.zip` | `/roms/arcade/ROCNROPE` | 16 |
| Circus Charlie | `circusc` | `circusc.zip` | `/roms/arcade/CIRCUSCHARLIE` | 18 |
| Mappy | `mappy` (US) | `mappy.zip` | `/roms/arcade/MAPPY` | 11 |
| The Tower of Druaga | `todruaga` (new version) | `todruaga.zip` | `/roms/arcade/TOWEROFDRUAGA` | 10 |
| Gaplus | `galaga3` (Galaga 3), a clone of `gaplus` | `gaplus.zip` (merged) | `/roms/arcade/GAPLUS` | 19 |
| Gyruss | `gyruss` (Konami) | `gyruss.zip` | `/roms/arcade/GYRUSS` | 15 |
| Xevious | `xevious` (Namco) | `xevious.zip` | `/roms/arcade/XEVIOUS` | 26 |
| Green Beret | `gberet` | `gberet.zip` | `/roms/arcade/GREENBERET` | 11 |
| Hyper Sports | `hyperspt` | `hyperspt.zip` | `/roms/arcade/HYPERSPORTS` | 24 |
| Jail Break | `jailbrek` | `jailbrek.zip` | `/roms/arcade/JAILBREAK` | 13 |
| Konami's Ping-Pong | `pingpong` | `pingpong.zip` | `/roms/arcade/PINGPONG` | 7 |
| Mikie | `mikie` | `mikie.zip` | `/roms/arcade/MIKIE` | 14 |
| Mr. Goemon | `mrgoemon` | `mrgoemon.zip` | `/roms/arcade/MRGOEMON` | 8 |
| Road Fighter | `roadf` (set 1) | `roadf.zip` | `/roms/arcade/ROADFIGHTER` | 16 |
| Shao-lin's Road | `shaolins` (set 1), a clone of `kicker` | `kicker.zip` (merged) or `shaolins.zip` | `/roms/arcade/SHAOLINSROAD` | 12 |
| Super Basketball | `sbasketb` (version I) | `sbasketb.zip` | `/roms/arcade/SUPERBASKETBALL` | 14 |
| Time Pilot '84 | `tp84` (set 1) | `tp84.zip` | `/roms/arcade/TIMEPILOT84` | 17 |
| Track & Field | `trackfld` | `trackfld.zip` | `/roms/arcade/TRACKANDFIELD` | 17 |
| Yie Ar Kung-Fu | `yiear` (program code I) | `yiear.zip` | `/roms/arcade/YIEARKUNGFU` | 10 |

A set can be copied in either form:

- **The zip file as it is.** Merged, split and non-merged sets all work. In a merged `puckman.zip` the Midway Pac-Man files are in the clone subfolders of the archive and its colour and sound PROMs carry the parent's names; they are found all the same. With a split set, copy `pacman.zip` together with `puckman.zip`.
- **The files, unzipped.** A subfolder named after the set (for example `/roms/arcade/GALAGA/galaga`), which unzipping commonly produces, is searched as well.

Files are recognised by their size and CRC32, so their names and their place in an archive do not matter, and a corrupt or different file is never loaded.

**updateAll installs the sets.** `updateAll.exe`, a program for Windows 10 and 11, is included in every release of pico-galagino, among the files at the end of the release page. It runs on a computer with the SD card inserted: it takes the MAME zips from a folder of your choice, downloads those that are missing, and writes the sets, unzipped, into the folders above. It is a single file and needs no installation. The program is not signed, so Windows may show "Windows protected your PC" the first time it is started; select **More info**, then **Run anyway**.

1. Start `updateAll.exe`. It selects a removable drive by itself; under **SD card**, check that it is the card, or choose another.
2. Under **Zip folder**, choose the folder with the MAME zips you already have, if any.
3. Untick the sets that are not wanted. updateAll also installs the sets of other applications of this family, such as pico-outrun and pico-dragonslair. The **Status** column shows which sets are already complete on the card.
4. Select **Install**.

By default, zips that are not in the zip folder are downloaded from [ArcadeROMsDB_MiSTer](https://github.com/zakk4223/ArcadeROMsDB_MiSTer), a third-party database that is not part of this project. The user is responsible for holding the rights to the ROM sets, whether they are supplied as zips or downloaded. To use only your own zips, untick **Download missing files**.

updateAll is maintained in [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader), whose SD-card archive carries it as well. The same installer is also available there as a Python script, `updateAll.py`, for Linux and macOS, and as a PowerShell script, `updateAll.ps1`. The [updateAll README](https://github.com/PicoPlus-devel/pico-bootLoader/blob/main/updateAll/README.md) describes all three and their options. The board does not create the folders itself.

The game menu lists the games whose sets are complete. When no set is found, the board shows a screen that explains where the sets go. **SELECT** opens the settings menu from that screen; its *USB drive mode* shows the SD card on a computer, so the sets can be copied to it without removing the card. After leaving the menu, the board restarts and looks for the sets again.

Like Galagino, the emulator converts the graphics, colour and sound PROMs into its own formats; it does so on the board when a game starts, which takes a fraction of a second. Clones and bootlegs other than the sets listed are not supported.

**Large games run from PSRAM, or from flash.** A game is read from the card each time it starts. The data of a large game (1942, Bomb Jack, Pinball Action, Star Force, Donkey Kong 3, BurgerTime, Bump 'n' Jump, Tutankham, Roc'n Rope, Circus Charlie, The Tower of Druaga, Gaplus, Gyruss, Xevious and the twelve Konami games from Green Beret on) does not fit in the internal SRAM: on boards with PSRAM it is kept there; boards without PSRAM keep it in their flash memory instead. The board copies such a set into flash the first time the game is started: it shows a notice, restarts, copies the set with a dark screen and a blinking LED, which takes a few seconds, and starts the game. Later starts use the copy, also without the SD card. Attract mode does the same when it chooses such a game, and carries on after the restart. Under pico-bootLoader, the board returns to picoGalagino after the restart. When the flash is full, the copy made longest ago makes room. The flash used is everything after the program, as large as the flash chip itself reports, not only the size the board type usually carries.

***

## Supported hardware

pico-galagino runs on every RP2350 configuration of this family, with both video back-ends. RP2040 boards are not supported.

All the games run on every board. The converted graphics of 1942 take about 230 KB, more than the internal SRAM leaves free: on boards with PSRAM (for example the Adafruit Fruit Jam) they are kept there, and on boards without PSRAM in a copy in flash, made the first time the game is started (see [Game data](#game-data)).

| HW_CONFIG | Hardware | Video | Binary |
| --- | --- | --- | --- |
| 1 | Pimoroni Pico DV Demo Base with a Raspberry Pi Pico 2 | PicoDVI | `picoGalagino_PimoroniDVI_pico2_arm.uf2` |
| 2 | Adafruit DVI Breakout and microSD breakout with a Raspberry Pi Pico 2, or the PicoNES PCB | HSTX | `picoGalagino_AdafruitDVISD_pico2_arm.uf2` |
| 5 | Adafruit Metro RP2350 | HSTX | `picoGalagino_AdafruitMetroRP2350_arm.uf2` |
| 6 | Waveshare RP2350-Zero with custom PCB | PicoDVI | `picoGalagino_WaveShareRP2350ZeroWithPCB_arm.uf2` |
| 7 | Waveshare RP2350-PiZero | PicoDVI | `picoGalagino_WaveShareRP2350PiZero_arm_piousb.uf2` |
| 8 | Adafruit Fruit Jam | HSTX | `picoGalagino_AdafruitFruitJam_arm_piousb.uf2` |
| 9 | Waveshare RP2350-USB-A | PicoDVI | `picoGalagino_WaveShare2350USBA_arm_piousb.uf2` |
| 10 | Spotpear HDMI with a Raspberry Pi Pico 2 | PicoDVI | `picoGalagino_SpotpearHDMI_pico2_arm.uf2` |
| 12 | Murmulator M1 with a Raspberry Pi Pico 2 | PicoDVI | `picoGalagino_MurmulatorM1_pico2_arm.uf2` |
| 13 | Murmulator M2 | HSTX | `picoGalagino_MurmulatorM2_arm.uf2` |
| 14 | Adafruit Feather RP2350 with HSTX Port and TLV320DAC3100 I2S DAC | HSTX | `picoGalagino_AdafruitFeatherRP2350_TLV320DAC3100_arm_piousb.uf2` |
| 15 | Olimex RP2040-PICO-PC with a Raspberry Pi Pico 2 | HSTX | `picoGalagino_OlimexPicoPC_arm.uf2` |
| 17 | Pico Computer 3 | HSTX | `picoGalagino_PicoComputer3_arm.uf2` |
| 18 | PCB for the Waveshare RP2350-PiZero | HSTX | `picoGalagino_WaveShareRP2350PiZeroLiuPCB_arm_piousb.uf2` |
| 19 | Adafruit Fruit Jam with the Fruit Jam Touch Deck 2.8" | LCD | `picoGalagino_AdafruitFruitJamTouchDeck_arm_piousb.uf2` |
| 20 | PicoPocket and PicoPocket Royale handhelds with a Raspberry Pi Pico 2 | LCD | `picoGalagino_PicoPocket_arm.uf2` |

The [PCB for the Waveshare RP2350-PiZero](https://github.com/PicoPlus-devel/pico-infonesPlus#pcb-with-waveshare-rp2350-pizero) (HW_CONFIG 18), designed by Liu Szuping.

The Adafruit Fruit Jam can also be used with the [Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562) display instead of a monitor (HW_CONFIG 19); see [Fruit Jam Touch Deck](#fruit-jam-touch-deck). The PicoPocket and PicoPocket Royale handhelds (HW_CONFIG 20), with a Raspberry Pi Pico 2, run it with their own display, buttons and speaker; see [PicoPocket and PicoPocket Royale](#picopocket-and-picopocket-royale).

With *Tate mode* off, every line of the game is shown, scaled to the height of the screen. Boards with HSTX output mix two lines of the picture where a screen line falls between them; boards with PicoDVI output show each line of the picture on one or two screen lines. See [Display and tate mode](#display-and-tate-mode).

For wiring and assembly instructions, see the setup sections of the [pico-infonesPlus README](https://github.com/PicoPlus-devel/pico-infonesPlus#setup). To flash a board, hold BOOTSEL while connecting it over USB, then copy the `.uf2` file onto the USB drive that appears.

Audio is sent over HDMI. Boards with an I2S DAC (configurations 8, 13, 14, 17 and 18) can use it instead through the *External Audio* setting; on the Fruit Jam, plugging in headphones selects it automatically. Configuration 15 also plays the sound on its PWM audio jack. Configuration 19 has no HDMI output and always plays the sound through the speaker or the headphone jack of the Fruit Jam, configuration 20 through the speaker of the handheld (on the PicoPocket Royale also its headphone jack).

***

## Fruit Jam Touch Deck

<img src="docs/images/TouchDeck.jpg" width="400" alt="The Fruit Jam Touch Deck 2.8-inch display (Rev A) on a Fruit Jam">

The [Adafruit Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562) is a 320 x 240 display that plugs onto the Fruit Jam and is used instead of a monitor. There is no HDMI output. Flash `picoGalagino_AdafruitFruitJamTouchDeck_arm_piousb.uf2` instead of the Fruit Jam binary.

- With *Tate mode* off, the picture is shown upright, and all its 288 or 256 lines are scaled to the 240 lines of the display; a line of the display that falls between two lines of the picture shows a mix of both. *Bottom left* and *Bottom right* show it one pixel of the game to one pixel of the display, for the Fruit Jam turned on its side as described for a monitor; see [Display and tate mode](#display-and-tate-mode). The setting applies to the game menu as well.
- The settings menu does not offer the screen mode, the scanline type, *External Audio* or the overscan fix for the menus: the display has no scanlines and no overscan, and the sound always comes from the speaker or the headphone jack of the Fruit Jam.
- The touch screen and the buttons of the Touch Deck are not used.
- The USB-C port of the Fruit Jam appears on a computer as a serial port that carries the emulator's log messages, and in USB drive mode also as a drive. Entering and leaving USB drive mode disconnects and reconnects the serial port for about a second, as the drive is added to it and removed again.

***

## PicoPocket and PicoPocket Royale

| PicoPocket | PicoPocket Royale |
|:--|:--|
| <img src="docs/images/PicoPocket.jpg" height="320" alt="A PicoPocket handheld"> | <img src="docs/images/PicoPocketRoyale.jpg" height="320" alt="A PicoPocket Royale with the pico-infonesPlus menu on its display"> |
| Photo: [Megazoid](https://github.com/Megazoids-Hut) | Photo: [Gavin Knight](https://github.com/DynaMight1124) |

The [PicoPocket](https://github.com/Megazoids-Hut/PicoPocket) and the [PicoPocket Royale](https://github.com/Megazoids-Hut/PicoPocket-Royale) are handhelds by Megazoid's Hut, built around a Raspberry Pi Pico or Pico 2. They have a 320x240 display, a D-pad, four buttons, a speaker and a microSD card slot. The PicoPocket is also described on [Hackster.io](https://www.hackster.io/megazoid/picopocket-cb00f7). Both use the same file, `picoGalagino_PicoPocket_arm.uf2`. This emulator needs an RP2350, so it runs only on the Pico 2 versions of the handhelds.

- **Controls:** the D-pad, A and B are the controls of player 1, with the buttons of a NES controller: **B** fires and **A** is the game's second button; in the games without one, A fires as well. X (top left) is SELECT, which inserts a coin, and Y (top right) is START, so X + Y opens the settings menu.
- **Picture:** as on the [Fruit Jam Touch Deck](#fruit-jam-touch-deck), and the settings menu leaves out the same entries. The display takes about 19.5 ms to receive a picture, so it shows about 51 pictures per second; the game itself keeps its full speed.
- **Colors:** the display of the PicoPocket (2 inch) needs its colors inverted, the display of the PicoPocket Royale (2.8 inch) does not. Colors are not inverted by default. If the picture looks like a photographic negative, set **Invert Colors** in the settings menu to ON. The choice is stored in `/lcd.txt` on the SD card and applies to every emulator and to [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader). The file can also be written on a computer: the line `INVERT=1` inverts the colors, `INVERT=0` does not.
- **Sound:** through the speaker, and on the PicoPocket Royale also through the headphone jack. *Volume* in the settings menu sets the level.
- **No PSRAM:** the large games are copied into the handheld's flash the first time they start; see [Game data](#game-data).

***

## Controls

In the game menu, **up** and **down** select a game, **left** and **right** move three games at a time, and **A** or **START** starts it. **SELECT** opens the settings menu. After quitting a game, the menu shows the game that was just played.

**Attract mode.** After 20 seconds without input, the menu runs on like a reel and starts a game, as in Galagino. The game runs its demonstration for three minutes; then the menu chooses the next one. Every game is shown once, in shuffled order, before any game comes back. Any button stops attract mode; it starts again the next time the game menu is shown.

In a game, **B** on a NES controller fires and **A** is the game's second button; in the games without one, A fires as well. On a controller with four face buttons (SNES, Xbox, PlayStation, Wii Classic), the *Button Layout* setting in the settings menu chooses the buttons, as in pico-infonesPlus. **NES**, the default, uses them as a NES controller: the bottom button fires, the right one is the second button and the left and top ones fire as well. **SNES** uses them as SNES games do: the left button fires, the bottom one is the second button and the right and top ones fire as well. All arcade games share the setting.

| Action | NES controller | Button Layout SNES | Button Layout NES | Keyboard |
| --- | --- | --- | --- | --- |
| Fire (Galaga, Dig Dug: pump, 1942, Space Invaders, Phoenix, Star Force, Fantasy, Donkey Kong 3: spray, Time Pilot, Pooyan, Gaplus, Gyruss, Xevious: the zapper); fire in each direction in turn (Vanguard); fire left and right (Tutankham); pepper (BurgerTime); jump (Donkey Kong, Donkey Kong Jr., Bomb Jack, Bump 'n' Jump, Circus Charlie); push ice (Pengo); throw the ball (Mr. Do!); open doors (Mappy); the sword (The Tower of Druaga); the harpoon (Roc'n Rope); shoot (Jail Break, Time Pilot '84); the knife (Green Beret); the pipe (Mr. Goemon); kick (Shao-lin's Road); punch, with a direction (Yie Ar Kung-Fu); accelerate (Road Fighter); run (Track & Field, Hyper Sports); dribble (Super Basketball); the backhand (Konami's Ping-Pong); throw (Mikie); the game's button (Eyes, Mr. TNT, Lizard Wizard, Ali Baba, Van-Van Car, Bagman); act (The Glob); right flipper (Pinball Action) | B | Y, A or X | B, Y or X | Z, C or V |
| Fire as well; in 1942 the loop; in The Glob the elevator; in Scramble and Super Cobra the bombs; in Phoenix the shield; in Pinball Action the left flipper; in Tutankham the flash bomb; in Roc'n Rope the flash; in Xevious the blaster (bombs); in Time Pilot '84 the missile; in Green Beret the weapon that was picked up; in Jail Break the choice of weapon; in Shao-lin's Road the jump; in Yie Ar Kung-Fu the kick, with a direction; in Road Fighter the high gear, once the car is moving; in Track & Field and Hyper Sports run as well; in Super Basketball shoot; in Konami's Ping-Pong the serve and the forehand; in Mikie the head butt | A | B | A | X |

**Games with three buttons.** In Super Basketball, Track & Field and Hyper Sports, the face buttons that fire as well in the other games, and the shoulder buttons, are the third button: pass in Super Basketball, jump or throw in the other two. On a NES controller, press **A** and **B** together to pass, and **up** to jump or throw. In Track & Field and Hyper Sports, pressing **B** and **A** in turn, or **left** and **right**, makes the athlete run.

The two layout columns name the buttons as on a SNES controller. On an Xbox pad, SNES Y, B, A and X are X, A, B and Y; on a PlayStation pad they are Square, Cross, Circle and Triangle.

| Controller | Function |
| --- | --- |
| D-pad | Joystick |
| SELECT | Insert a coin (on release) |
| START | 1 player start |
| START on a second USB controller | 2 player start |
| START + A | Frame rate display on/off |
| SELECT + START | Settings menu |
| SELECT in the game menu | Settings menu (on release) |

Pac-Man, Ms. Pac-Man, Crush Roller, Frogger, Lady Bug and Nibbler have no button besides the joystick. In Pinball Action, left and right work the flippers as well, down shoots the ball and up nudges the table. Two players take turns on the same controls.

Bomb Jack checks its ROMs and RAM for about 20 seconds after it starts, Mikie and Shao-lin's Road for about 12, Xevious for about 10, as the arcade board does, and takes coins only after that. The sound effects of Vanguard, Fantasy and Nibbler (made by SN76477 chips and discrete circuits) and their speech are not emulated; their music is. Neither are the explosion sounds of Gaplus, which its arcade board plays from a recording, and of Xevious, the starfield of Tutankham and the filters of the Konami sound boards.

USB game controllers, NES and SNES controllers on the GPIO ports and the Wii Classic controller are supported, as in the other emulators of this family. On the PicoPocket handhelds, their own buttons are the controls of player 1; see [PicoPocket and PicoPocket Royale](#picopocket-and-picopocket-royale). A USB keyboard plays as a NES controller: the arrow keys are the joystick, **S** is START and **A** is SELECT. Fire and the second button each have their own rapid fire setting, named after the NES controller's buttons: *Rapid Fire on B* for fire and *Rapid Fire on A* for the second button where it fires. So one of them can fire single shots and the other fire automatically; the other buttons that fire do so with single shots. The coin is inserted when SELECT is released, and only when no other button was pressed while it was held, so opening the settings menu does not insert a coin. While START is held, A switches the frame rate display (top left, in the border) on or off, and the other face buttons do nothing.

The DIP switches have Galagino's settings for its six games: an upright cabinet, 1 coin for 1 credit, three lives (Pac-Man, Galaga, Donkey Kong, Frogger, Dig Dug) or two (1942), and the default bonus lives. The other games have MAME's default settings, which are much the same: 1 coin for 1 credit and three lives. The exceptions are Gyruss, which starts with five lives at difficulty 2 of 8, as in GalaginoPlus, The Tower of Druaga, which starts with five lives, Yie Ar Kung-Fu, which starts with three lives where MAME has one, and Vanguard and Fantasy, which give 2 credits per coin. The DIP switches of every game can be changed in the settings menu; see [DIP switches](#dip-switches).

***

## Display and tate mode

Most of the games were made for a monitor mounted on its side. Pac-Man and the other games on its board, Galaga and Dig Dug have a picture 224 pixels wide and 288 pixels tall; Donkey Kong, Frogger, 1942 and the games of the Galaxian board (Galaxian, Moon Cresta, Scramble, Super Cobra, Turtles, Amidar, Anteater) one 224 pixels wide and 256 pixels tall, as have Road Fighter, Mikie, Shao-lin's Road, Super Basketball and Time Pilot '84. The *Tate mode* setting chooses how it is shown:

| Tate mode | Picture | For |
| --- | --- | --- |
| Off (default) | Turned upright and shown in the centre of the screen. All 288 or 256 lines are scaled to the height of the screen. On boards with HSTX video output, a screen line that falls between two lines of the picture shows a mix of both. On boards with PicoDVI output, each line of the picture is shown on one or two screen lines. | A normal monitor or TV |
| Bottom left | The original picture, unrotated and pixel exact. | A monitor turned 90 degrees clockwise, so that its bottom edge is on the left |
| Bottom right | The same picture, rotated by 180 degrees. | A monitor turned 90 degrees counter-clockwise, so that its bottom edge is on the right |

The setting applies to the game menu as well, takes effect immediately and is saved with the other settings. The settings menu itself is not rotated.

<table>
  <tr>
    <td><img width="320" alt="Tate mode Bottom left: Galaga shown unrotated, the score along the left edge" src="docs/screenshots/tate-bottom-left.png" /></td>
    <td><img width="320" alt="Tate mode Bottom right: the same picture rotated by 180 degrees, the score along the right edge" src="docs/screenshots/tate-bottom-right.png" /></td>
  </tr>
  <tr>
    <td align="center">Bottom left</td>
    <td align="center">Bottom right</td>
  </tr>
</table>

Both pictures appear upright once the monitor is turned as described in the table above.

Green Beret, Hyper Sports, Jail Break, Konami's Ping-Pong, Mr. Goemon, Track & Field and Yie Ar Kung-Fu were made for a normal, horizontal monitor. Their picture is 256 pixels wide and 224 pixels tall and is shown pixel exact, without scaling. It is not turned, whatever *Tate mode* is set to.

***

## Settings menu

**SELECT + START** opens the settings menu during a game; in the game menu, **SELECT** alone does. Besides *Tate mode*, it offers the screen mode with or without scanlines (on boards with HSTX output; PicoDVI boards have no scanlines), the FPS overlay, audio on/off, the button layout, rapid fire on A and on B, the external audio output, the volume of the speaker or audio jack on the Fruit Jam, the Feather RP2350 with the TLV320DAC3100, the Olimex RP2040-PICO-PC and the PicoPocket handhelds (a short tune plays while it is selected), *Invert Colors* on the PicoPocket handhelds, the Fruit Jam VU meter, the controller test, BOOTSEL mode, USB drive mode, the [theme, startup tune and button clicks](#graphical-menu) of the menu and *System info*. In a game it also offers *Reset game*, *Quit game*, which returns to the game menu, and the game's [DIP switches](#dip-switches). When started from pico-bootLoader, it also offers *Return to boot loader*. On boards with PSRAM it also offers *Disable PSRAM*.

The settings are stored on the SD card in `/settings_ARC.dat`, a file shared by all arcade games of this family. The games have no save states.

**Disable PSRAM** is a testing aid: set to **YES**, it restarts the board when the settings are closed. The board then runs as a board without PSRAM, so the large games are copied into flash the first time they are started. Set it to **NO** to return to normal. The setting is stored in the flash of the board, not on the SD card, and a firmware update can reset it to **NO**.

### Graphical menu

<img src="docs/screenshots/graphical-menu.png" alt="The splash screen, the settings over a running game, the game's DIP switches and a message about the game files">

- The settings and the messages have the same look, with the colors selected with **Theme** in the settings menu: *Dark*, *Light* or *NES grey*. The settings open in a panel; during a game, the game remains visible around and through it.
- Changed settings are saved when the settings are closed, also when that is done with an entry such as *Reset Game*. **UNDO** takes back the changes made since the settings were opened, and **DEFAULT** restores the default values; SELECT goes to these two buttons. A change that restarts the board or the game asks for confirmation first.
- The monitor of the cabinet on the splash screen shows a title screen and a few seconds of the game, repeated for as long as the splash screen is shown.
- A short tune is played with the splash screen, and the line under the title ends in a firework on its last chord. The game menu then appears. The tune starts 4 seconds after the video signal, because a monitor needs a few seconds before it shows a picture. Any button closes the splash screen and ends the tune. The tune can be turned off with **Startup tune** in the settings menu. The splash screen is not shown when the emulator is started from pico-bootLoader.
- With **Button clicks** in the settings menu, a short click is heard when a button is pressed in the game menu or the settings. It is off by default.
- **System info** in the settings menu shows the version, the board the program was built for, a QR code that links to this repository, and the available space and size of the SD card, the flash memory, the internal SRAM and PSRAM.

### DIP switches

While a game is running, the settings menu also lists the DIP switches of that game, at most eight rows, under a heading of their own. They do not appear in the game menu.

- A changed switch restarts the game when the settings are closed, as the game reads its switches when it starts. The menu asks for confirmation first, because the game in progress is lost. The high score table is kept.
- **UNDO** leaves the switches as they were.
- **DEFAULT** selects the values shown in bold below. These are the settings the game has when nothing was changed. In Galaga and Dig Dug, demo sounds are off by default, as in Galagino; MAME's default is on.

| Setting | Pac-Man | Galaga | Donkey Kong | Dig Dug |
| --- | --- | --- | --- | --- |
| Coinage (coins for credits) | 2 for 1, **1 for 1**, 1 for 2, free play | 4 for 1, 3 for 1, 2 for 1, **1 for 1**, 2 for 3, 1 for 2, 1 for 3, free play | 5 for 1, 4 for 1, 3 for 1, 2 for 1, **1 for 1**, 1 for 2, 1 for 3, 1 for 4 | 2 for 1, **1 for 1**, 2 for 3, 1 for 2 |
| Lives | 1, 2, **3**, 5 | 2, **3**, 4, 5 | **3**, 4, 5, 6 | 1, 2, **3**, 5 |
| Bonus life | **10000**, 15000, 20000, none | Not available | **7000**, 10000, 15000, 20000 | Not available |
| Difficulty | **Normal**, hard | **Easy**, medium, hard, hardest | Not available | **Easy**, medium, hard, hardest |
| Demo sounds | Not available | **Off**, on | Not available | **Off**, on |
| Ghost names | **Normal**, alternate | Not available | Not available | Not available |
| Continue | Not available | Not available | Not available | No, **yes** |

The other games of the Pac-Man board, and Donkey Kong Jr.:

| Game | Coinage (coins for credits) | Lives | Other settings |
| --- | --- | --- | --- |
| Ms. Pac-Man, Ali Baba | 2 for 1, **1 for 1**, 1 for 2, free play | 1, 2, **3**, 5 | Bonus life: **10000**, 15000, 20000, none. Difficulty: **normal**, hard |
| Crush Roller | 2 for 1, **1 for 1**, 1 for 2, free play | **3**, 4, 5, 6 | First maze: **easy**, hard. Teleport holes: **off**, on |
| Eyes | 2 for 1, **1 for 1**, 1 for 2, free play | 2, **3**, 4, 5 | Bonus life: **50000**, 75000, 100000, 125000 |
| Mr. TNT | 2 for 1, **1 for 1**, 1 for 2, free play | 2, **3**, 4, 5 | Bonus life: **75000**, 100000, 125000, 150000 |
| Lizard Wizard | 2 for 1, **1 for 1**, 1 for 2, free play | 2, **3**, 4, 5 | Bonus life: **75000**, 100000, 125000, 150000. Difficulty: **normal**, hard |
| The Glob | Not available | **3**, 4, 5, 6 | Difficulty: eight steps from **easiest** to hardest. Demo sounds: off, **on** |
| Pengo | Sixteen choices from 4 for 1 to 1 for 6, **1 for 1** among them; some give extra credits for more coins, for example 2 for 1 and 5 for 3 | 2, **3**, 4, 5 | Bonus life: **30000**, 50000. Difficulty: easy, **medium**, hard, hardest. Demo sounds: off, **on** |
| Van-Van Car | 2 for 1, **1 for 1**, 1 for 2, 1 for 3 | **3**, 4, 5, 6 | Bonus life: 20000 and 100000, 40000 and 140000, 70000 and 200000, **none** |
| Donkey Kong Jr. | 5 for 1, 4 for 1, 3 for 1, 2 for 1, **1 for 1**, 1 for 2, 1 for 3, 1 for 4 | **3**, 4, 5, 6 | Bonus life: **10000**, 15000, 20000, 25000 |

The games of the Galaxian board, Frogger, Lady Bug, Mr. Do! and Phoenix:

| Game | Coinage (coins for credits) | Lives | Other settings |
| --- | --- | --- | --- |
| Galaxian | 2 for 1, **1 for 1**, 1 for 2, free play | 2, **3** | Bonus life: **7000**, 10000, 12000, 20000 |
| Moon Cresta | 4 for 1, 3 for 1, 2 for 1, **1 for 1** | Not available | Free play: **off**, on. Bonus life: **30000**, 50000. Language: **English**, Japanese |
| Scramble | **1 for 1**, 1 for 2, 1 for 3, 1 for 4 | **3**, 4, 5 | None |
| Super Cobra | 2 for 1, 4 for 3, **1 for 1**, 99 credits | **3**, 4 | Continue: no, **4 times** |
| Turtles | **1 for 1**, 1 for 2, 1 for 3, 1 for 4 | 3, **4**, 5 | None |
| Amidar | Sixteen choices from 4 for 1 to 1 for 7, **1 for 1** and free play among them | **3**, 4, 5 | Bonus life: **30000 and 70000**, 50000 and 80000. Demo sounds: off, **on** |
| Anteater | **1 for 1**, 1 for 2, 1 for 3, 1 for 4 | **3**, 5 | Demo sounds: off, **on** |
| Bagman | Not available | 2, **3**, 4, 5 | Difficulty: **easy**, medium, hard, hardest. Language: **English**, French |
| Frogger | **1 for 1**, 2 for 1 | **3**, 5, 7 | None |
| Lady Bug | Ten choices from 4 for 1 to 1 for 5, **1 for 1** among them | **3**, 5 | Free play: **off**, on. Difficulty: **easy**, medium, hard, hardest. High score names: 3 letters, **10 letters** |
| Mr. Do! | Ten choices from 4 for 1 to 1 for 5, **1 for 1** among them, and free play | 2, **3**, 4, 5 | Difficulty: **easy**, medium, hard, hardest. Special and Extra: **easy**, hard |
| Phoenix | 2 for 1, **1 for 1** | **3**, 4, 5, 6 | Bonus life: **3000 and 30000**, 4000 and 40000, 5000 and 50000, 6000 and 60000 |

The Konami, Tecmo and Data East games:

| Game | Coinage (coins for credits) | Lives | Other settings |
| --- | --- | --- | --- |
| Time Pilot | Sixteen choices from 4 for 1 to 1 for 7, **1 for 1** and free play among them | **3**, 4, 5 | Bonus life: **10000 and 50000**, 20000 and 60000. Difficulty: eight steps from easiest to hardest, **4** by default. Demo sounds: off, **on** |
| Pooyan | The same sixteen choices | **3**, 4, 5 | Bonus life: **50000 and every 80000**, 30000 and every 70000. Difficulty: eight steps, **easiest** by default. Demo sounds: off, **on** |
| Roc'n Rope | The same sixteen choices | **3**, 4, 5 | Difficulty: sixteen steps, **5** by default. First bonus life: **20000** to 80000 in steps of 10000. Next bonus life: 40000, 50000, **60000**, 70000, 80000. Repeat bonus: no, **yes**. Demo sounds: off, **on** |
| Tutankham | The same sixteen choices | **3**, 4, 5 | Bonus life: **30000**, 40000. Difficulty: easy, **normal**, hard, hardest. Flash bomb: **1 per life**, 1 per game. Demo sounds: off, **on** |
| Circus Charlie | The same sixteen choices | **3**, 4, 5, 7 | Bonus life: **20000, 90000 and every 70000**, 30000, 110000 and every 80000. Difficulty: easy, **normal**, hard, hardest. Demo sounds: off, **on** |
| Gyruss | The same sixteen choices | 3, 4, **5** | Bonus life: **30000, 90000 and every 60000**, 40000, 110000 and every 70000. Difficulty: eight steps, **2** by default. Demo sounds: off, **on**. Demo music: off, **on** |
| Bomb Jack | **1 for 1**, 1 for 2, 1 for 3, 1 for 6 | 2, **3**, 4, 5 | Bird speed: easy, medium, **hard**, hardest. Enemies: easy, medium, **hard**, hardest. Special coin: **easy**, hard. Demo sounds: off, **on** |
| Pinball Action | 2 for 1, **1 for 1**, 1 for 2, 1 for 3 | Balls: 2, **3**, 4, 5 | Bonus ball: seven choices, **70000 and 200000** among them, or none. Extra: **easy**, hard. Flippers: **easy**, medium, hard, hardest. Outlanes: **easy**, medium, hard, hardest. Demo sounds: off, **on** |
| Star Force | 2 for 1, **1 for 1**, 1 for 2, 1 for 3 | 2, **3**, 4, 5 | Bonus life: seven choices, **50000** among them, or none. Difficulty: six steps, **easiest** by default. Demo sounds: off, **on** |
| BurgerTime | 2 for 1, **1 for 1**, 1 for 2, 1 for 3 | **3**, 5 | Bonus life: 10000, 15000, **20000**, 30000. Enemies: **4**, 6. End-of-level pepper: no, **yes** |
| Bump 'n' Jump | 2 for 1, **1 for 1**, 1 for 2, 1 for 3 | **3**, 5 | Bonus life: **every 30000**, every 70000, 20000 only, 30000 only. Continue: no, **yes**. Difficulty: **easy**, hard |

The remaining games:

| Game | Coinage (coins for credits) | Lives | Other settings |
| --- | --- | --- | --- |
| Vanguard | 2 for 2, 1 for 1 and 2 for 3, **1 for 2**, 1 for 2 and 2 for 5, 1 for 3, 1 for 3 and 2 for 7, 1 for 4, 1 for 6 and 2 for 13, 1 for 7 | **3**, 4, 5 | None |
| Fantasy | The same as Vanguard | **3**, 4, 5 | Continue: no, **yes** |
| Nibbler | 2 for 1, 2 for 1 and 4 for 3, **1 for 1**, 1 for 1 and 2 for 3 | **3**, 4, 5, 6 | Free play: **off**, on. Difficulty: **easy**, hard |
| Space Invaders | Not available | **3**, 4, 5, 6 | Bonus life: 1000, **1500**. Show coinage: off, **on** |
| Donkey Kong 3 | 3 for 1, 2 for 1, **1 for 1**, 1 for 2, 1 for 3, 1 for 4, 1 for 5, 1 for 6 | **3**, 4, 5, 6 | Bonus life: **30000**, 40000, 50000, none. Next bonus life: **30000**, 40000, 50000, none. Difficulty: four steps, **easiest** by default |
| 1942 | 4 for 1, 3 for 1, 2 for 1, **1 for 1**, 2 for 3, 1 for 2, 1 for 4, free play | 1, **2**, 3, 5 | Bonus life: **20000, 80000 and every 80000**, 20000, 100000 and every 100000, 30000, 80000 and every 80000, 30000, 100000 and every 100000. Difficulty: easy, **normal**, difficult, very difficult |
| Mappy | 3 for 1, 2 for 1, 3 for 2, **1 for 1**, 2 for 3, 1 for 2, 1 for 3, 1 for 6 | 1, 2, **3**, 5 | Difficulty: eight ranks from **A** to H. Demo sounds: off, **on** |
| The Tower of Druaga | 3 for 1, 2 for 1, **1 for 1**, 1 for 2 | 1, 2, 3, **5** | None |
| Gaplus | 3 for 1, 2 for 1, **1 for 1**, 1 for 2 | 2, **3**, 4, 5 | Bonus life: eight choices, **50000, 150000 and every 150000** among them. Difficulty: **standard**, or seven steps from easiest to hardest. Demo sounds: off, **on** |
| Xevious | 2 for 1, **1 for 1**, 2 for 3, 1 for 2 | 1, 2, **3**, 5 | Difficulty: easy, **normal**, hard, hardest. Flag bonus: no, **yes** |

The Konami games by SolverTwins:

| Game | Coinage (coins for credits) | Lives | Other settings |
| --- | --- | --- | --- |
| Green Beret | Sixteen choices from 4 for 1 to 1 for 7, **1 for 1** and free play among them | 2, **3**, 5, 7 | Bonus life: 30000, 70000 and every 70000, 40000, 80000 and every 80000, **50000, 100000 and every 100000**, 50000, 200000 and every 200000. Difficulty: easy, **normal**, hard, hardest. Demo sounds: off, **on** |
| Hyper Sports | The same sixteen choices | Not available | After the last event: **game over**, game continues. Difficulty: easy, **normal**, hard, hardest. Demo sounds: off, **on** |
| Jail Break | The same sixteen choices | 1, 2, **3**, 5 | Bonus life: **30000 and every 70000**, 40000 and every 80000. Difficulty: easy, normal, **hard**, hardest. Demo sounds: off, **on** |
| Konami's Ping-Pong | Not available | Not available | Difficulty: easy, **normal**, hard, hardest. Demo sounds: off, **on** |
| Mikie | The same sixteen choices | **3**, 4, 5, 7 | Bonus life: **20000, 70000 and every 50000**, 30000, 90000 and every 60000, 30000 only, 40000 only. Difficulty: **easy**, normal, hard, hardest. Demo sounds: off, **on** |
| Mr. Goemon | The same sixteen choices | 2, **3**, 5, 7 | Bonus life: **20000 and every 60000**, 30000 and every 70000, 40000 and every 80000, 50000 and every 90000. Difficulty: easy, **normal**, hard, hardest. Demo sounds: off, **on** |
| Road Fighter | The same sixteen choices | Not available | Continue: **off**, on. Opponents: few, **normal**, many, great many. Fuel use: slow, **normal**, fast, very fast. Demo sounds: off, **on** |
| Shao-lin's Road | The same sixteen choices | 2, **3**, 5, 7 | Bonus life: **30000 and every 70000**, 40000 and every 80000, 40000 only, 50000 only. Difficulty: easy, **normal**, hard, hardest. Demo sounds: off, **on** |
| Super Basketball | The same sixteen choices | Not available | Game time: 30, 40, 50, **60** seconds. Starting score: **70-78**, 100-115. Difficulty: **easy**, normal, hard, hardest. Demo sounds: off, **on** |
| Time Pilot '84 | The same sixteen choices | 2, **3**, 5, 7 | Bonus life: 10000 and every 50000, **20000 and every 60000**, 30000 and every 70000, 40000 and every 80000. Difficulty: easy, normal, **hard**, hardest. Demo sounds: off, **on** |
| Track & Field | The same sixteen choices | **1**, 2 | After the last event: game over, **game continues**. Difficulty: easy, **normal**, hard, hardest. Demo sounds: off, **on** |
| Yie Ar Kung-Fu | The same sixteen choices | 1, 2, **3**, 5 | Bonus life: **30000 and 80000**, 40000 and 90000. Difficulty: easy, **normal**, hard, hardest. Demo sounds: off, **on** |

On the boards of Scramble, Super Cobra, Turtles, Anteater and Frogger, one switch sets the coinage of all coin slots together. The coin button is the first slot, so the table lists what each setting does there; settings that differ only for another slot are offered once. The version of Bagman that is emulated gives 1 credit per coin whatever its coinage switch is set to, so that switch is not offered. Space Invaders has no coinage switch.

The coinage of Vanguard and Fantasy is set by two switches, which together give the nine choices of the menu row. Some of them give more credits for two coins than for one: with "1 coin 2 credits, 2 for 5", one coin gives 2 credits and two coins give 5. With "2 coins, 2 credits", a single coin gives no credit. The default, as before, is 1 coin for 2 credits; with MAME's default setting, one coin gives 1 credit and two coins give 3.

The bonus life is not available in Galaga, Dig Dug, Mappy and Xevious because its switches have another meaning with 5 lives, while the choices of a menu row are fixed. It stays at its default setting: in Galaga 20000, 70000 and every 70000, or with 5 lives 30000, 120000 and every 120000; in Dig Dug 20000 and 60000, or with 5 lives only 20000; in Mappy 30000 and 100000; in Xevious 20000, 60000 and every 60000, or with 5 lives 20000, 70000 and every 70000. Bomb Jack has bonus life switches, but the game does not use them.

The following switches are not offered: flip screen and cabinet, because the flipped picture of a cocktail cabinet is not emulated; service mode; freeze, rack test, 1942's screen stop and Gaplus's round advance, which are meant for testing the machine; the invulnerability of Van-Van Car and the 255 or more lives of Scramble, Turtles, Amidar, Frogger, Time Pilot, Pooyan, Roc'n Rope, Tutankham and Gyruss, which are cheats; Nibbler's debug inputs; switches whose purpose is not known, and settings that repeat another; and the second coin slot of the games that have one, because there is one coin button. Moon Cresta's free play, a setting of that slot, is offered on a row of its own.

The choices are kept per game on the SD card, in `/SAVES/GALAGINO/<folder>.DIP` (for example `/SAVES/GALAGINO/GALAGA.DIP`), a short text file with a line per bank of switches, such as `dsw0=c9`. Without the file, or when it cannot be read, the game uses its defaults, so deleting the file restores them. Anything in the file that is not a choice of a menu row is ignored.

***

## High scores

As in GalaginoPlus, the high score table of each game is kept on the SD card, in `/SAVES/GALAGINO/<folder>.HI` (for example `/SAVES/GALAGINO/GALAGA.HI`), and put back into the game the next time it is played. The tables are those of MAME's `hiscore.dat`. The board checks the table every five seconds and writes the file when it has changed, and again before the game is reset, left or the settings menu is opened. Deleting a file resets that game's table. A game has one table whatever its [DIP switches](#dip-switches) are set to, so scores made at different settings are kept together. Track & Field and Hyper Sports are the exception: their arcade boards kept the records in battery-backed memory, and these are not saved.

***

## Building from source

Requirements: the Raspberry Pi Pico SDK (`PICO_SDK_PATH`), Pico-PIO-USB (`PICO_PIO_USB_PATH`) for the configurations that use it, the `arm-none-eabi` toolchain and `picotool`.

```sh
git clone --recursive https://github.com/PicoPlus-devel/pico-galagino.git
cd pico-galagino
./bld.sh -c 8 -2        # one configuration: HW_CONFIG 8 (Fruit Jam)
./bld.sh -b -c 8 -2     # the same, built for pico-bootLoader (releases_bl/)
./buildAll.sh           # every supported configuration (releases/)
./bld.sh -h             # all options
```

Every configuration must be built with `-2` (RP2350).

`EXTRA_CMAKE_ARGS=-DGALAGINO_ATTRACT_SECONDS=N` sets how long a game started by attract mode runs before the next one is chosen (default 180; 0 lets it run until a button is pressed, as in Galagino).

Two build options help to measure the speed of a game on the board:

- `EXTRA_CMAKE_ARGS=-DGALAGINO_FRAME_STATS=1 ./bld.sh -c 8 -2` prints over the serial console, every five seconds, the time spent emulating and drawing a frame, the time left before the display needs the next frame, the number of frames that came too late, and the time of each CPU of the games that count it. The frame rate display on the screen shows the length of a single frame, so it varies by a few frames per second even when no frame is late.
- `-DGALAGINO_AUTOSTART=GAL_GAME_<NAME>` (with the option above, for example `EXTRA_CMAKE_ARGS="-DGALAGINO_FRAME_STATS=1 -DGALAGINO_AUTOSTART=GAL_GAME_GYRUSS"`) starts that game instead of the menu, inserts a coin, starts it and plays it with fixed inputs, so that it can be measured without anyone at the board. The names are in `galagino/galagino.h`.

The instruction loop of the Z80 core, `galagino/z80_ops.h`, is generated from MAME's opcode list `galagino/z80.lst` and is checked in, so the build does not need Python. After a change to the list, regenerate it with `tools/z80gen.py galagino/z80.lst galagino/z80_ops.h`. The built-in screensaver image (`DefaultSS444.c`, `DefaultSS555.c`) is a picture of the game menu, made by `tools/mkdefaultss.py` from a frame of the host harness.

The logos in the game menu of eleven of the twelve games by SolverTwins (all but Super Basketball, which shows no title) are cut from their title screens by `tools/mklogos.py`, which takes them from your own ROM sets with the host harness.

The pico-bootLoader menu tiles are built from the same pictures: `tools/capture_footage.sh` takes the game menu and a frame of Pac-Man, Galaga and Donkey Kong from your own ROM sets with the host harness, and `tools/mkartwork.py` lays them out in the bootloader's two themes. Afterwards, run the bootloader's `tools/png2raw.py` on the two tiles to rebuild their `.444`/`.555` caches.

```sh
hosttest/build.sh
tools/capture_footage.sh ~/roms/arcade /tmp/gal_footage
tools/mkartwork.py --footage /tmp/gal_footage --bootloader ../pico-bootLoader/emu/assets
```

The picture of the splash screen (`splash_picture.h`) is made from `assets/SplashPicture.png` with pico_shared's `tools/mkpicture8.py`. The moving picture on the cabinet's monitor is made by the same tool from frames of Pac-Man, captured with the host harness.

### Host test harness

The emulator in `galagino/` is plain C without Pico dependencies, and also builds for Linux. The host test harness in `hosttest/` runs the games and the game menu on a PC, writes frames and sound to files or shows them live in a window, and checks the Z80 core, the flash cache and the ROM conversion. See [hosttest/README.md](hosttest/README.md).

***

## Credits and licence

- [GalaginoPlus](https://github.com/VirtualClaudioBoy/GalaginoPlus): VirtualClaudioBoy, under the GNU General Public License v3.0. The high score support and its tables, the ROM sets and logos of its games, the recorded Space Invaders shot and hit sounds and Donkey Kong fall sound, and their emulation, with MAME's drivers as the reference for the hardware (memory maps, decryption, colours), are taken or ported from it.
- [Galagino](https://github.com/harbaum/galagino): Till Harbaum. The emulation of the six games, their ROM converters, the menu and its logos, the Galaga star sets and the recorded explosion, walk, jump and stomp sounds are taken or ported from it. The Intel 8048 core of the Donkey Kong sound CPU is derived by Galagino from [asig/kosmos-cp1](https://github.com/asig/kosmos-cp1). These parts are under the GNU General Public License v3.0.
- [pico-phoenix](https://github.com/PicoPlus-devel/pico-phoenix) and the MAME project (i8085.cpp, tms36xx.cpp, phoenix.cpp, phoenix_v.cpp, phoenix_a.cpp: Juergen Buchmueller, Roberto Fresca, Grull Osgo, Richard Davies, Derrick Renaud, K. Wilkins), under the BSD-3-Clause licence: the 8085 CPU core, which also runs Space Invaders, and the Phoenix machine, sound and melody chip.
- The 6502 CPU core of BurgerTime, Bump 'n' Jump, Vanguard, Fantasy, Nibbler and the Donkey Kong 3 sound CPUs, the 6809 CPU core of Tutankham, Roc'n Rope, Circus Charlie, Mappy, The Tower of Druaga, Gaplus and Gyruss, and the NES APU of Donkey Kong 3, are GalaginoPlus's.
- The MAME project, under the BSD-3-Clause licence, as the reference for the other boards: Data East's BurgerTime and Bump 'n' Jump with their DECO CPU-7 and C10707 decryption (David Haywood), SNK's Vanguard, Fantasy and Nibbler with their tone generator, Nintendo's Donkey Kong 3, Universal's Lady Bug and Mr. Do! (Nicola Salmoria), Nintendo's Donkey Kong Jr. (its sound CPU's connections), Midway's Space Invaders, Tehkan's Bomb Jack (Mirko Buffoni), Pinball Action and Star Force (Nicola Salmoria), Konami's Time Pilot, Pooyan, Tutankham, Roc'n Rope, Circus Charlie and Gyruss with their KONAMI-1 decryption and sound board, Namco's Mappy, The Tower of Druaga and Gaplus with their custom I/O chips and 15XX sound chip, Namco's Xevious with its background map ROMs and 06XX interface, and the SN76496 sound chip.
- Jose ([SolverTwins](https://github.com/SolverTwins)): the twelve Konami games Green Beret, Hyper Sports, Jail Break, Konami's Ping-Pong, Mikie, Mr. Goemon, Road Fighter, Shao-lin's Road, Super Basketball, Time Pilot '84, Track & Field and Yie Ar Kung-Fu, with the VLM5030 speech chip, from [pico-bootLoader-extra](https://github.com/SolverTwins/pico-bootLoader-extra), under the GNU General Public License v3.0. They follow the MAME project's drivers (gberet.cpp, yiear.cpp, trackfld.cpp, hyperspt.cpp, mikie.cpp, tp84.cpp, shaolins.cpp, pingpong.cpp, sbasketb.cpp, jailbrek.cpp) and its vlm5030.cpp (Tatsuyuki Satoh), under the BSD-3-Clause licence.
- [pico-mooncresta](https://github.com/PicoPlus-devel/pico-mooncresta) and the MAME project (galaxian.cpp, galaxian_v.cpp, galaxian_a.cpp: Aaron Giles, Couriersud, Stephane Humbert, Robbbert, K. Wilkins, Derrick Renaud), under the BSD-3-Clause licence: the Galaxian hardware and the discrete sound of Galaxian and Moon Cresta.
- Z80 CPU core: the MAME project, Juergen Buchmueller and Andrei I. Holub, under the BSD-3-Clause licence. See [galagino/LICENSE](galagino/LICENSE) for the origin of every file.
- miniz (inflate and CRC32): Rich Geldreich and others; see the licence text in [third_party/miniz/miniz.c](third_party/miniz/miniz.c).
- updateAll, the ROM set installer included in the releases as `updateAll.exe`: [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader/tree/main/updateAll), under the GNU General Public License v3.0, built with miniz and cJSON (MIT licence). Its source is in that repository.
- Framework, menu, display, audio and controller support: [pico_shared](https://github.com/PicoPlus-devel/pico_shared) and the sister projects listed above.

### Use of AI

The adaptation of the emulation to the RP2350, the board glue, the host harness and the performance and memory work were developed by Frank Hoedemakers with the help of [Anthropic Claude](https://www.anthropic.com/claude) (Opus 5.5, Opus 5.6 and Fable 5.2). The twelve Konami games by Jose were written with Anthropic Claude as well.

### Licence

pico-galagino is distributed under the GNU General Public License v3.0; see [LICENSE](LICENSE).

Pac-Man is copyright 1980 Namco (Midway in North America), Galaga 1981 and Dig Dug 1982 Namco, Donkey Kong 1981 Nintendo, Frogger 1981 Konami (Sega/Gremlin), and 1942 1984 Capcom. The other games are copyright their respective owners. This project is not affiliated with these companies, with Galagino, GalaginoPlus or the MAME project.
