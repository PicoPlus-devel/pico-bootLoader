# CHANGELOG

**v0.14.1** adds **NESmite**, a second emulator for the Nintendo Entertainment System.

A resident .uf2 bootloader / front-end for the RP2350 retro-emulator family (pico-infonesPlus, pico-pcePlus, pico-genesisPlus, pico-smsplus, pico-peanutGB, …). Besides HDMI, LCD screens are supported, starting with the Fruit Jam Touch Deck and the PicoPocket handhelds.

## General Info

[Binaries for each configuration and PCB design are at the end of this page](#downloads___).

**Copyright.** The ROM sets and BIOS files that **updateAll** can install are
copyright of their manufacturers and are not part of this project. Holding the
rights to them is your responsibility.

## v0.14.1

An SD-card update that adds a second NES emulator. The loader itself is unchanged
since v0.14.

> **Do you need to update?** Only the card. Replace the `/emu` folder on it with
> the one in the new `pico-bootLoader_sdcard.zip`, or let **updateAll** install
> it. The board does not have to be re-flashed, and your ROMs, save states and
> everything else outside `/emu` are untouched.

### New application

**NESmite**, an emulator for the Nintendo Entertainment System, Famicom and Famicom
Disk System by Valentin Milea, from [nesmite](https://github.com/vmilea/nesmite). It
is in the Console category, next to the NES emulator that was already there.

- It finds your games in `/roms/NES` or any other folder, and keeps its settings and
  saves in `/mite`.
- **START + SELECT** opens its menu. Press **B** at the top of its file list to return
  to the loader.
- It runs on all boards except the Pimoroni Pico DV Demo Base, the Fruit Jam Touch Deck
  and the PicoPocket handhelds. Only the Adafruit Fruit Jam has been tested.

See [NESmite](https://github.com/PicoPlus-devel/pico-bootLoader#bootable-applications)
in the README.

## v0.14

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

### Changes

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
