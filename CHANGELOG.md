# CHANGELOG

**v0.14.1** brings 14 arcade applications and the shareware *Doom* to the PicoPocket handhelds, plays **Neo Geo CD** discs in the *Neo Geo* emulator, adds **NESmite** as a second emulator for the Nintendo Entertainment System, and puts the PC program **ngoTool** on the SD card.

A resident .uf2 bootloader / front-end for the RP2350 retro-emulator family (pico-infonesPlus, pico-pcePlus, pico-genesisPlus, pico-smsplus, pico-peanutGB, …). Besides HDMI, LCD screens are supported, starting with the Fruit Jam Touch Deck and the PicoPocket handhelds.

## General Info

[Binaries for each configuration and PCB design are at the end of this page](#downloads___).

**Copyright.** The ROM sets and BIOS files that **updateAll** can install are
copyright of their manufacturers and are not part of this project. Holding the
rights to them is your responsibility.

## v0.14.1

An SD-card update: new and updated applications. The loader itself works as in
v0.14.

> **Do you need to update?** Only the card. Replace the `/emu` and `/updateAll`
> folders on it with the ones in the new `pico-bootLoader_sdcard.zip` and add the
> new `/ngotool` folder, or let **updateAll** install it. The board does not have to
> be re-flashed, and your ROMs, save states and everything else outside these
> folders are untouched.

### PicoPocket: arcade games and Doom

The **PicoPocket** and **PicoPocket Royale** handhelds now also run *Phoenix*, *Moon
Cresta*, *Galagino*, *Dragon's Lair*, *1943*, *Salamander*, *Double Dragon*,
*Contra*, *Rastan*, *TMNT/M.I.A.*, *System 16*, *RoboCop*, *Bubble Bobble*, the
Toaplan games and the shareware *Doom*, with the buttons of the handheld.

Most arcade games are copied into flash the first time they are started. *Teenage
Mutant Ninja Turtles*, *Golden Axe* and *Aurail* need a handheld with at least 8 MB of
flash; the Raspberry Pi Pico 2 has 4 MB.

The games are not in the archive. For *Doom*, **updateAll** installs the data file it
needs, `/roms/doom/doom1-whx-bootloader.uf2`.

### Neo Geo CD

*Neo Geo*
[v0.2.1](https://github.com/PicoPlus-devel/pico-neogeo/releases/tag/v0.2.1) also
plays the discs of the Neo Geo CD. Copy them to `/roms/neogeocd`, each as a `.cue`
sheet with its tracks. They need a Neo Geo CD BIOS, which **updateAll** installs with
the other BIOS files.

The game list now holds up to 512 games, and shows the year, genres and rating of
each, with a choice of pictures and a description. Tick the new *Neo Geo metadata*
pack in **updateAll** to install them.

### ngoTool

**ngoTool**, the PC program that prepares Neo Geo games for the SD card, is now on
the card itself, in the `/ngotool` folder. It converts games in advance, so that
their first start is quick, copies Neo Geo CD discs and installs the pictures.

### New: NESmite

**NESmite** is a second emulator for the Nintendo Entertainment System, by Valentin
Milea. It is on the card for all boards except the Pimoroni Pico DV Demo Base, the
Fruit Jam Touch Deck and the PicoPocket handhelds; only the Fruit Jam has been
tested. For information, see its
[GitHub repository](https://github.com/vmilea/nesmite). Please ask its author when
you have questions.

### Other updated applications

- **Doom** [v0.9](https://github.com/PicoPlus-devel/pico-doom/releases/tag/v0.9): the
  display of the Fruit Jam Touch Deck could turn white and stay white. It now
  recovers by itself.
- **ColecoVision**
  [2.1](https://github.com/cogliano/Adafruit_ColecoJam/releases/tag/2.1), by Dan
  Cogliano, also accepts the BIOS as `COLECOJAM.BIN`, and shows in its menu which
  BIOS is used.

Every other application is the same version as in v0.14. The exact version of every
application is in the table at the end of this page and in `/emu/versions.txt`.

## v0.14

> **Do you need to update?** Yes. Re-flash the board, and replace the `/emu` and
> `/updateAll` folders on the card with the ones in the new
> `pico-bootLoader_sdcard.zip`, or let **updateAll** install it. Your ROMs, save
> states and everything else outside these folders are untouched.

### New boards

The **Adafruit Fruit Jam** with the **[Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562)**
(HW_CONFIG 19), whose display is used instead of a monitor. It has its own
loader, `pico-bootLoader_AdafruitFruitJamTouchDeck_arm_piousb.uf2`, and its own
folder on the card, `/emu/19/`, with the emulators, the arcade games, *Doom*,
*Duke Nukem 3D*, *Quake II* and *Diablo*. *ColecoVision* does not run on it yet.
Sound comes from the speaker or the headphone jack of the Fruit Jam. See
[Fruit Jam Touch Deck](https://github.com/PicoPlus-devel/pico-bootLoader#fruit-jam-touch-deck-hw_config-19).

The **PicoPocket** and **PicoPocket Royale** handhelds (HW_CONFIG 20), Raspberry
Pi Pico 2 versions. They have their own loader, `pico-bootLoader_PicoPocket_arm.uf2`,
and their own folder on the card, `/emu/20/`, with the emulators for the NES,
Genesis, PC Engine, Game Boy, Master System and Game Gear, Videopac, TI-99/4A and
Commodore 64. If the colors look wrong, switch on *Invert colors* in the options
menu. See
[PicoPocket and PicoPocket Royale](https://github.com/PicoPlus-devel/pico-bootLoader#picopocket-and-picopocket-royale-hw_config-20).

### New: Neo Geo

**Neo Geo** joins the Arcade category: an emulator of the SNK Neo Geo, as the AES
home console or the MVS arcade system, from
[pico-neogeo](https://github.com/PicoPlus-devel/pico-neogeo). The games on the
card are listed in a carousel. Lighter games, such as *Metal Slug*, run at or
near full speed; heavier ones, such as *The King of Fighters '98*, drop frames in
busy scenes. It needs a board with PSRAM, and the larger games also need 16 MB of
flash; on a board without PSRAM the menu does not show it. It runs on the Fruit
Jam, also with the Touch Deck, the Adafruit DVI + MicroSD breakouts and the
Olimex RP2040-PICO-PC with a Pimoroni Pico Plus 2, the Murmulator M2, the Pico
Computer 3 and Liu Szuping's PCB for the RP2350-PiZero.

The games are not included: copy them to `/roms/neogeo`, for example as `.neo`
files or MAME zips. **updateAll** installs the BIOS files and the pictures of the
carousel. See
[Game data](https://github.com/PicoPlus-devel/pico-neogeo#game-data) in the
pico-neogeo README.

### Changes

- **Quake II and Diablo** now also run on the Murmulator M2 and the Olimex
  RP2040-PICO-PC, with a Pimoroni Pico Plus 2 in place of the Pico 2. They have
  not been tested on the Murmulator M2 yet.
- **Menu.** The applications in each category are now listed in alphabetical
  order.
- **USB controllers.** A USB controller that briefly stopped responding stayed
  unresponsive until it was plugged in again. It now recovers by itself, in the
  menu and in the updated applications.
- **Metadata.** **updateAll** v1.1.0 installs the box art and game information
  of the emulators, from the metadata zip on each emulator's release page: tick
  the metadata packs of the systems you want, or answer yes to the question of
  the scripts. A pack that is already on the card is not downloaded again. The
  full metadata pack on OneDrive is no longer needed. The Windows program gets
  tick boxes to select all metadata packs, all arcade games or the BIOS files at
  once, and shows more rows.
- **Volume.** In the updated applications, *Fruit Jam Volume Control* is now
  called *Volume* and also sets the level on the PicoPocket handhelds, the
  Feather RP2350 with the TLV320DAC3100 and the Olimex RP2040-PICO-PC. A short
  tune plays while it is selected, so you can hear the level.

### Updated applications

Every application on the card is a new version. Besides the changes above:

- **Button layout.** In most arcade games and in the Master System/Game Gear
  emulator, the two buttons of a NES controller changed places: B is now the
  first button (fire or attack) and A the second (jump). Controllers with four
  face buttons follow a new *Button Layout* setting, which the PC Engine and Game
  Boy emulators have as well. The release page of each application lists its
  buttons.
- **Faster start.** *CPS1*, *1943*, *Salamander*, *Namco System 1* and *RoboCop 2*
  start much sooner when their ROM files are unzipped, as **updateAll** installs
  them. With many games on the card, *CPS1* could take minutes.
- **Game list.** In the arcade applications with more than one game, the game
  played last no longer starts by itself after ten seconds: the list waits until
  you choose one. In the longer lists, holding a direction scrolls fast.
- **CPS1**
  [v0.2](https://github.com/PicoPlus-devel/pico-cps1/releases/tag/v0.2): on boards
  other than the Fruit Jam, copying a large game into flash could stop the board.
  This is fixed.
- **System 16**
  [v0.2](https://github.com/PicoPlus-devel/pico-system16/releases/tag/v0.2): the
  flickering lines at the end of the first round of *Altered Beast* are gone.
- **Sega Genesis/Mega Drive**
  [v0.22](https://github.com/PicoPlus-devel/pico-genesisPlus/releases/tag/v0.22):
  Sega CD games run somewhat faster. Most are still too slow to be playable.
- **PC Engine**
  [v0.11](https://github.com/PicoPlus-devel/pico-pcePlus/releases/tag/v0.11): games
  with a wide picture are no longer stretched after a menu was opened in an 8:7
  screen mode.
- **Super Nintendo**
  [v0.13](https://github.com/PicoPlus-devel/pico-snesPlus/releases/tag/v0.13): with
  the real-time clock fitted, the game clocks of *Far East of Eden Zero* and *Dai
  Kaijuu Monogatari II* are right after an update from v0.11 or older.
- **Quake II**
  [v0.6-alpha](https://github.com/PicoPlus-devel/pico-quake2/releases/tag/v0.6-alpha)
  supports Wii Classic controllers on the Fruit Jam, the Touch Deck and the Pico
  Computer 3.
- **ColecoVision**
  [2.0](https://github.com/cogliano/Adafruit_ColecoJam/releases/tag/2.0), by Dan
  Cogliano, partly supports games for the Super Game Module and MegaCart games,
  saves the progress of games that have a save memory, and can copy a cartridge
  in the cartridge shield to the SD card.

The exact version of every application is in the table at the end of this page and
in `/emu/versions.txt`.

## previous changes

See [HISTORY.md](https://github.com/PicoPlus-devel/pico-bootLoader/blob/main/HISTORY.md)

## Getting started

For board-by-board wiring, supported display modes and more refer to the [pico-infonesPlus documentation](https://github.com/PicoPlus-devel/pico-infonesPlus#setup). The pinouts are the same in both projects, but the loader runs only on the boards listed under [Supported hardware](https://github.com/PicoPlus-devel/pico-bootLoader#supported-hardware).

1. **Flash the bootloader.** Download the loader `.uf2` for your board. Hold
   BOOTSEL, connect the board over USB, and copy the `.uf2` onto the
   `RP2350` drive. See [Supported hardware](https://github.com/PicoPlus-devel/pico-bootLoader#supported-hardware) in the README.
2. **Prepare the SD card.** Use a FAT32-formatted card (exFAT also works, but is
   not advised).

   **On Windows,** download `updateAll-<version>.exe` from the latest release on
   the [Releases](https://github.com/PicoPlus-devel/pico-bootLoader/releases)
   page, and start it from any folder. If Windows says the program
   is not signed, select **More info**, then **Run anyway**. Check the **SD card**
   field. **SD card files** is already ticked, and installs the emulators, the
   native ports and the menu artwork, and so is the data of the ported games. Tick
   the arcade ROM sets and BIOS files you want, then select **Install**.

   **By hand,** which is the way on Linux or macOS, download
   `pico-bootLoader_sdcard.zip` from the Releases page and unpack it onto the card.
   Then run `updateAll` from the card's `updateAll` folder for the rest:
   `updateAll.exe` on Windows, or `python3 updateAll.py --sd <path of the card>`.
3. **Add your games.** The archive contains no games, ROMs or BIOS files. Each
   emulator opens in its own folder: `/roms/NES`, `/roms/SNES`, `/roms/MD`
   (Genesis), `/roms/PCE`, `/roms/GB`, `/roms/SMS` (Master System and Game
   Gear), `/roms/O2E` (Videopac), `/roms/TI99` or `/roms/C64`, or at the root of
   the card when that folder does not exist. Attract mode picks games only from
   these folders and the folders below them, not from the root of the card. The BIOS files and the folders of the other
   applications are listed in the README under
   [Bootable applications](https://github.com/PicoPlus-devel/pico-bootLoader#bootable-applications);
   `updateAll` installs the arcade ROM sets, the BIOS files and the game data of
   the ports.
4. **Run it.** Insert the card and power on the board. The menu appears.


<a name="downloads___"></a>

## Metadata
Let **updateAll** install the metadata packs, or download the metadata zip of each emulator, such as `PicoNesMetadata.zip`, from the Releases page of that emulator and extract it to the root of the SD card. This creates a `/metadata` folder on the card.
