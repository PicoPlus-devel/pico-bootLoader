# CHANGELOG

**v0.15** adds **Neo Geo Pocket** and the ten arcade games of Sega's **System 18**, brings the new graphical menu to the emulators and arcade games, and adds 17 arcade games to *Galagino* and *Salamander*.

A resident .uf2 bootloader / front-end for the RP2350 retro-emulator family (pico-infonesPlus, pico-pcePlus, pico-genesisPlus, pico-smsplus, pico-peanutGB, …). Besides HDMI, LCD screens are supported, starting with the Fruit Jam Touch Deck and the PicoPocket handhelds.

## General Info

[Binaries for each configuration and PCB design are at the end of this page](#downloads___).

**Copyright.** The ROM sets and BIOS files that **updateAll** can install are
copyright of their manufacturers and are not part of this project. Holding the
rights to them is your responsibility.

## v0.15

> **Do you need to update?** Yes. Re-flash the board, and replace the `/emu` and
> `/updateAll` folders on the card with the ones in the new
> `pico-bootLoader_sdcard.zip`, or let **updateAll** install it. Your ROMs, save
> states and everything else outside these folders are untouched.

> **Updated SD-card zip, 1 January 2027.** `pico-bootLoader_sdcard.zip` now
> holds **pico-infonesPlus**
> [v1.0.1](https://github.com/PicoPlus-devel/pico-infonesPlus/releases/tag/v1.0.1),
> which fixes the sound: *Gimmick!* plays its extra sound channels at the right
> pitch, and one of the sound channels of the NES is no longer too quiet. If you
> installed v0.15 before that, copy `piconesPlus.uf2` for your board from the
> `/emu` folder in the new zip to the same folder on the card. **updateAll**
> does not report the new zip, because the release version is the same. The
> bootloader itself has not changed.

### New: Neo Geo Pocket

**Neo Geo Pocket** joins the Handheld category: an emulator of the Neo Geo Pocket and
the Neo Geo Pocket Color, from
[pico-ngpPlus](https://github.com/PicoPlus-devel/pico-ngpPlus). It runs on every board.
Copy the games (`.ngp`, `.ngc`) to `/roms/NGP`; a BIOS file is not needed. On a board
without PSRAM and with 4 MB of flash, games of up to 2 MB can be played.

### New: System 18

**System 18** joins the Arcade category, with ten games of Sega's arcade board: *Michael
Jackson's Moonwalker*, *Shadow Dancer*, *Alien Storm*, *Bloxeed*, *Clutch Hitter*, *D. D.
Crew*, *Desert Breaker*, *Hammer Away*, *Laser Ghost* and *Wally wo Sagase!*. It needs a
board with PSRAM; on a board without it, the menu does not show it. Strongly flashing
effects are softened, unless you turn them on in the settings. It runs on the same boards
as *OutRun*, and on the Adafruit Metro RP2350 with PSRAM, which has not been tested.

The games are not included: **updateAll** installs them. See
[pico-system18](https://github.com/PicoPlus-devel/pico-system18#game-data).

### A new menu in the emulators and arcade games

- **Emulators.** The emulators of this project, except the Commodore 64, have a graphical
  menu: the box art and details of the selected game are shown beside the list, and the
  settings open over the running game.
- **Arcade games.** The game lists and settings have the same new look. Select opens the
  settings in the list; during a game it is still Select+Start.
- **Themes.** Choose Dark, Light or NES grey in the settings of each application. The
  tune at the start can be turned off there.
- **Metadata.** The pictures and descriptions come from the metadata packs. They are new
  versions, with more games and new bezels: tick them in **updateAll**. The Neo Geo Pocket
  has a pack too.

### More arcade games

Made by Jose ([SolverTwins](https://github.com/SolverTwins)):

- **Galagino** has twelve more games, 59 in total: *Green Beret*, *Hyper Sports*, *Jail
  Break*, *Konami's Ping-Pong*, *Mikie*, *Mr. Goemon*, *Road Fighter*, *Shao-lin's Road*,
  *Super Basketball*, *Time Pilot '84*, *Track & Field* and *Yie Ar Kung-Fu*.
- **Salamander** also plays *Nemesis*, *Gradius*, *TwinBee*, *Galactic Warriors* and *Black
  Panther*. *Black Panther* has not been tested, and updateAll does not install it. The
  menu now lists the application as *Salamander/Gradius/TwinBee*.

### Other changes

- **PC Engine.** CD-ROM² games no longer have pops and crackles in the music, and a
  crash in games with large sprites is fixed.
- **Game Gear.** Pressing Select no longer crashes some games, such as *Gunstar Heroes*.
- **PicoPocket.** The speaker no longer pops when sound starts and stops, and the
  controller test can be left with SELECT + UP.
- **Sound.** Very short gaps in the sound, every few seconds, are gone.
- **SD card.** When the board was reset while it read the SD card, the card was sometimes
  not found until the next reset. This is fixed in the loader and in the new versions of
  the applications.
- **ColecoVision**, by Dan Cogliano, is a newer version (2.1, Build 152).
- **HDMI or DVI.** The choice made in the loader also applies to the two new applications.
- **updateAll** on the card offers the games of System 18, the new games of *Galagino* and
  *Salamander*, and the new metadata packs.

*Doom*, *Duke Nukem 3D*, *Quake II*, *Diablo*, *NESmite* and the Commodore 64 are the same
versions as in v0.14.1. The exact version of every application is in the table at the end
of this page and in `/emu/versions.txt`.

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
   (Genesis), `/roms/PCE`, `/roms/GB`, `/roms/NGP` (Neo Geo Pocket),
   `/roms/SMS` (Master System and Game Gear), `/roms/O2E` (Videopac), `/roms/TI99` or `/roms/C64`, or at the root of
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
