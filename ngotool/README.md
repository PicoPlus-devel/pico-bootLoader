# ngoTool

`ngoTool` prepares the SD card for the *Neo Geo* application (pico-neogeo). It converts Neo Geo games into the form in which the application plays them, copies Neo Geo CD discs to the card, and installs the pictures and game information of the game list. The application can also convert a game itself, when the game is first started, but this takes up to a few minutes for a large game.

The games and the BIOS files are copyright of SNK and others, and no games are included. The user is responsible for holding the rights to them.

`ngoTool.exe` in this folder is the Windows program from the [pico-neogeo](https://github.com/PicoPlus-devel/pico-neogeo) release listed in `/emu/versions.txt`. It is a single file for 64-bit Windows that needs no installation. When it starts, it looks for a newer version of itself and asks whether to update.

## Preparing the card on Windows

1. Start `ngoTool.exe` and select the SD card.
2. For cartridge games, choose the folder with your games in the **Cartridges** tab, and select **Convert**. Darksoft and MiSTer folders, `.neo` files and MAME zips are accepted.
3. For Neo Geo CD discs, choose the folder with your discs in the **Neo Geo CD discs** tab, and select **Copy**. Redump's zips and `.cue` sheets with their tracks are accepted.
4. Select **Install carousel pictures...** for the pictures and game information of the game list. [updateAll](../updateAll/README.md) can install these as well.

When the card lacks a BIOS file, the program offers to download it. **Help**, or F1, explains the other functions.

The program is not signed, so Windows may show "Windows protected your PC" the first time it is started. Select **More info**, then **Run anyway**.

## On the SD card

- `/roms/neogeo`: the converted cartridge games, each in a folder of its own.
- `/roms/neogeocd`: the Neo Geo CD discs, each in a folder of its own.
- `/bios`: the BIOS files.

## Other systems

On Linux and macOS, use the command-line version `ngotool.pyz`, which needs Python 3.8 or later. See [PC converter (ngoTool)](https://github.com/PicoPlus-devel/pico-neogeo#pc-converter-ngotool) in the pico-neogeo README, which also describes all options.
