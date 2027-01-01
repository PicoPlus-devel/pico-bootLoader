# updateAll

`updateAll` installs arcade ROM sets on the SD card of a pico-bootLoader console or of a standalone arcade application. It takes MAME ROM zips from a folder, downloads the zips that are not in it from the configured databases, and extracts each set into the folder on the SD card where its application looks for it. It also installs the freely distributed shareware and demo data of the ported games *Doom*, *Duke Nukem 3D*, *Quake II* and *Diablo*, and the assets of the DevilutionX engine that *Diablo* runs on, see [Game data](#game-data), and the BIOS files that the emulators need, see [BIOS files](#bios-files), and the box art and game information that the file browsers of the emulators show, see [Metadata packs](#metadata-packs). On a pico-bootLoader card it also reports a newer SD-card archive and installs it, see [SD-card archive](#sd-card-archive).

The ROM sets are copyright of their manufacturers and are not included. The shipped `updateAll.json` configures one download database, [ArcadeROMsDB_MiSTer](https://github.com/zakk4223/ArcadeROMsDB_MiSTer), a third-party database that is not part of this project, so zips that are not in the zip folder are downloaded from it by default. The user is responsible for holding the rights to the ROM sets, whether they are supplied as zips or downloaded. The same holds for the BIOS files, which are copyright of their manufacturers as well and are downloaded from the third-party sources listed under [BIOS files](#bios-files). They are installed only when **BIOS** is ticked in the Windows program, when the question of the script is answered with yes, or with `--core bios` or `--all` (Python), or `-Core bios` or `-All` (PowerShell). To use only zips you supply, untick **Download missing files** in the Windows program, pass `--no-download` (Python) or `-NoDownload` (PowerShell), or set `"databases": []` in `updateAll.json` and remove its `config_url`; see [Download databases](#download-databases).

Three equivalent implementations are provided: `updateAll.exe`, a Windows program with a window, `updateAll.py` (Python) and `updateAll.ps1` (PowerShell). All three read the same configuration file, `updateAll.json`; the Windows program also carries a built-in copy of it. At every start, all three first read the latest version of that file from this repository, so that sets added after the SD-card archive was made are installed as well; see [Latest sets](#latest-sets).

## Supported sets

| ID | Application | MAME zip | SD card folder |
| --- | --- | --- | --- |
| `outrun` | pico-outrun | `outrun.zip` (revision B) | `/roms/ORUN` |
| `phoenix` | pico-phoenix, pico-galagino | `phoenix.zip` | `/roms/arcade/PHOENIX` |
| `mooncresta` | pico-mooncresta, pico-galagino | `mooncrst.zip` | `/roms/arcade/MOONCRESTA` |
| `pacman` | pico-galagino | `puckman.zip` (merged), or `pacman.zip` | `/roms/arcade/PACMAN` |
| `galaga` | pico-galagino | `galaga.zip` | `/roms/arcade/GALAGA` |
| `dkong` | pico-galagino | `dkong.zip` | `/roms/arcade/DONKEYKONG` |
| `frogger` | pico-galagino | `frogger.zip` | `/roms/arcade/FROGGER` |
| `digdug` | pico-galagino | `digdug.zip` | `/roms/arcade/DIGDUG` |
| `1942` | pico-galagino | `1942.zip` (revision B) | `/roms/arcade/1942` |
| `alibaba` | pico-galagino | `alibaba.zip` | `/roms/arcade/ALIBABA` |
| `amidar` | pico-galagino | `amidar.zip` | `/roms/arcade/AMIDAR` |
| `anteater` | pico-galagino | `anteater.zip` | `/roms/arcade/ANTEATER` |
| `bagman` | pico-galagino | `bagman.zip` (merged), or `bagmanm2.zip` | `/roms/arcade/BAGMAN` |
| `bombjack` | pico-galagino | `bombjack.zip` | `/roms/arcade/BOMBJACK` |
| `bnj` | pico-galagino | `brubber.zip` (merged), or `bnj.zip` | `/roms/arcade/BUMPNJUMP` |
| `btime` | pico-galagino | `btime.zip` | `/roms/arcade/BURGERTIME` |
| `circusc` | pico-galagino | `circusc.zip` | `/roms/arcade/CIRCUSCHARLIE` |
| `crush` | pico-galagino | `crush.zip` | `/roms/arcade/CRUSHROLLER` |
| `dkong3` | pico-galagino | `dkong3.zip` | `/roms/arcade/DONKEYKONG3` |
| `dkongjr` | pico-galagino | `dkongjr.zip` (merged), or `dkongjrj.zip` | `/roms/arcade/DONKEYKONGJR` |
| `eyes` | pico-galagino | `eyes.zip` | `/roms/arcade/EYES` |
| `fantasy` | pico-galagino | `fantasyu.zip`, or `fantasy.zip` (its former name) | `/roms/arcade/FANTASY` |
| `galaxian` | pico-galagino | `galaxian.zip` | `/roms/arcade/GALAXIAN` |
| `gaplus` | pico-galagino | `gaplus.zip` | `/roms/arcade/GAPLUS` |
| `gyruss` | pico-galagino | `gyruss.zip` | `/roms/arcade/GYRUSS` |
| `ladybug` | pico-galagino | `ladybug.zip` | `/roms/arcade/LADYBUG` |
| `lizwiz` | pico-galagino | `lizwiz.zip` | `/roms/arcade/LIZARDWIZARD` |
| `mappy` | pico-galagino | `mappy.zip` | `/roms/arcade/MAPPY` |
| `mrdo` | pico-galagino | `mrdo.zip` | `/roms/arcade/MRDO` |
| `mrtnt` | pico-galagino | `mrtnt.zip` | `/roms/arcade/MRTNT` |
| `mspacman` | pico-galagino | `mspacman.zip` | `/roms/arcade/MSPACMAN` |
| `nibbler` | pico-galagino | `nibbler.zip` | `/roms/arcade/NIBBLER` |
| `pengo` | pico-galagino | `pengo.zip` | `/roms/arcade/PENGO` |
| `pbaction` | pico-galagino | `pbaction.zip` | `/roms/arcade/PINBALLACTION` |
| `pooyan` | pico-galagino | `pooyan.zip` | `/roms/arcade/POOYAN` |
| `rocnrope` | pico-galagino | `rocnrope.zip` | `/roms/arcade/ROCNROPE` |
| `scramble` | pico-galagino | `scramble.zip` | `/roms/arcade/SCRAMBLE` |
| `invaders` | pico-galagino | `invaders.zip` | `/roms/arcade/SPACEINVADERS` |
| `starforc` | pico-galagino | `starforc.zip` | `/roms/arcade/STARFORCE` |
| `scobra` | pico-galagino | `scobra.zip` | `/roms/arcade/SUPERCOBRA` |
| `theglob` | pico-galagino | `suprglob.zip` (merged), or `theglobp.zip` | `/roms/arcade/THEGLOB` |
| `timeplt` | pico-galagino | `timeplt.zip` | `/roms/arcade/TIMEPILOT` |
| `todruaga` | pico-galagino | `todruaga.zip` | `/roms/arcade/TOWEROFDRUAGA` |
| `turtles` | pico-galagino | `turtles.zip` | `/roms/arcade/TURTLES` |
| `tutankhm` | pico-galagino | `tutankhm.zip` | `/roms/arcade/TUTANKHAM` |
| `vanvan` | pico-galagino | `vanvan.zip` | `/roms/arcade/VANVANCAR` |
| `vanguard` | pico-galagino | `vanguard.zip` | `/roms/arcade/VANGUARD` |
| `xevious` | pico-galagino | `xevious.zip` | `/roms/arcade/XEVIOUS` |
| `gberet` | pico-galagino | `gberet.zip` | `/roms/arcade/GREENBERET` |
| `hyperspt` | pico-galagino | `hyperspt.zip` | `/roms/arcade/HYPERSPORTS` |
| `jailbrek` | pico-galagino | `jailbrek.zip` | `/roms/arcade/JAILBREAK` |
| `pingpong` | pico-galagino | `pingpong.zip` | `/roms/arcade/PINGPONG` |
| `mikie` | pico-galagino | `mikie.zip` | `/roms/arcade/MIKIE` |
| `mrgoemon` | pico-galagino | `mrgoemon.zip` | `/roms/arcade/MRGOEMON` |
| `roadf` | pico-galagino | `roadf.zip` | `/roms/arcade/ROADFIGHTER` |
| `shaolins` | pico-galagino | `kicker.zip` (merged), or `shaolins.zip` | `/roms/arcade/SHAOLINSROAD` |
| `sbasketb` | pico-galagino | `sbasketb.zip` | `/roms/arcade/SUPERBASKETBALL` |
| `tp84` | pico-galagino | `tp84.zip` | `/roms/arcade/TIMEPILOT84` |
| `trackfld` | pico-galagino | `trackfld.zip` | `/roms/arcade/TRACKANDFIELD` |
| `yiear` | pico-galagino | `yiear.zip` | `/roms/arcade/YIEARKUNGFU` |
| `dlair` | pico-dragonslair | `dlair.zip` (revision F2) | `/roms/arcade/DLAIR` |
| `1943` | pico-1943 | `1943.zip` (merged), or `1943u.zip` with `1943.zip` | `/roms/arcade/1943` |
| `1943kai` | pico-1943 | `1943kai.zip` | `/roms/arcade/1943KAI` |
| `salamand` | pico-salamander | `salamand.zip` (version D) | `/roms/arcade/SALAMAND` |
| `lifefrce` | pico-salamander | `salamand.zip` (merged), or `lifefrce.zip` with `salamand.zip` | `/roms/arcade/LIFEFRCE` |
| `nemesis` | pico-salamander | `nemesis.zip` | `/roms/arcade/NEMESIS` |
| `gradius` | pico-salamander | `nemesis.zip` (merged), or `gradius.zip` with `nemesis.zip` | `/roms/arcade/GRADIUS` |
| `twinbee` | pico-salamander | `twinbee.zip` | `/roms/arcade/TWINBEE` |
| `gwarrior` | pico-salamander | `gwarrior.zip` | `/roms/arcade/GWARRIOR` |
| `ddragon` | pico-ddragon | `ddragon.zip` (World set 1) | `/roms/arcade/DDRAGON` |
| `ddragon2` | pico-ddragon | `ddragon2.zip` (World) | `/roms/arcade/DDRAGON2` |
| `contra` | pico-contra | `contra.zip` (US / Asia set 1) | `/roms/arcade/CONTRA` |
| `rastan` | pico-rastan | `rastan.zip` (World, Rev 1) | `/roms/arcade/RASTAN` |
| `tmnt` | pico-tmnt | `tmnt.zip` (World 4 Players, version X) | `/roms/arcade/TMNT` |
| `mia` | pico-tmnt | `mia.zip` (version T) | `/roms/arcade/MIA` |
| `goldnaxe` | pico-system16 | `goldnaxe.zip` (set 6, US) | `/roms/arcade/GOLDNAXE` |
| `aurail` | pico-system16 | `aurail.zip` (set 3, US) | `/roms/arcade/AURAIL` |
| `altbeast` | pico-system16 | `altbeast.zip` (set 8) | `/roms/arcade/ALTBEAST` |
| `wb3` | pico-system16 | `wb3.zip` (set 6, World) | `/roms/arcade/WB3` |
| `ddux` | pico-system16 | `ddux.zip` (merged), or `ddux1.zip` with `ddux.zip` | `/roms/arcade/DDUX` |
| `sdi` | pico-system16 | `sdi.zip` (merged), or `sdib.zip` with `sdi.zip` | `/roms/arcade/SDI` |
| `robocop` | pico-robocop | `robocop.zip` (World, revision 4) | `/roms/arcade/ROBOCOP` |
| `robocop2` | pico-robocop2 | `robocop2.zip` (Euro/Asia v0.10) | `/roms/arcade/ROBOCOP2` |
| `bublbobl` | pico-bublbobl | `bublbobl.zip` (Japan, Ver 0.1) | `/roms/arcade/BUBLBOBL` |
| `tokio` | pico-bublbobl | `tokio.zip` (newer) | `/roms/arcade/TOKIO` |
| `zerowing` | pico-toaplan | `zerowing.zip` (2P set) | `/roms/arcade/ZEROWING` |
| `hellfire` | pico-toaplan | `hellfire.zip` (2P set) | `/roms/arcade/HELLFIRE` |
| `outzone` | pico-toaplan | `outzone.zip` | `/roms/arcade/OUTZONE` |
| `truxton` | pico-toaplan | `truxton.zip` (Europe, US) | `/roms/arcade/TRUXTON` |
| `ghouls` | pico-cps1 | `ghouls.zip` (World) | `/roms/arcade/GHOULS` |
| `strider` | pico-cps1 | `strider.zip` (USA) | `/roms/arcade/STRIDER` |
| `forgottn` | pico-cps1 | `forgottn.zip` (World) | `/roms/arcade/FORGOTTN` |
| `dynwar` | pico-cps1 | `dynwar.zip` (USA) | `/roms/arcade/DYNWAR` |
| `willow` | pico-cps1 | `willow.zip` (World) | `/roms/arcade/WILLOW` |
| `unsquad` | pico-cps1 | `unsquad.zip` (USA) | `/roms/arcade/UNSQUAD` |
| `ffight` | pico-cps1 | `ffight.zip` (World) | `/roms/arcade/FFIGHT` |
| `msword` | pico-cps1 | `msword.zip` (World) | `/roms/arcade/MSWORD` |
| `mtwins` | pico-cps1 | `mtwins.zip` (World) | `/roms/arcade/MTWINS` |
| `nemo` | pico-cps1 | `nemo.zip` (World) | `/roms/arcade/NEMO` |
| `cawing` | pico-cps1 | `cawing.zip` (World) | `/roms/arcade/CAWING` |
| `3wonders` | pico-cps1 | `3wonders.zip` (World) | `/roms/arcade/3WONDERS` |
| `kod` | pico-cps1 | `kod.zip` (World) | `/roms/arcade/KOD` |
| `captcomm` | pico-cps1 | `captcomm.zip` (World) | `/roms/arcade/CAPTCOMM` |
| `knights` | pico-cps1 | `knights.zip` (World) | `/roms/arcade/KNIGHTS` |
| `1941` | pico-cps1 | `1941.zip` (World) | `/roms/arcade/1941` |
| `mercs` | pico-cps1 | `mercs.zip` (World) | `/roms/arcade/MERCS` |
| `varth` | pico-cps1 | `varth.zip` (World) | `/roms/arcade/VARTH` |
| `sf2` | pico-cps1 | `sf2.zip` (World 910522) | `/roms/arcade/SF2` |
| `sf2ce` | pico-cps1 | `sf2ce.zip` (World 920513) | `/roms/arcade/SF2CE` |
| `sf2hf` | pico-cps1 | `sf2hf.zip` (World 921209) | `/roms/arcade/SF2HF` |
| `megaman` | pico-cps1 | `megaman.zip` (USA 951006) | `/roms/arcade/MEGAMAN` |
| `sfzch` | pico-cps1 | `sfzch.zip` (CPS Changer, Japan 951020) | `/roms/arcade/SFZCH` |
| `wof` | pico-cps1 | `wof.zip` (World 921031), `qsound.zip` | `/roms/arcade/WOF` |
| `dino` | pico-cps1 | `dino.zip` (World 930201), `qsound.zip` | `/roms/arcade/DINO` |
| `punisher` | pico-cps1 | `punisher.zip` (World 930422), `qsound.zip` | `/roms/arcade/PUNISHER` |
| `slammast` | pico-cps1 | `slammast.zip` (World 930713), `qsound.zip` | `/roms/arcade/SLAMMAST` |
| `mbombrd` | pico-cps1 | `mbombrd.zip` (World 931206), `qsound.zip` | `/roms/arcade/MBOMBRD` |
| `wofch` | pico-cps1 | `wofch.zip` (CPS Changer, Japan 921031), `qsound.zip` | `/roms/arcade/WOFCH` |
| `qad` | pico-cps1 | `qad.zip` (USA 920701) | `/roms/arcade/QAD` |
| `cworld2j` | pico-cps1 | `cworld2j.zip` (Japan 920611) | `/roms/arcade/CWORLD2J` |
| `qtono2j` | pico-cps1 | `qtono2j.zip` (Japan 950123) | `/roms/arcade/QTONO2J` |
| `pokonyan` | pico-cps1 | `pokonyan.zip` (Japan 940322) | `/roms/arcade/POKONYAN` |
| `gulunpa` | pico-cps1 | `gulunpa.zip` (Japan 931220, prototype) | `/roms/arcade/GULUNPA` |
| `pang3` | pico-cps1 | `pang3.zip` (Europe 950601) | `/roms/arcade/PANG3` |
| `ganbare` | pico-cps1 | `ganbare.zip` (Japan 2K0411), not in the download database | `/roms/arcade/GANBARE` |
| `galaga88` | pico-namcos1 | `galaga88.zip` (World) | `/roms/arcade/GALAGA88` |
| `pacmania` | pico-namcos1 | `pacmania.zip` (World) | `/roms/arcade/PACMANIA` |
| `splatter` | pico-namcos1 | `splatter.zip` (World, SH3) | `/roms/arcade/SPLATTER` |
| `dspirit` | pico-namcos1 | `dspirit.zip` (DS3) | `/roms/arcade/DSPIRIT` |
| `shadowld` | pico-namcos1 | `shadowld.zip` (YD3) | `/roms/arcade/SHADOWLD` |
| `dangseed` | pico-namcos1 | `dangseed.zip` (Japan) | `/roms/arcade/DANGSEED` |
| `mwalk` | pico-system18 | `mwalk.zip` (merged), or `mwalkd.zip` with `mwalk.zip` | `/roms/arcade/MWALK` |
| `shdancer` | pico-system18 | `shdancer.zip` (World) | `/roms/arcade/SHDANCER` |
| `astorm` | pico-system18 | `astorm.zip` (merged), or `astorm3d.zip` with `astorm.zip` | `/roms/arcade/ASTORM` |
| `bloxeed` | pico-system18 | `bloxeed.zip` (merged), or `bloxeedd.zip` with `bloxeed.zip` | `/roms/arcade/BLOXEED` |
| `cltchitr` | pico-system18 | `cltchitr.zip` (merged), or `cltchitrd.zip` with `cltchitr.zip` | `/roms/arcade/CLTCHITR` |
| `ddcrew` | pico-system18 | `ddcrew.zip` (merged), or `ddcrew2d.zip` with `ddcrew.zip` | `/roms/arcade/DDCREW` |
| `desertbr` | pico-system18 | `desertbr.zip` (merged), or `desertbrd.zip` with `desertbr.zip` | `/roms/arcade/DESERTBR` |
| `hamaway` | pico-system18 | `hamaway.zip` (Japan, prototype) | `/roms/arcade/HAMAWAY` |
| `lghost` | pico-system18 | `lghost.zip` (merged), or `lghostd.zip` with `lghost.zip` | `/roms/arcade/LGHOST` |
| `wwallyj` | pico-system18 | `wwallyj.zip` (merged), or `wwallyjd.zip` with `wwallyj.zip` | `/roms/arcade/WWALLYJ` |

pico-dragonslair also needs its laserdisc, the file `lair.pld`, which updateAll does not install: it is converted from MAME's `dlair.chd` with `ld2pico.exe`, which the SD-card archive holds in the `ld2pico` folder next to this one. See [ld2pico/README.md](../ld2pico/README.md), and for other systems the [pico-dragonslair README](https://github.com/PicoPlus-devel/pico-dragonslair#game-data).

pico-galagino plays the Midway Pac-Man, MAME's `pacman`, a clone of `puckman`. A merged `puckman.zip`, which the download database provides, holds all of its files; with a split set, have `pacman.zip` and `puckman.zip` in the zip folder together. The same holds for the other games that use a clone: Bagman (`bagmanm2`), Bump 'n' Jump (`bnjm`, a clone of `brubber`), Donkey Kong Jr. (`dkongjrj`), Fantasy (`fantasy`, now `fantasyu` in MAME) and The Glob (`theglobp`, a clone of `suprglob`). Phoenix and Moon Cresta share their folders and sets with pico-phoenix and pico-mooncresta.

pico-1943 plays four versions of 1943; updateAll installs the US one, MAME's `1943u` (revision C), a clone of `1943`. A merged `1943.zip`, which the download database provides, holds all of its files; with a split set, have `1943u.zip` and `1943.zip` in the zip folder together. pico-1943's table of sets, `c1943/c1943_sets.c`, is the source of the two entries: `tools/mkupdateall.py` in pico-1943 writes them into `updateAll.json`.

pico-salamander plays Salamander and Lifeforce, and from its v1.0 on Nemesis, Gradius, TwinBee, Galactic Warriors and Black Panther; updateAll installs Salamander version D, MAME's `salamand`, Lifeforce US, MAME's `lifefrce`, a clone of `salamand`, and the ROM versions of Nemesis (`nemesis`), Gradius (`gradius`, a clone of `nemesis`), TwinBee (`twinbee`) and Galactic Warriors (`gwarrior`). A merged `salamand.zip`, which the download database provides, holds Salamander and Lifeforce, and a merged `nemesis.zip` Nemesis and Gradius; with a split set, have `lifefrce.zip` and `salamand.zip`, or `gradius.zip` and `nemesis.zip`, in the zip folder together. Black Panther (`blkpnthr`) is not in the list, because the download database does not provide it. pico-salamander's table of sets, `salamand/sal_sets.c`, is the source of the six entries: `tools/mkupdateall.py` in pico-salamander writes them into `updateAll.json`.

pico-ddragon plays Double Dragon and Double Dragon II; updateAll installs the World version of each, MAME's `ddragon` and `ddragon2`, both parent sets. pico-ddragon's table of sets, `ddragon/dd_sets.c`, is the source of the two entries: `tools/mkupdateall.py` in pico-ddragon writes them into `updateAll.json`.

pico-contra plays Contra and its European version, Gryzor; updateAll installs the US / Asia version, MAME's `contra`, the parent set. pico-contra's table of sets, `contra/ct_sets.c`, is the source of the entry: `tools/mkupdateall.py` in pico-contra writes it into `updateAll.json`.

pico-rastan plays Rastan and its Japanese version, Rastan Saga; updateAll installs the World version, MAME's `rastan`, the parent set. pico-rastan's table of sets, `rastan/ra_sets.c`, is the source of the entry: `tools/mkupdateall.py` in pico-rastan writes it into `updateAll.json`.

pico-tmnt plays Teenage Mutant Ninja Turtles and M.I.A. - Missing in Action; updateAll installs the World four-player version of TMNT, MAME's `tmnt`, and M.I.A. version T, MAME's `mia`, both parent sets. pico-tmnt's table of sets, `tmnt/tm_sets.c`, is the source of the two entries: `tools/mkupdateall.py` in pico-tmnt writes them into `updateAll.json`.

pico-system16 plays six games of Sega's System 16 board; updateAll installs one version of each: Golden Axe set 6, MAME's `goldnaxe`, Aurail set 3, MAME's `aurail`, Altered Beast set 8, MAME's `altbeast`, and Wonder Boy III set 6, MAME's `wb3`, all parent sets, and Dynamite Dux set 1, MAME's `ddux1`, a clone of `ddux`, and SDI on the System 16B board, MAME's `sdib`, a clone of `sdi`. Merged `ddux.zip` and `sdi.zip`, which the download database provides, hold all of their files; with split sets, have `ddux1.zip` and `ddux.zip`, or `sdib.zip` and `sdi.zip`, in the zip folder together. pico-system16's table of sets, `s16/s16_sets.c`, is the source of the six entries: `tools/mkupdateall.py` in pico-system16 writes them into `updateAll.json`.

pico-robocop plays RoboCop; updateAll installs the World version, revision 4, MAME's `robocop`, the parent set. pico-robocop's table of sets, `robocop/rc_sets.c`, is the source of the entry: `tools/mkupdateall.py` in pico-robocop writes it into `updateAll.json`.

pico-robocop2 plays RoboCop 2; updateAll installs the Euro/Asia version v0.10, MAME's `robocop2`, the parent set. pico-robocop2's table of sets, `robocop2/r2_sets.c`, is the source of the entry: `tools/mkupdateall.py` in pico-robocop2 writes it into `updateAll.json`.

pico-bublbobl plays Bubble Bobble and Tokio; updateAll installs the Japanese version 0.1 of Bubble Bobble, MAME's `bublbobl`, and the newer version of Tokio, MAME's `tokio`, both parent sets. pico-bublbobl's table of sets, `bublbobl/bb_sets.c`, is the source of the two entries: `tools/mkupdateall.py` in pico-bublbobl writes them into `updateAll.json`.

pico-toaplan plays Zero Wing, Hellfire, Out Zone and Truxton; updateAll installs the two-player version of Zero Wing, MAME's `zerowing`, the two-player version of Hellfire, MAME's `hellfire`, Out Zone, MAME's `outzone`, and Truxton, MAME's `truxton`, all parent sets. pico-toaplan's table of sets, `toaplan/tp_sets.c`, is the source of the four entries: `tools/mkupdateall.py` in pico-toaplan writes them into `updateAll.json`.

pico-cps1 plays 36 of Capcom's CPS1 games; updateAll installs the first version of each, always MAME's parent set, from the game's own zip: Ghouls'n Ghosts (World, `ghouls`), Strider (USA, `strider`), Forgotten Worlds (World, `forgottn`) and so on, as in the table above. pico-cps1's list of games, `tools/cps1_games.py`, and its generated table of sets, `cps1/cps_gen.h`, are the source of the entries: `tools/mkupdateall.py` in pico-cps1 writes them into `updateAll.json`. `ganbare.zip` is not in the download database: Ganbare! Marine Kun is installed only from a zip you supply, and is otherwise reported as skipped.

pico-namcos1 plays six games of Namco's System 1 board; updateAll installs the first version of each, MAME's parent set, from the game's own zip: Galaga '88 (World, `galaga88`), Pac-Mania (World, `pacmania`), Splatterhouse (World, SH3, `splatter`), Dragon Spirit (DS3, `dspirit`), Shadowland (YD3, `shadowld`) and Dangerous Seed (Japan, `dangseed`). pico-namcos1's generated table of sets, `namcos1/ns1_gen.h`, is the source of the six entries: `tools/mkupdateall.py` in pico-namcos1 writes them into `updateAll.json`.

pico-system18 plays ten games of Sega's System 18 board; updateAll installs the first version of each: Shadow Dancer (World, `shdancer`) and Hammer Away (Japan, prototype, `hamaway`), parent sets in MAME, and for the others the set with a decrypted program, a clone of the game's parent set: Michael Jackson's Moonwalker (World, `mwalkd`), Alien Storm (World, `astorm3d`), Bloxeed (Japan, `bloxeedd`), Clutch Hitter (US, `cltchitrd`), D. D. Crew (World, `ddcrew2d`), Desert Breaker (World, `desertbrd`), Laser Ghost (World, `lghostd`) and Wally wo Sagase! (Japan, rev. B, `wwallyjd`). A merged zip, such as `mwalk.zip`, which the download database provides, holds all of a game's files; with a split set, have the clone's zip and the parent's in the zip folder together. pico-system18's table of sets, `s18/s18_sets.c`, is the source of the ten entries: `tools/mkupdateall.py` in pico-system18 writes them into `updateAll.json`.

The pico-galagino sets are those of the 59 games it plays: 47 from GalaginoPlus, all of them from its v0.2 on, and from its v1.0 on twelve Konami games by SolverTwins, from Green Beret to Yie Ar Kung-Fu. Its table of sets, `galagino/gal_games.c`, is the source of these entries: `tools/mkupdateall.py` in pico-galagino writes them into `updateAll.json`.

## Game data

| ID | Application | Download | SD card folder |
| --- | --- | --- | --- |
| `doom` | *Doom!* (`doom_tiny`) | `doom1.whx`, the shareware `DOOM1.WAD` as stored in the [pico-doom](https://github.com/PicoPlus-devel/pico-doom) repository, installed as the UF2 image `doom1-whx-bootloader.uf2` for the loader to flash | `/roms/doom` |
| `duke3d` | *Duke Nukem 3D* | `3dduke13.zip`, the shareware version 1.3d, from the [Internet Archive](https://archive.org/details/3dduke13): `DUKE3D.GRP` and `LICENSE.TXT` from the archive `DN3DSW13.SHR` inside it | `/roms/duke3d` |
| `quake2` | *Quake II* | `pico-quake2_demo_sdcard.zip` from the [pico-quake2](https://github.com/PicoPlus-devel/pico-quake2/releases) release: `pak0.pak` and the player models of the Quake II demo, and its licence | `/roms/quake2` |
| `diablo` | *Diablo* (`pico-lutionX`) | `pico-lutionX_sdcard.zip` from the [pico-lutionX](https://github.com/PicoPlus-devel/pico-lutionX/releases) release: the assets of the DevilutionX engine (fonts, interface and level data) and their licences | `/roms/devilutionx` |
| `diablo_spawn` | *Diablo* (`pico-lutionX`) | `spawn.mpq`, the shareware data of Diablo, from the download of the [DevilutionX](https://github.com/diasurgical/devilutionx-assets/releases) project | `/roms/devilutionx` |

These are the shareware and demo releases their publishers made freely available. Each is installed with its licence where it has one, and is downloaded from the address in its entry, not from a database. The Quake II demo is a download of about 35 MB, the Diablo shareware about 25 MB. The `diablo` entry is not game data of a publisher but the assets of the DevilutionX engine, which are under open licences; *Diablo* needs them together with `spawn.mpq`.

The *Doom!* data file is flashed by the loader together with the game; `/roms/doom` is the first place it looks for it. *Doom Full!* (`doom_tiny_full`) needs a registered or Ultimate DOOM WAD instead, which updateAll does not install; see the pico-bootLoader README. Likewise, the full game of *Diablo*, `DIABDAT.MPQ`, is not installed; copied into `/roms/devilutionx` next to the assets, it is used instead of `spawn.mpq`.

## BIOS files

| Application | Files | SD card folder | Download |
| --- | --- | --- | --- |
| Videopac (`picoPacPlus`) | `o2rom.bin`, the Odyssey² BIOS | `/bios` | [RetroPieBIOS](https://github.com/archtaurus/RetroPieBIOS) |
| ColecoVision (`colecojam`) | `COLECO.BIN` | `/coleco` | RetroPieBIOS |
| TI-99/4A (`pico994A`) | `994aROM.bin` and `994aGROM.bin`, the console ROM and GROM | `/bios` | MiSTer BIOS database: cut out of its `boot0.rom` |
| | `994aDISK.bin`, the TI Disk Controller | `/bios` | [retrobios](https://github.com/Abdess/retrobios): the two halves in MAME's `ti99_fdc.zip`, joined |
| | `spchrom.bin`, the vocabulary of the Speech Synthesizer | `/bios` | The [RetroPie BIOS pack](https://archive.org/details/retropiebiosfilesconfiguredforeverysystem_20190904) on the Internet Archive |
| PC Engine CD (`picopcePlus`) | `Super CD-ROM System (Japan) (v3.0).pce` | `/bios` | MiSTer BIOS database |
| NES (`piconesPlus`), for Famicom Disk System games | `fds-bios.rom` | `/bios` | MiSTer BIOS database |
| Genesis (`picogenesisPlus`), for Sega CD discs | `Sega CD 2 (USA) (v2.00).md`, `Mega-CD 2 (Europe) (v2.00).md` and `Mega-CD 2 (Japan) (v2.00C).md` | `/bios` | MiSTer BIOS database |
| Commodore 64 (`picoC64`) | `c64basic.rom`, `c64kernal.rom`, `c64chargen.rom` and `1541.rom` | `/bios` | [zimmers.net](https://www.zimmers.net/anonftp/pub/cbm/firmware/) |
| Commodore 128 (`picoC64`) | `c128basic.rom`, `c128kernal.rom`, `c128chargen.rom`, `c128c64.rom` and `1571.rom` | `/bios` | zimmers.net |
| Neo Geo (`picoNeoGeo`) | `uni-bios.rom`, the Universe BIOS 4.0 | `/bios` | The author's site, [unibios.free.fr](http://unibios.free.fr/): taken out of `uni-bios-40.zip` |
| | `sfix.sfix`, the fix layer ROM of the MVS | `/bios` | MiSTer BIOS database |
| | `sm1.sm1`, the sound program of the MVS | `/bios` | retrobios: MAME's `neogeo` set |
| | `uni-bioscd.rom`, the Universe BIOS CD 3.3, for Neo Geo CD discs | `/bios` | The author's site: taken out of `uni-bioscd-33.zip` |

The MiSTer BIOS database is [BiosDB_MiSTer](https://github.com/ajgowans/BiosDB_MiSTer), the database that the BIOS option of MiSTer's Update All uses; its files are held by the Internet Archive. None of the sources is part of this project, and each file is checked against the size and CRC32 in the configuration before it is written.

The Universe BIOS and its CD version are downloaded from their author's site, the Universe BIOS as MiSTer's Update All does. Their terms of use, on that site and in the `readme.txt` and `readmecd.txt` of the zips, allow them for personal use only, by owners of an original Neo Geo system, and do not allow them to be passed on; only `uni-bios.rom` and `uni-bioscd.rom` are written to the card.

The BIOS files are listed under `bios` in `updateAll.json`, one entry for each download, with an id that starts with `bios_`. Together they form the set `bios`: the Windows program shows them as one row, **BIOS**, and `--core bios` or `-Core bios` selects all of them.

The files are installed under the names the applications look for. The Videopac, PC Engine CD and Genesis emulators recognise a BIOS by its contents rather than by its name, so a BIOS already in `/bios` under another name is used as well. pico-c64 also finds its ROMs in `/roms/C64/bios`, `/bios/c64` and `/roms/bios`; a copy in either of the first two is used before the one in `/bios`.

## Metadata packs

| ID | System | Download | SD card folder |
| --- | --- | --- | --- |
| `metadata_gb` | Game Boy | `GBMetadata.zip` from the [pico-peanutGB](https://github.com/PicoPlus-devel/pico-peanutGB/releases/tag/v1.0) release v1.0, 376 MB, 16,782 files | `/Metadata/GB` |
| `metadata_md` | Genesis / Mega Drive | `GenesisPlusMetadata.zip` from the [pico-genesisPlus](https://github.com/PicoPlus-devel/pico-genesisPlus/releases/tag/v1.0) release v1.0, 74 MB, 7,422 files | `/Metadata/MD` |
| `metadata_nes` | NES | `PicoNesMetadata.zip` from the [pico-infonesPlus](https://github.com/PicoPlus-devel/pico-infonesPlus/releases/tag/v1.0) release v1.0, 94 MB, 7,972 files | `/Metadata/NES` |
| `metadata_o2e` | Videopac | `O2EMetadata.zip` from the [pico-pacPlus](https://github.com/PicoPlus-devel/pico-pacPlus/releases/tag/v1.0) release v1.0, 26 MB, 493 files | `/Metadata/O2E` |
| `metadata_pce` | PC Engine | `PCEMetadata.zip` from the [pico-pcePlus](https://github.com/PicoPlus-devel/pico-pcePlus/releases/tag/v1.0.1) release v1.0.1, 49 MB, 3,198 files | `/Metadata/PCE` |
| `metadata_sms` | Master System and Game Gear | `SMSPlusMetadata.zip` from the [pico-smsplus](https://github.com/PicoPlus-devel/pico-smsplus/releases/tag/v1.0) release v1.0, 118 MB, 5,644 files | `/Metadata/SMS` |
| `metadata_snes` | SNES | `SNESMetadata.zip` from the [pico-snesPlus](https://github.com/PicoPlus-devel/pico-snesPlus/releases/tag/v1.0) release v1.0, 67 MB, 9,958 files | `/Metadata/SNES` |
| `metadata_ngp` | Neo Geo Pocket and Neo Geo Pocket Color | `NGPMetadata.zip` from the [pico-ngpPlus](https://github.com/PicoPlus-devel/pico-ngpPlus/releases/tag/v1.0) release v1.0, 24 MB, 956 files | `/Metadata/NGP` |
| `metadata_neogeo` | Neo Geo and Neo Geo CD | `NeoGeoMetadata.zip` from the [pico-neogeo](https://github.com/PicoPlus-devel/pico-neogeo/releases/tag/v1.0) release v1.0, 13 MB, 1,203 files | `/Metadata`, in `neogeo` and `neogeocd` |

The packs hold the box art and game information that the file browsers of the emulators show when **START** is pressed, and the box art of the screensaver; see the pico-bootLoader README. Each pack is the metadata zip that an emulator attaches to its releases, downloaded from the release that its entry names. The Neo Geo pack is shown by the game list of picoNeoGeo itself: title screens, in-game pictures, box art and the game information; without it, the list shows the titles only.

Pictures picked with pico-neogeo's ngoTool are replaced when the Neo Geo pack is installed, and are left alone after that, until a newer pack is installed. ngoTool's own *Install carousel pictures* keeps them.

A pack is installed as a whole, like the SD-card archive: its files are found in the zip itself, and the pack writes nowhere but in its folder. A zip that holds a file outside that folder, or a name that could lead outside the card, is rejected as a whole. Files with the correct size and CRC32 are left as they are, others are replaced, and files that are not part of the pack, such as box art of your own under another name, are not changed. A download, and a zip of that name already in the zip folder, must have the size and the SHA-256 that the entry gives; a zip in the zip folder that does not is downloaded again. `pack.txt` in the folder of the pack, for example `/Metadata/GB/pack.txt`, names the zip that was installed and its SHA-256, and is written last, once the whole pack was installed. A pack whose `pack.txt` names the zip and the SHA-256 of the configuration is up to date, and is not downloaded again. The zips keep their names from one release of an emulator to the next, so a newer one is told apart by its SHA-256. To install a pack again, delete its `pack.txt`.

The packs are large, so they are installed only when ticked in the Windows program, when the question of the script is answered with yes, or with `--core` or `--all`. `--core metadata` or `-Core metadata` selects all of them.

## Windows program

`updateAll.exe` is a single file of about 300 KB. It needs no installation and no runtime, and runs on Windows 10 and 11. The SD-card archive of pico-bootLoader holds it in the `updateAll` folder, next to `emu`.

1. Start `updateAll.exe`. The SD card is selected for you: the card the program was started from, or else the first removable drive that holds a pico-bootLoader card (an `emu` folder), or else the first removable drive.
2. Under **SD card**, choose another card if needed. Any existing folder can be chosen instead.
3. Under **Zip folder**, choose the folder with the MAME zips you already have, if any. When **Download missing files** is ticked, which it is by default, zips that are not in the folder are downloaded from the configured databases, and game data from its own address; without a zip folder they are downloaded into a temporary folder that is removed afterwards.
4. Tick the sets to install. At every start, **SD card files** and the game data of the ported games are ticked, and the ROM sets, the metadata packs and **BIOS** are not, as the program stores no choices. **SD card files** is the first row, followed by the game data, **BIOS**, the metadata packs and the ROM sets, each group sorted by name. The **Zip** column of a metadata pack gives its size. **Select all** ticks or unticks all sets at once, apart from **SD card files**, and shows a mixed state when only some are ticked. **Select metadata**, **Select arcade** and **Select BIOS** do the same for the metadata packs, the ROM sets and the **BIOS** row. The list is made taller when the screen has room, and takes the extra height when the window is resized. The BIOS files of all emulators are one row, **BIOS**. The row **SD card files** is the SD-card archive. The **Status** column shows which sets are already complete on the card, and for a metadata pack whether the card holds this pack, an older one or none. A line above the list reports a newer SD-card archive, see [SD-card archive](#sd-card-archive).
5. Select **Install**. When BIOS files or ROM sets are ticked, the program first warns that they are copyright of their manufacturers and that holding the rights to them is your responsibility, and asks whether to continue, with **No** as the default. Game data does not lead to this warning. The list of files shows each file that is downloaded or installed, with its own progress bar and its result; a set that is already complete on the card is not listed. The bar at the bottom shows the progress of the whole run. Each set has an equal share of it, so a large download moves it slowly. **Show log** switches between the list and the log, which holds the same report as the scripts. **Dry run** reports what would be downloaded and written without doing it. **Cancel** stops a run: a download in progress is abandoned, and files already written stay on the card.

The program reads the latest configuration from this repository when it starts; until it has, **Install** is unavailable. When it cannot be read, the program uses an `updateAll.json` that is next to it, and its built-in copy otherwise. The line `Configuration:` in the log shows which one is used. Apart from the sets and the SD-card archive on the card, downloaded files in the zip folder and its temporary folder, and a new version of itself, it writes nothing: no settings, no registry entries.

The program is not signed, so Windows may show "Windows protected your PC" the first time it is started. Select **More info**, then **Run anyway**.

### Updating the program

At every start, the program looks for a newer version of itself among the releases of this repository, and asks whether to update when there is one. With **Yes**, it downloads the new version, which the list of files shows and **Cancel** stops. It then replaces itself, starts the new version and closes. Antivirus software can take several seconds over a new program. If anything goes wrong, the program stays as it was and names the release page that the new version can be downloaded from. With **No**, nothing changes; the answer is not stored, so the question returns at the next start.

The program has a version of its own, shown in its title bar. It is separate from the version of the bootloader and changes only when the program changes, so not every release of the bootloader offers an update.

The program does not ask when it cannot write to its own folder, which the log then says, or when the latest configuration or the list of releases cannot be read. To turn this off, remove `program_asset` from `updateAll.json`, together with its `config_url`, see [Latest sets](#latest-sets). Copies from bootloader releases before v0.9 cannot update themselves. The scripts do not update themselves either; the SD-card archive replaces them.

During an update, the running copy is moved aside as `updateAll.exe.old`, and the next start removes it. If a power failure or a removed card leaves no `updateAll.exe` next to that file, rename `updateAll.exe.old` to `updateAll.exe`.

## Scripts

Python 3.6 or later, on Windows, Linux or macOS:

```sh
python3 updateAll.py --sd /media/user/SDCARD                        # download from the databases
python3 updateAll.py --zips ~/mame/roms --sd /media/user/SDCARD     # use zips you already have
```

Windows PowerShell 5.1 or PowerShell 7:

```powershell
.\updateAll.ps1 -Sd E:\
.\updateAll.ps1 -Zips D:\MAME\roms -Sd E:\
```

`--sd` is the root of the SD card. The sets are written below it, for example to `E:\roms\ORUN`. Any existing folder can be given instead of a card, for example `C:\temp\test` to inspect the result first.

Without `--core` or `--all`, the script asks whether to install the BIOS files, the arcade ROM sets, the game data and the metadata packs, one question for each. The default is no for the BIOS files, the ROM sets and the metadata packs, and yes for the game data when the script runs at a terminal. It states first that the ROM sets and BIOS files are copyright of their manufacturers, and that holding the rights to them is your responsibility. The answers are not stored. On a card without an `emu` folder it first asks whether to install the SD-card archive, with yes as the default, or no when the folder holds other files, about which it warns. Without a terminal, every default is no, so a run that nobody attends only installs a newer archive on a card with an `emu` folder; answers on its standard input still count. `--core` and `--all` ask nothing.

If Windows refuses to run the script because it is not signed, start it with `powershell -ExecutionPolicy Bypass -File .\updateAll.ps1 -Zips D:\MAME\roms -Sd E:\`.

| Python | PowerShell | Description |
| --- | --- | --- |
| `--sd DIR` | `-Sd DIR` | Root of the SD card. Required. |
| `--zips DIR` | `-Zips DIR` | Folder with MAME zips you already have. Downloaded zips and game data are kept here as well; it is created if necessary. Without it, they are downloaded into a temporary folder that is removed after the run. Required when nothing is to be downloaded. |
| `--core ID[,ID]` | `-Core ID[,ID]` | Install only these sets, without asking; `bios` stands for all BIOS files, `metadata` for all metadata packs, and `sdcard` for the SD-card archive. Without this or `--all`, the script asks, and installs the archive on a card with an `emu` folder. |
| `--all` | `-All` | Install all configured sets without asking, and the archive on a card with an `emu` folder. |
| `--db SRC[,SRC]` | `-Database SRC[,SRC]` | Download databases to use in addition to those in the configuration: URLs or files. |
| `--no-download` | `-NoDownload` | Use only the files already in the zip folder. |
| `--dry-run` | `-DryRun` | Report what would be downloaded and written without doing it. |
| `--list` | `-List` | List the configured sets and databases. |
| `--config FILE` | `-Config FILE` | Use another configuration file. Default: `updateAll.json` next to the script. When it has a `config_url`, the configuration is read from there, and from this file only if that fails. |

## Behaviour

- The card is checked first. A set that is already complete on the card needs no zip, so nothing is read or downloaded for it.
- Zips are looked up by name in the zip folder, ignoring case. A zip that is not there is downloaded from the first database that lists it. A set whose zip is neither in the folder nor in a database is skipped.
- Game data is looked up in the zip folder under the last part of its address, for example `3dduke13.zip`, and downloaded from that address when it is not there.
- Databases are only read when a zip is needed and missing, so a run on an up-to-date card, or with every zip at hand, needs no network access beyond reading the configuration (see [Latest sets](#latest-sets)) and the list of releases (see [SD-card archive](#sd-card-archive)). A zip that is already in the zip folder is never downloaded again.
- A download is written to a `.part` file and kept only when its size and MD5 match the database and it is a valid zip. Game data has no database entry and need not be a zip; its files are checked against the configuration when they are installed. Failed downloads are retried twice, except after an HTTP 4xx response.
- Only the files listed in the configuration are extracted. They are identified by size and CRC32, as the applications identify them, so merged, split and non-merged sets are all accepted, as are sets whose files carry other names. In a merged set, the files at the root of the zip take precedence over the clone subfolders.
- Game data that is a single file rather than a zip is installed as it is, or, when its entry has `uf2`, as a UF2 image of it. The report then names the conversion, for example `converted doom1.whx to a UF2 image at 0x10200000`, and an image that does not match the configuration is reported as not the expected file. The zips that an entry names under `archives`, such as the self-extracting archive inside the Duke Nukem 3D shareware zip, are searched as well.
- A BIOS file with `offset` or `parts` is built from its download first: a part of a download that is one file, or entries of a zip joined. It is then checked like any other file, and one that does not match the configuration is reported as not the expected file. A part that is not in the zip is reported by name.
- Files are written under the names listed in the configuration. pico-outrun opens its files by name, so for OutRun this is required.
- A file that is already on the card with the correct size and CRC32 is left as it is. Other files on the card are never deleted, and are modified only when they are part of the SD-card archive, see [SD-card archive](#sd-card-archive).
- Every file is verified before it is written. A damaged entry, or a file of the expected name with other contents, is reported and not written.
- The exit status is 0 when every set that was found is complete on the card, and 1 when a set is incomplete, a download or extraction failed, a database could not be read, no set was found at all, or a set requested with `--core` was not found. A dry run counts the sets it would download as found. A configuration that cannot be read from `config_url` does not change the exit status.

## Latest sets

The shipped `updateAll.json` names its own copy in this repository under `config_url`:

```json
"config_url": "https://raw.githubusercontent.com/PicoPlus-devel/pico-bootLoader/main/updateAll/updateAll.json"
```

At every start, updateAll reads the configuration from that address. It replaces the local configuration in full, the sets as well as the databases; its own `config_url` is not followed. The first line of the output, `Sets from:`, shows the address. When the configuration cannot be read there, for example without network access, the local `updateAll.json` is used, or the built-in copy of the Windows program, and `Sets from:` gives the reason.

To use the local configuration only, for example after editing it, remove `config_url` from it or set it to `""`.

## SD-card archive

The `sdcard` key of `updateAll.json` names the SD-card archive of pico-bootLoader:

```json
"sdcard": {
  "name": "SD card files",
  "asset": "pico-bootLoader_sdcard.zip",
  "releases_url": "https://api.github.com/repos/PicoPlus-devel/pico-bootLoader/releases?per_page=10",
  "program_asset": "updateAll-*.exe"
}
```

Only the Windows program reads `program_asset`, see [Updating the program](#updating-the-program). The `*` stands for the version of the program in the name of the release asset, such as `updateAll-v1.1.exe`.

At every start, updateAll reads that list of releases and takes the newest one that holds the archive. Tags of the form `v0.N` and `v0.N.M` count; drafts, prereleases and other tags such as `v0.N-alpha` do not. It compares that release with `/emu/release.txt` on the card. A card without that file counts as older than any release.

| Situation | Message | Archive installed |
| --- | --- | --- |
| Card with an `emu` folder, newer archive | Yes | Yes |
| The same, with the row unticked, `--core` naming other sets, or `--no-download` | Yes | No |
| The same, with **Dry run** or `--dry-run` | Yes | No; the report names what would be done |
| Card already up to date | No | No |
| Card without an `emu` folder | No | In the Windows program, unless its row is unticked. The scripts ask; a run that nobody attends leaves it out, and `--core sdcard` installs it without asking |
| The list of releases cannot be read | The reason, in the log | No; the exit status does not change |

The Windows program shows the message above the list of sets, the scripts as a line of their report:

```text
New archive:  pico-bootLoader_sdcard.zip v0.10 is available (card: v0.9): https://github.com/PicoPlus-devel/pico-bootLoader/releases/tag/v0.10
```

The archive is installed before the sets, and as a set: it is downloaded to the zip folder, or the temporary folder, under a name that holds the tag, for example `pico-bootLoader_sdcard-v0.10.zip`, and its size is checked. Older archives stay in the zip folder until they are removed by hand. Files with the correct size and CRC32 are left as they are. `/boot.txt` is not part of the archive, and files that are not part of it are not changed.

**Installing the archive overwrites files on the card:** a file that the archive also holds is replaced when its size or CRC32 differs. On a card with an `emu` folder, the Windows program therefore asks for confirmation when **Install** is selected, with **No** as the default. On a drive or folder that holds files but no `emu` folder, it warns in the same way that this does not look like a pico-bootLoader card; hidden and system files, and names that start with a dot, do not count, so a new card gets no such warning. It does not ask on a card that is up to date, or with **Dry run**. The scripts ask only on a card without an `emu` folder, see [Scripts](#scripts). On a card with one, their report states it before anything is installed, as does the log of the Windows program:

```text
Warning:      files on the card that the archive also holds are replaced; edited lists in /emu are saved as .bak
```

To leave a card as it is, untick the row, or use `--core` with other sets or `--no-download`.

- An archive that holds a file name that could lead outside the card is rejected as a whole.
- A list in `/emu` that changes, such as `emulators.txt`, is first saved next to it as `emulators.txt.bak`, or `.bak2` and so on if that name is taken by other contents. Edits to these lists must be repeated after an update, as new applications appear in the menu only through the new lists. `versions.txt` and `boot.example.txt` are not saved, and neither are the lists of popular games in `/emu/attract`. Custom artwork under a name that the archive also holds is replaced without a copy.
- `updateAll/updateAll.json` is not replaced when it has no `config_url`, or cannot be read: that is how a card is set to use its own configuration. Other copies are replaced.
- `updateAll.exe` can replace itself when it runs from the card. The copy that was running stays next to it as `updateAll.exe.old` until the next start, and continues the current run.
- `/emu/release.txt` is written last, and only when the whole archive was installed. A run that was cancelled or failed is repeated in full by the next one, which leaves the files that were already written as they are.

updateAll does not flash the board. When an archive of another `v0.N` is installed on a card with an `emu` folder, or the release on such a card is not known, the report ends with a reminder, and the Windows program also says so above the list of sets. A card without an `emu` folder gets no reminder, as it says nothing about the board:

```text
Firmware:     flash the board with the bootloader of v0.10 as well; updateAll cannot do that: https://github.com/PicoPlus-devel/pico-bootLoader/releases/tag/v0.10
```

GitHub allows 60 such requests per hour from one address. A release that is published again under the same tag is not noticed by a card that already has that tag.

To turn this off, remove the `sdcard` key from `updateAll.json`, together with its `config_url`, see [Latest sets](#latest-sets). A custom `BASEDIR` in `/boot.txt` is not followed: the archive unpacks into `/emu`.

## Download databases

A database uses the format of the [MiSTer Downloader](https://github.com/MiSTer-devel/Downloader_MiSTer/blob/main/docs/custom-databases.md), so a database written for MiSTer can be used without changes. It is a JSON file, or a zip that contains one. Only the fields below are read; any others are ignored.

```json
{
  "db_id": "my_arcade_roms",
  "base_files_url": "https://example.org/roms/",
  "files": {
    "games/mame/phoenix.zip": {
      "size": 202758,
      "hash": "<MD5 of the zip>",
      "url": "https://example.org/roms/games/mame/phoenix.zip"
    }
  }
}
```

| Field | Meaning |
| --- | --- |
| `db_id` | Name shown in the output. Optional. |
| `base_files_url` | Prefix for files without a `url`: the download address is this prefix followed by the key in `files`. Optional. |
| `files` | The downloadable files. The key is a path whose last component is the zip name the configuration asks for. A leading `\|`, which MiSTer uses to mark paths for external storage, is ignored. When a database lists the same zip name in several folders, the one in a folder named `mame` is used. |
| `url` | Download address. Required unless `base_files_url` is set. |
| `size` | Size in bytes. Optional, checked when present. |
| `hash` | MD5 of the zip. Optional, checked when present. |

Databases are listed in `updateAll.json` under `databases`, as URLs or as file paths relative to the configuration file, or given on the command line. The shipped configuration lists the ArcadeROMsDB_MiSTer database; an empty list, `"databases": []`, switches downloading of ROM sets off. Game data is still downloaded, unless **Download missing files** is unticked or `--no-download` is given. Since the configuration read from `config_url` replaces the local one, remove `config_url` as well; see [Latest sets](#latest-sets). The Windows program reads an `updateAll.json` placed next to it in preference to its built-in copy, so editing the file in the `updateAll` folder is enough. The format of the list:

```json
{
  "databases": ["https://example.org/arcade_roms_db.json.zip"],
  "cores": [ ... ]
}
```

## Adding a set

Sets are defined in `updateAll.json`; the scripts themselves do not change. Once the file on the `main` branch has the new set, every copy of updateAll from v0.7.2 on reads it at its next start, so no new SD-card archive is needed. Every released copy reads that one file, so a change that older copies cannot read goes into a file with another name, and the next release points `config_url` at it.

Add an entry to `cores`:

```json
{
  "id": "example",
  "name": "Example",
  "set": "MAME example (description)",
  "zips": ["example.zip"],
  "destination": "/roms/arcade/EXAMPLE",
  "files": [
    { "name": "file1.bin", "size": 2048, "crc": "0123abcd" }
  ]
}
```

| Field | Meaning |
| --- | --- |
| `id` | Short name used with `--core` and `-Core`. |
| `name` | Name shown in the output. |
| `set` | Description shown by `--list`. |
| `zips` | Zips to search, in order. For a clone in a split set, list the parent zip as well, since the clone zip does not contain the files it shares with the parent. |
| `destination` | Folder on the SD card, relative to its root. |
| `files` | Every file the application needs: the name it is written under, its size in bytes, and its CRC32 in hexadecimal. The values are those of the application's ROM table, and of `mame -listxml <set>`. |

## Adding game data

Game data that comes from one address is added to `data`, a list next to `cores`. Copies of updateAll older than the list skip it, so they keep working with the same file.

```json
"data": [
  {
    "id": "quake2",
    "name": "Quake II",
    "set": "demo 3.14",
    "url": "https://github.com/PicoPlus-devel/pico-quake2/releases/download/v0.2-alpha/pico-quake2_demo_sdcard.zip",
    "destination": "/roms/quake2",
    "files": [
      { "name": "baseq2/pak0.pak", "size": 49951322, "crc": "cdd535b6" }
    ]
  }
]
```

The fields are those of a set, except:

| Field | Meaning |
| --- | --- |
| `url` | Download address, instead of `zips`. The download is kept in the zip folder under the last part of the address. It may be a zip, or the one file to install. Point it at a fixed release rather than the latest one, so that the sizes and CRC32s below stay correct. |
| `archives` | Optional. Names of zips inside the download to search as well, such as `DN3DSW13.SHR` in the Duke Nukem 3D shareware zip, which is a self-extracting archive. |
| `uf2` | Optional. `{ "address": "0x10200000", "family": "0xe48bff58" }`: the download is one binary file, installed as a UF2 image of it at that flash address with that family ID, as `picotool uf2 convert -t bin -o <address> --family <family>` writes it. The `files` entry gives the name, size and CRC32 of the image. |
| `files` | As for a set, but a name may include subfolders of `destination`, separated with `/`, such as `baseq2/pak0.pak`. |

`tools/updateall_data_entry.py` makes such an entry from the zip it installs, with the size and CRC32 of every file, and puts it into `updateAll.json`, in place of an entry of the same id; its first lines describe its use.

## Adding BIOS files

BIOS files are added to `bios`, a list next to `data`. Copies of updateAll older than the list skip it. Its entries have the fields of game data, see [Adding game data](#adding-game-data), and two more fields of a file build it from the download instead of taking it as it is:

```json
"bios": [
  {
    "id": "bios_ti99",
    "name": "TI-99/4A BIOS",
    "set": "console ROM and GROM, from the MiSTer BIOS database",
    "url": "https://archive.org/download/mister_bios_db/TI-99_4A.zip/boot0.rom",
    "destination": "/bios",
    "files": [
      { "name": "994aROM.bin",  "size": 8192,  "crc": "db8f33e5", "offset": "0x2A000" },
      { "name": "994aGROM.bin", "size": 24576, "crc": "af5c2449", "offset": "0x10000" }
    ]
  }
]
```

| Field | Meaning |
| --- | --- |
| `offset` | Optional, in hexadecimal. The file is the `size` bytes at this offset of the download, which is then taken as one file, not as a zip. |
| `parts` | Optional. Names of entries of the zip, for example `["fdc_dsr.u26", "fdc_dsr.u27"]`: the file is these entries joined in this order. Each is looked up by name, ignoring case, at the root of the zip first and then in its subfolders. |

An entry uses `offset` or `parts`, not both, and neither together with `uf2`. In `cores` and `data` both fields are ignored. The id `bios` is reserved for the set of all BIOS files.

## Adding metadata packs

Metadata packs are added to `packs`, a list next to `data`. Copies of updateAll older than the list skip it.

```json
"packs": [
  {
    "id": "metadata_gb",
    "name": "Game Boy metadata",
    "set": "box art and game information, pico-peanutGB v1.0",
    "url": "https://github.com/PicoPlus-devel/pico-peanutGB/releases/download/v1.0/GBMetadata.zip",
    "size": 394528544,
    "sha256": "2eec89e37280fe353d8ce27ca499f83fb5914a90cc3e03d687fae9210505dfa7",
    "folder": "/Metadata/GB"
  }
]
```

| Field | Meaning |
| --- | --- |
| `id`, `name`, `set` | As for a set. The id `metadata` is reserved for the set of all packs. |
| `url` | Where the zip is downloaded from. The last part of the URL is the name of the zip in the zip folder and in `pack.txt`. |
| `size` | The size of the zip in bytes, which a download must have. |
| `sha256` | The SHA-256 of the zip, which a download must have, and which `pack.txt` records. |
| `folder` | The folder on the card that the pack writes into. The zip holds the files under that path, for example `Metadata/GB/Images/...`. |

The entries are not written by hand. `tools/metadata_packs.py` takes, for each emulator, the newest release that holds its metadata zip, and writes the URL of the zip in that release, its size and the SHA-256 that GitHub gives for it into the list:

```sh
python3 tools/metadata_packs.py --config updateAll/updateAll.json
python3 tools/metadata_packs.py --config updateAll/updateAll.json --only NEOGEO
python3 tools/metadata_packs.py --check <folder with the zips>
```

An entry names one release, so a newer metadata zip reaches updateAll only when the script is run again after that release. With `--only`, the entries of the other emulators stay as they are. `--check` compares the zips in a folder, such as the upload folder of the build server, with the releases, and checks that every file of a zip lies in its folder on the card, with a name that updateAll accepts.

## Building the Windows program

`updateAll.exe` is built on Linux with mingw-w64 (`apt install mingw-w64`). `updateAll.json` is built in, so it is rebuilt after a set is added:

```sh
win/build.sh                              # -> win/build/updateAll.exe
```

`build_emulators.sh -z` builds it before it packs the SD-card archive.

The version of the program is in `win/VERSION`. It does not depend on the tags or the state of the repository, so every build reports it, and nothing raises it by itself. Raise it with every change to the program: a release stops when the program changed and the version did not, see [RELEASING.md](../RELEASING.md). For a test, `UA_VERSION=v0.9 win/build.sh` builds a copy with another version. A copy with anything other than `vN.M` or `vN.M.P` as its version, such as `UA_VERSION=dev`, never asks to update itself.

`win/ua_core.c` is a port of `updateAll.py`. `win/hosttest/` builds it for Linux with AddressSanitizer and checks that both give the same output, exit status and files on the card, for local zips as well as for downloads from a local HTTP server:

```sh
win/hosttest/build.sh && win/hosttest/compare.py
```

A change to how one implementation behaves is made in all three. The icon is drawn by `win/make_icon.py`, which writes `win/updateAll.ico`.
