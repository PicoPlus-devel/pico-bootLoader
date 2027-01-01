# History of changes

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

## v0.13.1

An SD-card update: the applications on the card support a real-time clock on
the Fruit Jam, which also keeps the game clocks of two Super Nintendo games
running, and *Doom Full* and *Duke Nukem 3D* now also run with a Pimoroni Pico
Plus 2 on the Murmulator M2 and the Olimex RP2040-PICO-PC. The loader itself is
unchanged since v0.13.

> **Do you need to update?** Only the card. Replace the `/emu` folder on it with
> the one in the new `pico-bootLoader_sdcard.zip`, or let **updateAll** install
> it. The board does not have to be re-flashed, and your ROMs, save states and
> everything else outside `/emu` are untouched.

### Updated applications

- **Super Nintendo**
  [v0.12](https://github.com/PicoPlus-devel/pico-snesPlus/releases/tag/v0.12):
  with the real-time clock fitted, the in-game clocks of *Far East of Eden Zero*
  and *Dai Kaijuu Monogatari II* keep running while the board is off, as on the
  original cartridges. *Dai Kaijuu Monogatari II* now keeps its clock in its
  battery save on every board.
- **Doom**
  [v0.7.1](https://github.com/PicoPlus-devel/pico-doom/releases/tag/v0.7.1)
  and **Duke Nukem 3D**
  [v0.7.1](https://github.com/PicoPlus-devel/pico-duke3D/releases/tag/v0.7.1):
  *Doom Full* and *Duke Nukem 3D* now find the PSRAM of a Pimoroni Pico Plus 2
  on boards that expect a PSRAM chip on GPIO 8, the Murmulator M2 and the Olimex
  RP2040-PICO-PC. A Pico Plus 2 can be fitted there in place of a Pico 2 with an
  added PSRAM chip.
- **Sega Master System/Game Gear**
  [v0.35.1](https://github.com/PicoPlus-devel/pico-smsplus/releases/tag/v0.35.1)
  and **Nintendo Game Boy/Game Boy Color**
  [v0.17.1](https://github.com/PicoPlus-devel/pico-peanutGB/releases/tag/v0.17.1)
  fix a picture that could freeze on boards with a Raspberry Pi Pico (RP2040).
  On the boards the loader runs on, they play as before.

### Real-time clock on the Fruit Jam

On a Fruit Jam with an Adafruit DS3231 Precision RTC FeatherWing, the ROM
browser shows the date and time in its bottom left corner, its settings menu
has a **Date & time** entry to set the clock, and files written to the SD card
get the current date and time. Without the FeatherWing, nothing changes.

Every other application is the same version as in v0.13. The exact version of
every application is in the table at the end of this page and in
`/emu/versions.txt`.

## v0.13

Eleven arcade applications join the Arcade category, among them 36 games of
Capcom's CPS1 board. Nine of them also run on boards without PSRAM. The menu
lists may be longer, and the options menu has an *About* window.

> **Do you need to update?** Yes. Re-flash the board, and replace the `/emu` and
> `/updateAll` folders on the card with the ones in the new
> `pico-bootLoader_sdcard.zip`, or let **updateAll** install it.

**Updated SD-card zip, 5 December 2026.** `pico-bootLoader_sdcard.zip` now holds
**RoboCop** [v0.1.1](https://github.com/PicoPlus-devel/pico-robocop/releases/tag/v0.1.1)
and **RoboCop 2** [v0.1.1](https://github.com/PicoPlus-devel/pico-robocop2/releases/tag/v0.1.1):
in v0.1, neither game started. If you installed v0.13 before that date, replace
the `/emu` folder on the card with the one in the new zip. **updateAll** does not
report the new zip, because the release version is the same.

### New arcade games

- **Double Dragon**: Technos's *Double Dragon* and *Double Dragon II: The
  Revenge*, from [pico-ddragon](https://github.com/PicoPlus-devel/pico-ddragon).
  The games are not included: copy MAME's `ddragon.zip` to
  `/roms/arcade/DDRAGON` and `ddragon2.zip` to `/roms/arcade/DDRAGON2`, or let
  **updateAll** install them.
- **Contra**: Konami's *Contra*, known in Europe as *Gryzor*, from
  [pico-contra](https://github.com/PicoPlus-devel/pico-contra). The game is not
  included: copy MAME's `contra.zip` to `/roms/arcade/CONTRA`, or let
  **updateAll** install it.
- **Rastan**: Taito's *Rastan*, known in Japan as *Rastan Saga*, from
  [pico-rastan](https://github.com/PicoPlus-devel/pico-rastan). The game is not
  included: copy MAME's `rastan.zip` to `/roms/arcade/RASTAN`, or let
  **updateAll** install it.
- **TMNT**: Konami's *Teenage Mutant Ninja Turtles* and *M.I.A. - Missing in
  Action*, from [pico-tmnt](https://github.com/PicoPlus-devel/pico-tmnt). The
  games are not included: copy MAME's `tmnt.zip` to `/roms/arcade/TMNT` and
  `mia.zip` to `/roms/arcade/MIA`, or let **updateAll** install them.
- **System 16**: six games of Sega's System 16 board, *Golden Axe*, *Aurail*,
  *Altered Beast*, *Wonder Boy III: Monster Lair*, *Dynamite Dux* and *SDI*,
  from [pico-system16](https://github.com/PicoPlus-devel/pico-system16). The
  games are not included: copy MAME's `goldnaxe.zip`, `aurail.zip`,
  `altbeast.zip`, `wb3.zip`, `ddux.zip` and `sdi.zip` to `/roms/arcade/GOLDNAXE`,
  `AURAIL`, `ALTBEAST`, `WB3`, `DDUX` and `SDI`, or let **updateAll** install
  them.
- **RoboCop**: Data East's *RoboCop*, from
  [pico-robocop](https://github.com/PicoPlus-devel/pico-robocop). The game is
  not included: copy MAME's `robocop.zip` to `/roms/arcade/ROBOCOP`, or let
  **updateAll** install it.
- **RoboCop 2**: Data East's *RoboCop 2*, from
  [pico-robocop2](https://github.com/PicoPlus-devel/pico-robocop2). It needs
  8 MB of PSRAM, or 16 MB of flash on a board without PSRAM. The game is not
  included: copy MAME's `robocop2.zip` to `/roms/arcade/ROBOCOP2`, or let
  **updateAll** install it.
- **Bubble Bobble**: Taito's *Bubble Bobble* and *Tokio*, from
  [pico-bublbobl](https://github.com/PicoPlus-devel/pico-bublbobl). The games
  are not included: copy MAME's `bublbobl.zip` to `/roms/arcade/BUBLBOBL` and
  `tokio.zip` to `/roms/arcade/TOKIO`, or let **updateAll** install them.
- **Zero Wing, Hellfire, Out Zone and Truxton**: four games by Toaplan, from
  [pico-toaplan](https://github.com/PicoPlus-devel/pico-toaplan). *Zero Wing*'s
  red screen flash, which can harm people with photosensitive epilepsy, is off
  unless turned on in its settings. The games are not included: copy MAME's
  `zerowing.zip`, `hellfire.zip`, `outzone.zip` and `truxton.zip` to
  `/roms/arcade/ZEROWING`, `HELLFIRE`, `OUTZONE` and `TRUXTON`, or let
  **updateAll** install them.
- **CPS1**: 36 games of Capcom's CPS1 board, from *Ghouls'n Ghosts* to
  *Ganbare! Marine Kun*, among them *Strider*, *Final Fight*, *Captain
  Commando*, *1941*, the three *Street Fighter II* games, the QSound games
  (*Warriors of Fate*, *Cadillacs and Dinosaurs*, *The Punisher*, *Slam
  Masters*), the quiz games and *Pang! 3*, from
  [pico-cps1](https://github.com/PicoPlus-devel/pico-cps1). It shows the board's
  full 384-pixel-wide picture. It needs a board with PSRAM; on a board without
  PSRAM the menu does not show it. The games are not included: copy each game's
  MAME zip to its folder, such as `ffight.zip` to `/roms/arcade/FFIGHT`, with
  `qsound.zip` next to each QSound game's zip, or let **updateAll** install
  them.
- **Namco System 1**: six games of Namco's System 1 board, *Galaga '88*,
  *Pac-Mania*, *Splatterhouse*, *Dragon Spirit*, *Shadowland* and *Dangerous
  Seed*, from [pico-namcos1](https://github.com/PicoPlus-devel/pico-namcos1). It
  needs a board with PSRAM; on a board without PSRAM the menu does not show it.
  *Dragon Spirit*'s lightning, which flashes the whole screen and can harm
  people with photosensitive epilepsy, is off unless turned on in its
  settings. The games are not included: copy each game's MAME zip to its
  folder, such as `galaga88.zip` to `/roms/arcade/GALAGA88`, or let
  **updateAll** install them.

**Boards without PSRAM.** *Double Dragon*, *Contra*, *Rastan*, *TMNT*, *System
16*, *RoboCop*, *RoboCop 2*, *Bubble Bobble* and the Toaplan games also run on a
board without PSRAM, such as a Raspberry Pi Pico 2. The first time a game is
started, its data is copied into the board's flash memory, with a progress
screen, and the board restarts into the game; the copy takes from a few seconds
to about 45 seconds. The flash holds one game at a time, and an application the
loader writes into flash can overwrite it, so the copy is made again when the
game next starts. A game that needs more flash than the board has is not
offered: *Teenage Mutant Ninja Turtles*, *Golden Axe* and *Aurail* need a board
with 8 MB of flash, and *RoboCop 2* one with 16 MB. Attract mode picks these
applications on boards without PSRAM as well, and only games that fit.

### Changes

- **Longer lists.** `emulators.txt` and the category files may have any number
  of rows (it was 32), and a category shows up to 128 applications. The rows
  are read from the SD card when needed, so the menu uses less memory than
  before.
- **Attract mode and games on the card.** For an application with many games,
  such as *System 16* or *CPS1*, attract mode now checks every game folder
  before it picks the application, so it is also picked when only some of its
  games are on the card. Before, it looked only at the first few folders.
- **About window.** The options menu has a new *About* entry that shows the
  version, how the bootloader was built, and the board and memory information
  that used to appear below the options.

### Updated applications

- **1943** [v0.4](https://github.com/PicoPlus-devel/pico-1943/releases/tag/v0.4)
  and **Salamander**
  [v0.4.1](https://github.com/PicoPlus-devel/pico-salamander/releases/tag/v0.4.1):
  with both games on the card, a carousel at start-up shows the title screen of
  each game.
- **Galagino**
  [v0.3.1](https://github.com/PicoPlus-devel/pico-galagino/releases/tag/v0.3.1),
  **Moon Cresta**
  [v0.3.1](https://github.com/PicoPlus-devel/pico-mooncresta/releases/tag/v0.3.1),
  **Phoenix**
  [v0.3.1](https://github.com/PicoPlus-devel/pico-phoenix/releases/tag/v0.3.1),
  **Salamander** v0.4.1 and **Commodore 64/128**
  [v0.3.1](https://github.com/PicoPlus-devel/pico-c64/releases/tag/v0.3.1): the
  settings menu marks SAVE with an asterisk when one of the application's own
  settings, such as a DIP switch, is changed.
- **Sega Master System/Game Gear**
  [v0.35](https://github.com/PicoPlus-devel/pico-smsplus/releases/tag/v0.35) and
  **Game Boy**
  [v0.17](https://github.com/PicoPlus-devel/pico-peanutGB/releases/tag/v0.17): on
  boards with HSTX video, the picture can be shown larger with the new *Picture
  size* setting. Master System games in the 224-line mode, such as *Micro
  Machines*, now show the whole picture.

The other applications keep the versions of v0.12.

## v0.12

When the menu is left alone, attract mode now starts the applications and their
games by itself.

> **Do you need to update?** Yes. Re-flash the board, and replace the `/emu` and
> `/updateAll` folders on the card with the ones in the new
> `pico-bootLoader_sdcard.zip`, or let **updateAll** install it.

### New: attract mode

When nobody touches the menu for about 30 seconds, the menu now spins to a
random application and starts it, and an emulator starts a random game from
its folder under `/roms`, listed below. Press any button to play that game yourself. When
nobody does for three minutes, the menu comes back and starts the next one.
Attract mode replaces the screensaver and can be switched off in the options
menu (SELECT). *Quake II*, *Diablo* and *ColecoVision* do not take part, and
on a board without PSRAM neither do *Super Nintendo*, *OutRun*, *Doom Full* and
*Duke Nukem 3D*.

Every application gets its turn before any comes back, whichever category it
is in, and within an emulator every game does too. *Doom* steps aside where
*Doom Full* can run, as both show the same demo. Well-known games come up more often than the rest: the
SD-card archive lists the most popular games of each system, taken from the
community ratings in the LaunchBox Games Database. *Attract history* in the
options menu makes attract mode forget which games it has shown.

PC Engine CD games take part when a System Card BIOS is on the card: attract
mode presses RUN on the BIOS screen. TI-99/4A cartridges start by themselves,
past the console's title screen and menu, and Videopac cartridges past their
*SELECT GAME* prompt.

Attract mode needs the new versions of the emulators, the arcade games, *Doom*
and *Duke Nukem 3D* in the SD-card archive. Older versions are never picked.

An application takes part only when its games or data are in the place listed
below. An emulator also searches the folders inside its folder, but games at the
root of the card or in other folders are not used. **updateAll** installs the
arcade sets and the shareware versions of *Doom* and *Duke Nukem 3D* in the
right place.

| Application | Folder or file |
|---|---|
| Nintendo Entertainment System | `/roms/NES` |
| Super Nintendo | `/roms/SNES` |
| Sega Genesis/Mega Drive | `/roms/MD` |
| Sega Master System/Game Gear | `/roms/SMS` |
| PC Engine | `/roms/PCE` |
| Game Boy | `/roms/GB` |
| Videopac | `/roms/O2E` |
| TI-99/4A | `/roms/TI99` |
| Commodore 64/128 | `/roms/C64` |
| OutRun | `/roms/ORUN` |
| Phoenix | `/roms/arcade/PHOENIX` |
| Moon Cresta | `/roms/arcade/MOONCRESTA` |
| Galagino | the folders of its games under `/roms/arcade`, listed in the [pico-galagino README](https://github.com/PicoPlus-devel/pico-galagino#game-data) |
| Dragon's Lair | `/roms/arcade/DLAIR` |
| 1943 | `/roms/arcade/1943` or `/roms/arcade/1943KAI` |
| Salamander | `/roms/arcade/SALAMAND` or `/roms/arcade/LIFEFRCE` |
| Doom | `/roms/doom/doom1-whx-bootloader.uf2` |
| Doom Full | `/roms/doom/doom.whd` |
| Duke Nukem 3D | `/roms/duke3d/DUKE3D.GRP` |

### Changes

- Built with Pico SDK 2.3.1.
- An error screen at start-up, for example when there is no SD card, now
  restarts with any button or key, not only with RESET.
- On a board without PSRAM, the menu no longer lists the applications that
  cannot run there: *Super Nintendo*, *OutRun*, *Doom Full*, *Duke Nukem 3D*,
  *Quake II* and *Diablo*.
- Switching attract mode in the options menu adds an `ATTRACT=` line to
  `/boot.txt`. An older loader does not accept that line and reports the file as
  invalid, so remove it before going back to an older version.

### Updated applications

Every application except *ColecoVision* has a new version in the SD-card
archive, made for this loader only. It adds attract mode or, for *Quake II* and
*Diablo*, lets the menu hide the game on a board without PSRAM, and it is built
with Pico SDK 2.3.1. These versions have a tag ending in `_bl` and no release of
their own: to run an application without the loader, keep using its latest
release. Each link below leads to the application's changelog.

- Emulators: **Nintendo Entertainment System**
  [v0.56.1_bl](https://github.com/PicoPlus-devel/pico-infonesPlus/blob/v0.56.1_bl/CHANGELOG.md#v0561_bl),
  **Super Nintendo**
  [v0.11_bl](https://github.com/PicoPlus-devel/pico-snesPlus/blob/v0.11_bl/CHANGELOG.md#v011_bl),
  **Sega Genesis/Mega Drive**
  [v0.21_bl](https://github.com/PicoPlus-devel/pico-genesisPlus/blob/v0.21_bl/CHANGELOG.md#v021_bl),
  **Sega Master System/Game Gear**
  [v0.34_bl](https://github.com/PicoPlus-devel/pico-smsplus/blob/v0.34_bl/CHANGELOG.md#v034_bl),
  **PC Engine**
  [v0.10_bl](https://github.com/PicoPlus-devel/pico-pcePlus/blob/v0.10_bl/CHANGELOG.md#v010_bl),
  **Game Boy**
  [v0.16_bl](https://github.com/PicoPlus-devel/pico-peanutGB/blob/v0.16_bl/CHANGELOG.md#v016_bl),
  **Videopac**
  [v0.7_bl](https://github.com/PicoPlus-devel/pico-pacPlus/blob/v0.7_bl/CHANGELOG.md#v07_bl),
  **TI-99/4A**
  [v0.4_bl](https://github.com/PicoPlus-devel/pico-994A/blob/v0.4_bl/CHANGELOG.md#v04_bl) and
  **Commodore 64/128**
  [v0.3_bl](https://github.com/PicoPlus-devel/pico-c64/blob/v0.3_bl/CHANGELOG.md#v03_bl).
- Arcade games: **OutRun**
  [v0.7_bl](https://github.com/PicoPlus-devel/pico-outrun/blob/v0.7_bl/CHANGELOG.md#v07_bl),
  **Phoenix**
  [v0.3_bl](https://github.com/PicoPlus-devel/pico-phoenix/blob/v0.3_bl/CHANGELOG.md#v03_bl),
  **Moon Cresta**
  [v0.3_bl](https://github.com/PicoPlus-devel/pico-mooncresta/blob/v0.3_bl/CHANGELOG.md#v03_bl),
  **Galagino**
  [v0.3_bl](https://github.com/PicoPlus-devel/pico-galagino/blob/v0.3_bl/CHANGELOG.md#v03_bl),
  **Dragon's Lair**
  [v0.2_bl](https://github.com/PicoPlus-devel/pico-dragonslair/blob/v0.2_bl/CHANGELOG.md#v02_bl),
  **1943**
  [v0.3_bl](https://github.com/PicoPlus-devel/pico-1943/blob/v0.3_bl/CHANGELOG.md#v03_bl) and
  **Salamander**
  [v0.3_bl](https://github.com/PicoPlus-devel/pico-salamander/blob/v0.3_bl/CHANGELOG.md#v03_bl).
- Ports: **Doom**
  [v0.7_bl](https://github.com/PicoPlus-devel/pico-doom/blob/v0.7_bl/CHANGELOG.md#v07_bl),
  **Duke Nukem 3D**
  [v0.7_bl](https://github.com/PicoPlus-devel/pico-duke3D/blob/v0.7_bl/CHANGELOG.md#v07_bl),
  **Quake II**
  [v0.5-alpha_bl](https://github.com/PicoPlus-devel/pico-quake2/blob/v0.5-alpha_bl/CHANGELOG.md#v05-alpha_bl) and
  **Diablo**
  [v0.3-alpha_bl](https://github.com/PicoPlus-devel/pico-lutionX/blob/v0.3-alpha_bl/CHANGELOG.md#v03-alpha_bl).

## v0.11

The Pico Computer 3 is a new board.

> **Do you need to update?** Only on a Pico Computer 3. On the other boards
> nothing changes: the new versions of *Doom*, *Duke Nukem 3D*, *Quake II* and
> *Diablo* in the SD-card archive differ from the previous ones only on the new
> board.

### New board

The **[Pico Computer 3](https://github.com/UKTailwind/Pico-Computer-3)**
(HW_CONFIG 17), an RP2350B board with an HDMI connector, a microSD card slot,
PSRAM, a USB hub with four USB-A ports and an audio jack. It has its own loader,
`pico-bootLoader_PicoComputer3_arm.uf2`, and its own folder on the card,
`/emu/17/`, with every application except *ColecoVision*. USB controllers go in
the USB-A ports, and NES or SNES controllers and a Wii Classic controller connect
to the I/O header. The board has not been tested yet, and the pin assignment may
still change. Thanks to javavi, who added the board to the emulators.

### Updated applications

**Doom**
[v0.7](https://github.com/PicoPlus-devel/pico-doom/releases/tag/v0.7),
**Duke Nukem 3D**
[v0.7](https://github.com/PicoPlus-devel/pico-duke3D/releases/tag/v0.7),
**Quake II**
[v0.5-alpha](https://github.com/PicoPlus-devel/pico-quake2/releases/tag/v0.5-alpha)
and **Diablo**
[v0.3-alpha](https://github.com/PicoPlus-devel/pico-lutionX/releases/tag/v0.3-alpha)
run on the Pico Computer 3. The emulators and arcade games keep their versions:
they already support the board.

## v0.10

On boards with HSTX video, the menu can switch between HDMI and DVI, and the
applications it starts use the same mode. In DVI mode the picture no longer
drops out or flickers. The Waveshare RP2350-PiZero on the PCB by Liu Szuping is
a new board, and Windows Defender no longer removes **updateAll** from the card.

> **Do you need to update?** Yes. Re-flash the board, and replace the `/emu` and
> `/updateAll` folders on the card with the ones in the new
> `pico-bootLoader_sdcard.zip`, or let **updateAll** install it.

> [!NOTE]
> **This is a re-release of v0.10.** Windows Defender reported the `updateAll.exe`
> of the first v0.10 release as a virus. That was a false alarm, but Defender
> removed the program from the card, so v0.10 was published again on 14 November
> 2026 with updateAll v1.0.1, which Defender no longer reports. If `updateAll.exe`
> is missing from your card, download `updateAll-v1.0.1.exe` from this page. A
> copy of updateAll that is still on the card offers the new version itself.

### Changes

- **updateAll v1.0.1.** Windows Defender reported `updateAll.exe` as
  `Trojan:Win32/Bearfoos.A!ml` and removed it, often right after the SD-card
  archive was installed. This was a false alarm: the program does what it did
  before, but it is now built so that Defender no longer reports it in our
  tests.
- **Display mode** in the options menu (SELECT): HDMI, which carries picture and
  sound, or DVI, for monitors and TVs that do not accept an HDMI signal. If the
  screen stays black, hold SELECT and press A to switch to DVI.
- **Applications start in the menu's display mode.** Before an emulator, arcade
  game or computer emulator starts, its own *Display Mode* setting is set to
  match. *Doom*, *Duke Nukem 3D*, *Quake II* and *Diablo* now have a display mode
  setting of their own, and follow the menu's too. In DVI mode the sound plays
  on the board's own audio output.
- **No more picture drop-outs or flickering lines in DVI mode.** On boards with
  HSTX video, in DVI mode, the picture could randomly drop out, and now and then
  a single line was shown shifted to the right for one frame.
- **NES and SNES controllers on the controller ports are now read with the same
  timing as a real console**, on all boards, in the menu, the emulators and the
  arcade games. In the Super Nintendo emulator, an original SNES Mouse no longer
  keeps moving after it has stopped. Thanks to javavi.
- Theme 1 has new artwork for *Doom* and *Duke Nukem 3D*.

### New board

The **Waveshare RP2350-PiZero on the PCB by Liu Szuping** (szuping), with an HDMI
port, an audio jack, two NES/SNES controller ports and a socket for an ESP32
module (HW_CONFIG 18). It has its own loader,
`pico-bootLoader_WaveShareRP2350PiZeroLiuPCB_arm_piousb.uf2`, and its own folder
on the card, `/emu/18/`, with every application except *ColecoVision*. Sound
plays on HDMI and on the audio jack. A USB controller goes in
the PIO-USB port of the RP2350-PiZero. The Super Nintendo emulator, PC Engine CD
games, *OutRun*, *Duke Nukem 3D*, *Quake II*, *Diablo* and the full version of
*Doom* need a PSRAM chip soldered onto the RP2350-PiZero. The PCB design is not
yet available.

**Known issue:** on this board, some TVs and monitors lose the picture for a few
seconds at a time in the applications that run at 384 MHz: the Super Nintendo,
Genesis and Commodore 64 emulators, *OutRun*, *Salamander*, *Doom*, *Duke Nukem
3D*, *Quake II* and *Diablo*, and PC Engine CD games with *Overclock* on. Other
TVs and monitors show the picture without interruption.

### Updated applications

Every application except *ColecoVision* has been updated for the new board, and
has the fixes above where they apply. Also new:

- **Phoenix**
  [v0.3](https://github.com/PicoPlus-devel/pico-phoenix/releases/tag/v0.3),
  **Moon Cresta**
  [v0.3](https://github.com/PicoPlus-devel/pico-mooncresta/releases/tag/v0.3),
  **Galagino**
  [v0.3](https://github.com/PicoPlus-devel/pico-galagino/releases/tag/v0.3) and
  **Salamander**
  [v0.3](https://github.com/PicoPlus-devel/pico-salamander/releases/tag/v0.3):
  the DIP switches, such as coins per credit, lives and the bonus life, can be
  changed in the settings menu. Salamander also offers the game's own test
  screens there, as *Service mode*.
- **Galagino**: *Xevious*, *Gaplus*, *Mappy* and *The Tower of Druaga* no longer
  show missing text or wrong colors when started after another game, *Pengo*
  gives one credit per coin instead of two, and *1942* no longer misses coins
  inserted in quick succession.
- **Doom**
  [v0.6](https://github.com/PicoPlus-devel/pico-doom/releases/tag/v0.6),
  **Duke Nukem 3D**
  [v0.6](https://github.com/PicoPlus-devel/pico-duke3D/releases/tag/v0.6),
  **Quake II**
  [v0.4-alpha](https://github.com/PicoPlus-devel/pico-quake2/releases/tag/v0.4-alpha)
  and **Diablo**
  [v0.2-alpha](https://github.com/PicoPlus-devel/pico-lutionX/releases/tag/v0.2-alpha):
  the display mode setting described above. On the Murmulator M2, *Doom* and
  *Duke Nukem 3D* now start in DVI until another mode is chosen.

**NES**
[v0.56](https://github.com/PicoPlus-devel/pico-infonesPlus/releases/tag/v0.56) and
[v0.56.1](https://github.com/PicoPlus-devel/pico-infonesPlus/releases/tag/v0.56.1),
**Super Nintendo**
[v0.11](https://github.com/PicoPlus-devel/pico-snesPlus/releases/tag/v0.11),
**PC Engine**
[v0.10](https://github.com/PicoPlus-devel/pico-pcePlus/releases/tag/v0.10),
**Master System/Game Gear**
[v0.34](https://github.com/PicoPlus-devel/pico-smsplus/releases/tag/v0.34),
**Genesis**
[v0.21](https://github.com/PicoPlus-devel/pico-genesisPlus/releases/tag/v0.21),
**Videopac**
[v0.7](https://github.com/PicoPlus-devel/pico-pacPlus/releases/tag/v0.7),
**Game Boy**
[v0.16](https://github.com/PicoPlus-devel/pico-peanutGB/releases/tag/v0.16),
**TI-99/4A**
[v0.4](https://github.com/PicoPlus-devel/pico-994A/releases/tag/v0.4),
**Commodore 64**
[v0.3](https://github.com/PicoPlus-devel/pico-c64/releases/tag/v0.3),
**OutRun**
[v0.7](https://github.com/PicoPlus-devel/pico-outrun/releases/tag/v0.7),
**Dragon's Lair**
[v0.2](https://github.com/PicoPlus-devel/pico-dragonslair/releases/tag/v0.2) and
**1943**
[v0.3](https://github.com/PicoPlus-devel/pico-1943/releases/tag/v0.3) have only
the changes above.

## v0.9

USB controllers on the Adafruit Fruit Jam and the other boards with PIO-USB
are now found at every start, in the menu and in the applications. On boards
with HSTX video the applications no longer show small dots or lines in the
picture. *Diablo* joins the Ports category, *Salamander* the Arcade category,
the *Commodore 64 and 128* the Computer category, and **updateAll** now also
installs the BIOS files the emulators need.

> **Do you need to update?** Yes. Re-flash the board, and replace the `/emu` and
> `/updateAll` folders on the card with the ones in the new
> `pico-bootLoader_sdcard.zip`. Then run **updateAll**, where the data of *Diablo*
> is already ticked, and tick what else you want, such as the BIOS files.

### Changes

- **USB controllers on the Adafruit Fruit Jam and other boards with PIO-USB are
  now found at every start.** On boards with an older RP2350 chip they were
  often not detected, in the menu and in the applications.
- **USB controllers connected through a USB hub are found reliably** on boards
  that use their built-in USB port, such as a Pimoroni Pico Plus 2, the Murmulator
  M2 and the Olimex RP2040-PICO-PC. They were often not found, and the board could
  stop.
- **No more dots or lines in the picture.** On boards with HSTX video, some TVs
  and monitors showed small dots or short dotted lines in some applications, for
  example in the Genesis and Super Nintendo emulators, or with Overclock on. The
  picture is now clean, and the built-in USB port can still be used for
  controllers and USB drive mode. The **Video Clock Fix** setting of the
  emulators is no longer needed and has been removed. Thanks to szuping for the
  hint that led to this fix.
- **Diablo** joins the Ports category, as an early test version. It runs on the
  Adafruit Fruit Jam and on a Pimoroni Pico Plus 2 with the Adafruit DVI and
  microSD breakouts, and needs 8 MB of PSRAM and 16 MB of flash. updateAll
  installs the shareware version and the files the game needs in
  `/roms/devilutionx/`.
- **Salamander** joins the Arcade category: Konami's *Salamander* and
  *Lifeforce*. It runs on the same boards as *OutRun*: the Adafruit Fruit Jam, the
  Adafruit DVI and microSD breakouts, the Murmulator M2, the Adafruit Feather
  RP2350 and the Olimex RP2040-PICO-PC. PSRAM is optional: without it, such as on
  a Raspberry Pi Pico 2, the game is copied into flash the first time it starts.
  The games are not
  included: copy MAME's `salamand.zip` to `/roms/arcade/SALAMAND` and
  `lifefrce.zip` to `/roms/arcade/LIFEFRCE`, or let updateAll install them.
- **Commodore 64 and 128** join the Computer category. The Commodore 64 runs on
  every board; the Commodore 128 needs HSTX video and PSRAM. The emulator has so
  far been tried only on the Adafruit Fruit Jam and with the Adafruit DVI and
  microSD breakouts. Programs, disks, tapes and cartridges go in `/roms/C64`, and
  updateAll installs the ROM files it needs. See the
  [pico-c64 README](https://github.com/PicoPlus-devel/pico-c64#readme).
- **updateAll installs the BIOS files**, as MiSTer's Update All does: for the
  TI-99/4A, Commodore 64 and 128, Videopac, ColecoVision and PC Engine CD, and
  for Famicom Disk System games and Sega CD discs. The Windows program shows
  them as one entry, **BIOS**. As with the ROM sets,
  holding the rights to them is your responsibility.
- **updateAll tells you when a new SD-card archive is available**, and installs
  it on the card. This overwrites files on the card, so the Windows program asks
  first. Only files that changed are written, and a menu list you edited is first
  saved as `.bak`. updateAll cannot flash the board, but tells you when
  a release needs it. The Windows program warns before it installs the archive on
  a drive with other files but no `/emu` folder; the scripts install it there only
  if you ask.
- **You choose the ROM sets and BIOS files in updateAll.** In the Windows program,
  **SD card files** and the data of the ported games start ticked, so tick the ROM
  sets and BIOS files you want. The scripts ask.
  Both remind you that ROM sets and BIOS files are copyrighted.
- **The updateAll Windows program can update itself.** When a newer version
  exists, it asks you, and with **Yes** it downloads the new version and restarts.
  It now has its own version number, shown in its title bar.
- **The updateAll Windows program is easier to follow.** It lists each file with
  its own progress bar, and the bar at the bottom now shows the whole run. A
  **Select all** box ticks or unticks all sets, and the full report is still
  there under **Show log**.

### Updated applications

The applications have the fixes above where they apply. Those that overclock now
run at 384 MHz instead of 378 MHz, and in the menus of the emulators and arcade
games, Enter selects and Esc goes back on a USB keyboard. Also new:

- **Super Nintendo**
  [v0.9](https://github.com/PicoPlus-devel/pico-snesPlus/releases/tag/v0.9) and
  [v0.10](https://github.com/PicoPlus-devel/pico-snesPlus/releases/tag/v0.10): an
  original SNES Mouse can be used in controller port 1, for *Mario Paint* and
  other mouse games.
- **PC Engine**
  [v0.9](https://github.com/PicoPlus-devel/pico-pcePlus/releases/tag/v0.9):
  SuperGrafx games run at full speed on more boards.
- **Master System/Game Gear**
  [v0.33](https://github.com/PicoPlus-devel/pico-smsplus/releases/tag/v0.33): the
  YM2413 FM setting always matches the speed the board runs at.
- **OutRun**
  [v0.6](https://github.com/PicoPlus-devel/pico-outrun/releases/tag/v0.6): the
  settings menu no longer opens by itself with a controller on the Wii port.
- **Galagino**
  [v0.2.1](https://github.com/PicoPlus-devel/pico-galagino/releases/tag/v0.2.1): a
  screen at start-up shows which games can be played.
- **Galagino**, **Phoenix**
  [v0.2.3](https://github.com/PicoPlus-devel/pico-phoenix/releases/tag/v0.2.3),
  **Moon Cresta**
  [v0.2.3](https://github.com/PicoPlus-devel/pico-mooncresta/releases/tag/v0.2.3)
  and **1943**
  [v0.2](https://github.com/PicoPlus-devel/pico-1943/releases/tag/v0.2): the
  scanline mode is no longer offered on boards with PicoDVI video.
- **Duke Nukem 3D**
  [v0.5](https://github.com/PicoPlus-devel/pico-duke3D/releases/tag/v0.5): USB
  mouse support, and the SNES Mouse with the Adafruit DVI and microSD breakouts.
- **Quake II**
  [v0.3-alpha](https://github.com/PicoPlus-devel/pico-quake2/releases/tag/v0.3-alpha)
  and
  [v0.3.1-alpha](https://github.com/PicoPlus-devel/pico-quake2/releases/tag/v0.3.1-alpha):
  the first load of a level no longer ends with "Loading plaque timed out", and
  an original SNES Mouse can be used on the Pimoroni Pico Plus 2. On that board,
  USB devices now go on the Pico's own USB port, not on a USB-A socket on GPIO 20
  and 21. The game can now also be quit with a controller.

**NES**
[v0.55](https://github.com/PicoPlus-devel/pico-infonesPlus/releases/tag/v0.55),
**Genesis**
[v0.20](https://github.com/PicoPlus-devel/pico-genesisPlus/releases/tag/v0.20),
**Videopac**
[v0.6.2](https://github.com/PicoPlus-devel/pico-pacPlus/releases/tag/v0.6.2),
**Game Boy**
[v0.15.2](https://github.com/PicoPlus-devel/pico-peanutGB/releases/tag/v0.15.2),
**TI-99/4A**
[v0.3.1](https://github.com/PicoPlus-devel/pico-994A/releases/tag/v0.3.1),
**Dragon's Lair**
[v0.1.2](https://github.com/PicoPlus-devel/pico-dragonslair/releases/tag/v0.1.2)
and **Doom**
[v0.5](https://github.com/PicoPlus-devel/pico-doom/releases/tag/v0.5) have only the
changes above.

## v0.8

**updateAll** now also installs the free shareware and demo data of *Doom*,
*Duke Nukem 3D* and *Quake II*, so these games no longer need files from
elsewhere.

> **Do you need to update?** Yes. Re-flash the board, replace the `/emu` and
> `updateAll` folders on the card with the ones in the new
> `pico-bootLoader_sdcard.zip`, and run **updateAll**: *Doom!* needs it, as the
> archive no longer contains Doom's game data.

### Changes

- **Quake II** joins the Ports category. It runs on the Adafruit Fruit Jam and
  on a Pimoroni Pico Plus 2 with the Adafruit DVI and microSD breakouts, and
  needs 8 MB of PSRAM and 16 MB of flash.
- The picture no longer drops out, and the board no longer locks up, while an
  application is being written to flash. This affected the boards that show a
  progress bar during flashing, since v0.7.
- *Doom!*'s game data now lives in `/roms/doom/` on the card, where updateAll
  puts it. It is the same file for every board.
- When that file is missing, the menu says so and names the folder it belongs
  in, instead of starting the game without it.
- updateAll installs the shareware version of *Duke Nukem 3D* in
  `/roms/duke3d/` and the *Quake II* demo in `/roms/quake2/`.
- **PicoNES PCB with SNES controller ports.** PCB design v2.8, designed by
  John Edgar Park ([johnedgarpark](https://twitter.com/johnedgarpark)), has
  two SNES controller ports, so original SNES controllers plug in without an
  adapter cable. The Gerber file `pico_nesPCB_v2.8_SNES_PORTS.zip` is attached
  to the release. See
  [Custom PCBs](https://github.com/PicoPlus-devel/pico-bootLoader#custom-pcbs).
- All PicoNES designs, with parts lists and pictures, are now described in the
  [PCB README](https://github.com/PicoPlus-devel/pico_shared/blob/main/PCB/README.md).

## v0.7.2

An SD-card update: **Galagino** now plays 47 arcade games instead of six, and
**1943** joins the Arcade category. **updateAll** installs the ROM sets of all
of them, and now fetches the latest list of sets from GitHub each time it
starts, so sets added later no longer need an SD-card update. The loader itself
is unchanged since v0.7.

> **Do you need to update?** Only the card. Replace the `/emu` folder on it with
> the one in the new `pico-bootLoader_sdcard.zip`, and copy its `updateAll`
> folder as well. The board does not have to be re-flashed, and your ROMs, save
> states and everything else outside `/emu` are untouched.

**Update:** the SD-card archive now has **1943**
[v0.1.1](https://github.com/PicoPlus-devel/pico-1943/releases/tag/v0.1.1). On
boards without PSRAM, such as a Pico 2 on the PicoNES PCB, 1943 stopped at
start-up with an "Out of memory" error when its games had been installed
unzipped, the way updateAll installs them. If you downloaded the archive
before, replace the `/emu` folder on your card again.

### New on the card

**1943** plays Capcom's *1943: The Battle of Midway* and *1943 Kai: Midway
Kaisen* on every board. When both games are on the card, a menu chooses one at
start-up. The games are not included: copy MAME's `1943.zip` to
`/roms/arcade/1943` and `1943kai.zip` to `/roms/arcade/1943KAI`, or let
**updateAll** install them.

### Updated applications

- **Galagino**
  [v0.2](https://github.com/PicoPlus-devel/pico-galagino/releases/tag/v0.2):
  41 more games, from [GalaginoPlus](https://github.com/VirtualClaudioBoy/GalaginoPlus),
  among them *Ms. Pac-Man*, *Donkey Kong Jr.*, *Galaxian*, *Space Invaders*,
  *Mr. Do!*, *BurgerTime*, *Time Pilot*, *Mappy* and *Xevious*. Each game reads
  its MAME zip from its own folder below `/roms/arcade`; the
  [pico-galagino README](https://github.com/PicoPlus-devel/pico-galagino#game-data)
  lists them, and **updateAll** installs them. High scores are now saved on the
  card. On boards without PSRAM, only the larger games are copied into flash,
  the first time they are started. Left alone, the game menu shows one game
  after another.
- **Phoenix**
  [v0.2.2](https://github.com/PicoPlus-devel/pico-phoenix/releases/tag/v0.2.2),
  **Moon Cresta**
  [v0.2.2](https://github.com/PicoPlus-devel/pico-mooncresta/releases/tag/v0.2.2)
  and **OutRun**
  [v0.5.1](https://github.com/PicoPlus-devel/pico-outrun/releases/tag/v0.5.1)
  play as before; their own release pages now also offer `updateAll.exe`.

Every other application is the same version as in v0.7.1. The exact version of
every application is in the table at the end of this page and in
`/emu/versions.txt`.

## v0.7.1

An SD-card update: **Dragon's Lair** joins the Arcade category, and Phoenix,
Moon Cresta and Galagino have new versions. The loader itself is unchanged
since v0.7.

> **Do you need to update?** Only the card. Replace the `/emu` folder on it with
> the one in the new `pico-bootLoader_sdcard.zip`, and copy its `updateAll` and
> `ld2pico` folders as well if you want to use them. The board does not have to
> be re-flashed, and your ROMs, save states and everything else outside `/emu`
> are untouched.

### New on the card

**Dragon's Lair**, Cinematronics' 1983 laserdisc game, runs on every board.
The game is not included: besides MAME's `dlair.zip`, it needs its laserdisc,
which you convert once on a computer from MAME's `dlair.chd` into the file
`lair.pld`. The Windows program that does this, `ld2pico.exe`, is in the
`ld2pico` folder of the SD-card archive. Both files go to `/roms/arcade/DLAIR`
on the card; see the
[ld2pico README](https://github.com/PicoPlus-devel/pico-bootLoader/blob/main/ld2pico/README.md).

**updateAll** now also installs the ROMs of Dragon's Lair, but not its
laserdisc.

### Updated applications

- **Phoenix**
  [v0.2.1](https://github.com/PicoPlus-devel/pico-phoenix/releases/tag/v0.2.1)
  and **Moon Cresta**
  [v0.2.1](https://github.com/PicoPlus-devel/pico-mooncresta/releases/tag/v0.2.1):
  on boards such as the Adafruit Fruit Jam, every line of the picture is now
  shown when Tate mode is off.
- **Galagino**
  [v0.1.2](https://github.com/PicoPlus-devel/pico-galagino/releases/tag/v0.1.2):
  *1942* runs at full speed and its sound no longer stutters. On boards such as
  the Adafruit Fruit Jam, the sound of the games no longer drops out every few
  seconds, and every line of the picture is shown when Tate mode is off.

Every other application is the same version as in v0.7. The exact version of
every application is in the table at the end of this page and in
`/emu/versions.txt`.

## v0.7

A release of both halves, the loader and the SD card. The loader shows an
overview of the board and supports one more, the **Olimex RP2040-PICO-PC**.
Every application on the card has a new version, and the card gains three arcade
entries, **Phoenix**, **Moon Cresta** and **Galagino** (six games), and
**updateAll**, a tool that installs the arcade ROMs.

> **Do you need to update?** Yes, both parts. Re-flash the board with the
> loader `.uf2` for your hardware, and replace the `/emu` folder on your card
> with the one in the new `pico-bootLoader_sdcard.zip`; copy its `updateAll`
> folder as well if you want to use it. Your ROMs, save states and everything
> else outside `/emu` are untouched. The emulators return their settings to the
> defaults once, the first time they start after the update.

### The loader

**System information.** The options menu (SELECT) now shows the board's
hardware configuration, and how much flash, SRAM, PSRAM and SD-card space is
used and free.

**Clearer progress while flashing.** When an application is written to flash,
the screen says whether it is erasing or writing, and how far along it is.

**Faster start-up and flashing.** The menu appears sooner: the loader no longer
reads the whole application file at every start to check that it still matches
what is in flash. For this it keeps a small file, `.flashed`, in the board's
folder on the card, which can be deleted at any time. Writing an application to
flash takes less time, and on boards without PSRAM a game started from an
emulator's menu starts slightly sooner.

**SNES controllers on the controller port.** A SNES controller on the board's
own controller port, such as the built-in pad of the PicoSNES, now starts an
application with A and goes back with B, as a USB SNES controller does. Before,
B started an application and Y went back.

### New board and PCB

The **Olimex RP2040-PICO-PC** with a Raspberry Pi Pico 2 in place of the original
Pico (HW_CONFIG 15). It has its own loader, `pico-bootLoader_OlimexPicoPC_arm.uf2`,
and its own folder on the card, `/emu/15/`, with the emulators, *Doom* and
*Duke Nukem 3D*. Sound plays on HDMI and on the board's audio jack. A USB
controller goes in the USB-A port, a NES or SNES controller in the UEXT
connector. The Super Nintendo emulator, PC Engine CD games, *OutRun*,
*Duke Nukem 3D* and the full version of *Doom* need a PSRAM chip fitted to the
Pico 2 (GPIO 8). Thanks to [DnCraptor](https://github.com/DnCraptor), who
contributed the support for this board.

The **PicoSNES**, Gavin Knight's PCB that builds the complete console into a
SNES controller. It runs the Murmulator M2 loader,
`pico-bootLoader_MurmulatorM2_arm.uf2`, and reads its applications from
`/emu/13/`. The README's
[PicoSNES section](https://github.com/PicoPlus-devel/pico-bootLoader#picosnes-pcb-hw_config-13)
links to the build guide and the PCB files. Thanks Gavin!

### New on the card

**Phoenix**, Amstar's 1980 arcade shooter, runs on every board. The game ROMs
are copyright Amstar and not included: copy MAME's `phoenix.zip` to
`/roms/arcade/PHOENIX` on the card, as it is or unzipped. The game tells you on
screen if any files are missing. Phoenix was made for a monitor standing on its
side; on a normal screen the picture is turned upright, and the new **Tate
mode** setting shows it unrotated for a monitor turned on its side.

**Moon Cresta**, Nichibutsu's 1980 arcade shooter, runs on every board as well.
The game ROMs are copyright Nichibutsu and not included: copy MAME's
`mooncrst.zip` to `/roms/arcade/MOONCRESTA` on the card, as it is or unzipped.
Like Phoenix, it is a vertical game and has the same **Tate mode** setting.

**Galagino** brings six arcade games in one application: Pac-Man, Galaga,
Donkey Kong, Frogger, Dig Dug and 1942, chosen from a menu of their logos. It is
a port of Till Harbaum's [Galagino](https://github.com/harbaum/galagino) and
runs on every board. The game ROMs are not included: copy each game's MAME zip
to its own folder under `/roms/arcade` on the card, as it is or unzipped; see
the [pico-galagino README](https://github.com/PicoPlus-devel/pico-galagino#game-data).
On boards without PSRAM it copies the ROMs into flash the first time it starts,
which takes a few seconds, and again after another application has been written
over them. Like Phoenix, the games are vertical and have the
**Tate mode** setting.

**updateAll** puts the ROMs of the arcade games on the card: OutRun, Phoenix,
Moon Cresta and the six Galagino games. It is in the `updateAll` folder of the SD-card
archive: `updateAll.exe` for Windows, and the same tool as a Python and a
PowerShell script for other systems. Give it the MAME zips you have and it puts
each game's files in the folder the game reads. Zips you do not have are
downloaded from a third-party ROM database that is set up by default; untick
**Download missing zips** to use only your own. The ROMs are copyright of their
makers and are not included, and you are responsible for holding the rights to
them. See the
[updateAll README](https://github.com/PicoPlus-devel/pico-bootLoader/blob/main/updateAll/README.md).

### Updated applications

Every application that was already on the card has a new version. Most of them
now run on the Olimex board, close the controller test by holding SELECT + UP for 2 seconds
(SELECT + START clashed with some 8BitDo controllers), and make B work
straight away on the AliExpress SNES-style USB controller. The NES, Super
Nintendo, Genesis, PC Engine and Master System emulators also have a new
~~**Video Clock Fix** setting, for TVs and monitors that show small dots or lines
in the picture~~ (removed in v0.9). Each version below links to its own release notes.

- **Nintendo Entertainment System**
  [v0.53](https://github.com/PicoPlus-devel/pico-infonesPlus/releases/tag/v0.53)
  and [v0.54](https://github.com/PicoPlus-devel/pico-infonesPlus/releases/tag/v0.54):
  more games start, among them *Super Mario Bros. + Tetris + Nintendo World Cup*
  and the Datach games. Nine colour palettes to choose from, and a
  **Button Layout** setting for controllers with four face buttons.
- **Super Nintendo**
  [v0.7](https://github.com/PicoPlus-devel/pico-snesPlus/releases/tag/v0.7)
  and [v0.8](https://github.com/PicoPlus-devel/pico-snesPlus/releases/tag/v0.8):
  *Far East of Eden Zero*, *Street Fighter Alpha 2* and *Star Ocean* now play,
  and scrolling games no longer tear. A game too large for PSRAM now starts
  straight after it has been copied to flash, instead of returning to this
  menu.
- **Genesis / Mega Drive**
  [v0.17](https://github.com/PicoPlus-devel/pico-genesisPlus/releases/tag/v0.17),
  [v0.18](https://github.com/PicoPlus-devel/pico-genesisPlus/releases/tag/v0.18)
  and [v0.19](https://github.com/PicoPlus-devel/pico-genesisPlus/releases/tag/v0.19):
  MD+ games, games larger than 4 MB such as *Super Street Fighter II*, 6-button
  controllers, and some Sega CD games, although most of those are too slow to
  play. Controllers other than Genesis ones have a new button layout. On boards
  without PSRAM, a game too large for the flash can no longer overwrite the
  loader. As on the Super Nintendo, a game too large for PSRAM now starts
  straight after it has been written to flash, instead of returning to this
  menu.
- **PC Engine**
  [v0.8](https://github.com/PicoPlus-devel/pico-pcePlus/releases/tag/v0.8) and
  **Master System / Game Gear**
  [v0.32](https://github.com/PicoPlus-devel/pico-smsplus/releases/tag/v0.32):
  the Olimex board, ~~the Video Clock Fix setting~~ and the fixes above.
- **Game Boy**
  [v0.15](https://github.com/PicoPlus-devel/pico-peanutGB/releases/tag/v0.15),
  **Videopac**
  [v0.6](https://github.com/PicoPlus-devel/pico-pacPlus/releases/tag/v0.6)
  and **TI-99/4A**
  [v0.3](https://github.com/PicoPlus-devel/pico-994A/releases/tag/v0.3):
  the Olimex board and the fixes above.
- **OutRun**
  [v0.4](https://github.com/PicoPlus-devel/pico-outrun/releases/tag/v0.4) and
  [v0.5](https://github.com/PicoPlus-devel/pico-outrun/releases/tag/v0.5):
  the Olimex board and the fixes above. Its settings are now kept in the same
  file as those of the other arcade games.
- **Doom**
  [v0.3](https://github.com/PicoPlus-devel/pico-doom/releases/tag/v0.3) and
  **Duke Nukem 3D**
  [v0.4](https://github.com/PicoPlus-devel/pico-duke3D/releases/tag/v0.4): the
  Olimex board.
- **ColecoVision**
  [1.6](https://github.com/cogliano/Adafruit_ColecoJam/releases/tag/1.6) and
  [1.7](https://github.com/cogliano/Adafruit_ColecoJam/releases/tag/1.7): a
  start-up screen with sound, and screensaver fixes.

The exact version of every application is in the table at the end of this page
and in `/emu/versions.txt`.

## v0.6.3

A new version of the Master System / Game Gear emulator, which also appears in
the **Handheld** category as **Game Gear**. See the
[v0.6.3 release notes](https://github.com/PicoPlus-devel/pico-bootLoader/releases/tag/v0.6.3).

## v0.6.2

New versions of ten applications, most of them with a setting for TVs that cut
off the edges of the screen. See the
[v0.6.2 release notes](https://github.com/PicoPlus-devel/pico-bootLoader/releases/tag/v0.6.2).

## v0.6.1

A new version of the NES emulator, with a setting to switch off the
8-sprites-per-line limit, and a fix for games that failed to start a second time
on boards without PSRAM. See the
[v0.6.1 release notes](https://github.com/PicoPlus-devel/pico-bootLoader/releases/tag/v0.6.1).

## v0.6

A release of both halves: the menu gained categories, an options menu and USB
drive mode, and the card gained the TI-99/4A, OutRun and the ColecoVision. See
the [v0.6 release notes](https://github.com/PicoPlus-devel/pico-bootLoader/releases/tag/v0.6).

## v0.4

Sega Genesis at full speed on HSTX boards, a recently played list in every
emulator, and DVI-only monitors working again. See the
[v0.4 release notes](https://github.com/PicoPlus-devel/pico-bootLoader/releases/tag/v0.4).

## v0.3

Documentation and Gerber files for the three custom PCBs; the loader itself did
not change. See the
[v0.3 release notes](https://github.com/PicoPlus-devel/pico-bootLoader/releases/tag/v0.3).

## v0.2

The first release with the SD-card archive, artwork themes, on-screen help and *Duke Nukem 3D*.
See the [v0.2 release notes](https://github.com/PicoPlus-devel/pico-bootLoader/releases/tag/v0.2)
for the full list.
