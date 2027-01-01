#!/usr/bin/env bash
# Clone + build the bootloader-targeted emulators for one hwconfig (or, with
# -c all, every supported hwconfig) and drop the resulting UF2s into
# emu/<hwconfig>/<prog_name>.uf2.
#
# By default every emulator repo is built from its LATEST RELEASE TAG, with that
# tag stamped into pico_shared/menu.h SWVERSION so the emulator reports a version
# instead of a build date. A tag whose GitHub release is marked as a pre-release
# is skipped (see latest_tag_of). This is the mode the release bundle is cut
# from; add -z to also pack the SD-card zip.
#
# A repo that changed only for the loader carries a bootloader-only tag,
# <release tag>_bl (v0.56.1_bl): tagged, never released, and kept from starting
# its release workflow by a "!v*_bl" tag filter. latest_tag_of sorts it just
# above its release tag and below any later release, a patch release included
# (v0.3 < v0.3_bl < v0.3.1), so the newest tag is the _bl one until the next
# release.
#
# Every submodule, pico_shared included, stays at the commit the tag (or, with -m,
# the default branch) pins, so the archive holds exactly the code each repo
# released. A fix in pico_shared therefore reaches the archive only through a new
# tag of each emulator. Up to v0.14 pico_shared was moved to its main instead.
# emu/versions.txt records the commit each emulator was built against. A pin that
# cannot work with this loader fails the emulator: one older than SHARED_MIN, or
# one with another flash map (see check_shared_pin).
#
# -B instead asks interactively for a branch to use for the emulator repos, and
# whether to move pico_shared to a branch as well; -m non-interactively builds each
# repo's default branch (main or master, resolved per repo from the remote HEAD).
# Neither stamps a version.
set -euo pipefail

JOBS=2
TAG_MODE=1
BRANCH_MODE=0
MAIN_MODE=0
PACK_ZIP=0
RELEASE_TAG=""
HWCONFIG_ARG=""
usage() {
    cat <<EOF
Usage: $0 [-c N|all] [-j N] [-B|-m] [-z [-r TAG]] [-h]
  -c N   build for HW_CONFIG N non-interactively (skip the picker).
  -c all build for every supported HW_CONFIG, unattended. PIO-USB configs are
         skipped automatically when PICO_PIO_USB_PATH is unset/unusable.
  -j N   build up to N emulators in parallel (default: $JOBS). Each build
         is capped to nproc/N processors so total load stays near nproc.
         With -j 1, output streams live; with -j >1, per-emulator logs are
         written to a temp dir.
  -B     ask interactively for the branch to build for the emulator repos,
         instead of using each repo's latest release tag, and for the
         pico_shared to use: the one each repo pins (default) or a branch.
  -m     non-interactively build each repo's default branch (main or master,
         whichever its remote HEAD points at), skipping the branch picker.
  -z     after building, write emu/versions.txt, build updateAll.exe, download
         ld2pico.exe and ngoTool.exe from the pico-dragonslair and pico-neogeo
         releases that were built (for a bootloader-only <tag>_bl, the release
         it is based on), and pack the SD-card archive
         releases/pico-bootLoader_sdcard.zip (updateAll.exe needs mingw-w64, the
         downloads curl). Requires -c all (a zip built from one hwconfig would be
         missing every other board) and the default tag mode (a release bundle
         must be built from tags).
  -r TAG with -z: the release this archive is for, such as v0.9 or v0.9.1. It is
         recorded in the archive as emu/release.txt, so that updateAll does not
         download the archive again on a card unpacked by hand.
  -h     this help

Default (no -B/-m): each emulator repo's latest release tag, or the
bootloader-only <tag>_bl above it. In every mode pico_shared stays at the commit
each repo pins, unless a branch of it is chosen with -B.
EOF
}
while getopts "c:j:Btmzr:h" opt; do
    case "$opt" in
        c) HWCONFIG_ARG="$OPTARG" ;;
        j) JOBS="$OPTARG" ;;
        B) BRANCH_MODE=1; TAG_MODE=0 ;;
        m) MAIN_MODE=1; TAG_MODE=0 ;;
        t) TAG_MODE=1 ;;   # accepted for compatibility: tag mode is now the default
        z) PACK_ZIP=1 ;;
        r) RELEASE_TAG="$OPTARG" ;;
        h) usage; exit 0 ;;
        *) usage >&2; exit 1 ;;
    esac
done
[[ "$JOBS" =~ ^[0-9]+$ ]] && (( JOBS >= 1 )) || { echo "ERROR: -j must be a positive integer" >&2; exit 1; }
(( BRANCH_MODE && MAIN_MODE )) && { echo "ERROR: -B and -m are mutually exclusive" >&2; exit 1; }
if (( PACK_ZIP )); then
    (( TAG_MODE )) || { echo "ERROR: -z requires the default tag mode (not -B/-m): a release bundle must be built from release tags" >&2; exit 1; }
    [ "$HWCONFIG_ARG" = "all" ] || { echo "ERROR: -z requires -c all: a zip built from a single hwconfig would be missing every other board" >&2; exit 1; }
    [ -n "$RELEASE_TAG" ] || echo "WARN: no -r TAG: updateAll will download this archive again on a card unpacked by hand" >&2
fi
if [ -n "$RELEASE_TAG" ]; then
    (( PACK_ZIP )) || { echo "ERROR: -r only applies with -z" >&2; exit 1; }
    # The form updateAll accepts: a dry run such as v0.9-alpha is not a release to it.
    [[ "$RELEASE_TAG" =~ ^v[0-9]{1,9}(\.[0-9]{1,9}){1,2}$ ]] || { echo "ERROR: -r needs a tag such as v0.9 or v0.9.1, not '$RELEASE_TAG'" >&2; exit 1; }
fi

cd "$(dirname "$0")"
LOADER_DIR="$(pwd)"
# Now rather than after hours of building: the release workflow stops on this too.
if [ -n "$RELEASE_TAG" ]; then
    python3 "$LOADER_DIR/.github/scripts/updateall_version.py" "$RELEASE_TAG" || exit 1
fi
# Keep the clone+build tree OUTSIDE this repo so it doesn't pollute git status.
BUILD_DIR="$(dirname "$LOADER_DIR")/emu-build"
# Default GitHub owner: every REPO_OF entry without an owner of its own, and
# pico_shared, live here.
GITHUB_OWNER="PicoPlus-devel"
# The oldest pico_shared an emulator may pin: the first whose BootPartition.cmake
# supports the linker scripts of Pico SDK 2.3.
SHARED_MIN="7c9508a"

NPROC=$(nproc)
PER_PROC=$(( NPROC / JOBS ))
(( PER_PROC < 1 )) && PER_PROC=1

# prog_name -> GitHub repo. A bare name is a repo under $GITHUB_OWNER; a repo
# hosted by someone else is written owner/repo. Source of truth: workflow file.
declare -A REPO_OF=(
    [piconesPlus]=pico-infonesPlus
    [picogenesisPlus]=pico-genesisPlus
    [picopcePlus]=pico-pcePlus
    [PicoPeanutGB]=pico-peanutGB
    [picoNGPPlus]=pico-ngpPlus
    [picosmsPlus]=pico-smsplus
    [picoPacPlus]=pico-pacPlus
    [picosnesPlus]=pico-snesPlus
    [pico994A]=pico-994A
    [picoC64]=pico-c64
    [picoOutRun]=pico-outrun
    [picoPhoenix]=pico-phoenix
    [picoMoonCresta]=pico-mooncresta
    [picoGalagino]=pico-galagino
    [picoDragonsLair]=pico-dragonslair
    [pico1943]=pico-1943
    [picoSalamander]=pico-salamander
    [picoDDragon]=pico-ddragon
    [picoContra]=pico-contra
    [picoRastan]=pico-rastan
    [picoTMNT]=pico-tmnt
    [picoSystem16]=pico-system16
    [picoRoboCop]=pico-robocop
    [picoRoboCop2]=pico-robocop2
    [picoBubbleBobble]=pico-bublbobl
    [picoToaplan]=pico-toaplan
    [picoCPS1]=pico-cps1
    [picoNamcoS1]=pico-namcos1
    [picoNeoGeo]=pico-neogeo
    [picoSystem18]=pico-system18
    [doom_tiny]=pico-doom
    [doom_tiny_full]=pico-doom
    [duke3d_game]=pico-duke3D
    [pico-quake2]=pico-quake2
    [pico-lutionX]=pico-lutionX
    [colecojam]=cogliano/Adafruit_ColecoJam
    [picoNESmite]=vmilea/nesmite
)

# Clone URL of a prog_name's repo, with the owner defaulting to $GITHUB_OWNER.
repo_url() {
    local r="${REPO_OF[$1]}"
    [[ "$r" == */* ]] || r="$GITHUB_OWNER/$r"
    echo "https://github.com/$r.git"
}
# The repo's bare name, without any owner: what its clone directory is called.
repo_name() { echo "${REPO_OF[$1]##*/}"; }

# --- Script-built apps -------------------------------------------------------
# The native ports (Doom!, Duke Nukem 3D, Quake II) and the ColecoVision emulator
# (Adafruit_ColecoJam) are special cases. Unlike the emulators above they target
# only a handful of specific boards, carry no pico_shared (so there is no
# SWVERSION to stamp), and use a per-board build script instead of bld.sh. They
# are built by _build_scripted(); membership in the family is exactly "has a
# SCRIPTED_BRANCH entry".
#
# pico-doom ships two variants from the same repo and from the same *ref*: since
# full-version was merged, main carries the -build-forbootloader.sh and
# -build-full-forbootloader.sh families for every board it supports.
#   doom_tiny       shareware, WHX baked into flash as a companion DATA UF2
#                   (the emulators.txt aux_uf2 column), at the same address on
#                   every board. It is installed next to the app, where the
#                   loader falls back to; the SD-card archive leaves it out, as
#                   updateAll makes the same file in /roms/doom/ from doom1.whx
#   doom_tiny_full  registered/Ultimate DOOM; nothing extra in flash — at boot
#                   the game copies /roms/doom/doom.whd from the SD card into
#                   PSRAM, so the board must have PSRAM
#
# pico-duke3D ships one, duke3d_game. It keeps nothing in flash at all:
# DUKE3D.GRP streams from /roms/duke3d on the SD card and savegames sit next to
# it, so there is no companion data image. It needs PSRAM on every board.
#
# Every variant gets its own clone directory, even when two share a repo. Not to
# avoid branch thrashing (the Doom pair share a ref now) but because with -j >1
# both build at once, and one shared checkout would have two jobs fetching and
# checking it out concurrently. That is cheap: neither repo vendors the SDK,
# pico-extras or Pico-PIO-USB as submodules — they come from the environment —
# so a clone is small, and is reused across boards within a run.
#
# pico-quake2 ships one, pico-quake2, for boards 2, 8, 13, 15, 17, 18 and 19. Like Duke it keeps
# no companion image: the paks stay in /roms/quake2 on the SD card, and the game
# copies each level's assets into a flash cache above its own image at run time.
# It needs PSRAM and 16 MB of flash (on boards 2, 13 and 15 a Pimoroni Pico Plus 2),
# and Pico-PIO-USB on every board. Its CMake target
# is quake2, so the UF2 it produces is quake2.uf2, not <prog>.uf2.
#
# pico-lutionX (Diablo, on the DevilutionX engine) ships one, pico-lutionX, for
# boards 2, 8, 13, 15, 17, 18 and 19, built like pico-quake2: no companion image, the game data in
# /roms/devilutionx on the SD card, and a flash cache of level graphics above its
# own image. It needs PSRAM and 16 MB of flash. Its CMake stops without
# Pico-PIO-USB on every board, although on boards 2, 13, 15 and 17 it uses the native USB
# port.
# Its CMake target is pico_lutionx, so the UF2 it produces is pico_lutionx.uf2.
#
# Adafruit_ColecoJam ships one, colecojam, for the Fruit Jam only. It is hosted
# outside $GITHUB_OWNER and its tags carry no "v" prefix (1.3), which
# latest_tag_of handles as is. Its build script fetches FatFs, Pico-PIO-USB,
# pico_hdmi and tusb_xinput into third_party/ itself (tools/fetch_deps.sh), so it
# needs network access, and it writes colecojam.uf2 to the root of its build
# tree rather than to a subdirectory.
#
# NESmite ships one, picoNESmite, for the boards in NESMITE_BUILD_OF below. It is
# hosted outside $GITHUB_OWNER as well, and has no per-board build scripts: a board
# is a named build of its one CMake project, so _build_scripted runs CMake itself
# (see _build_nesmite). It vendors its libraries and needs neither
# PICO_PIO_USB_PATH nor PICO_EXTRAS_PATH.

# The branch to build when the repo has no release tag yet. Once the repo is
# tagged, tag mode picks the tag up automatically (see resolve_refs) and this is
# only the fallback.
declare -A SCRIPTED_BRANCH=(
    [doom_tiny]=main
    [doom_tiny_full]=main
    [duke3d_game]=main
    [pico-quake2]=main
    [pico-lutionX]=main
    [colecojam]=main
    [picoNESmite]=main
)
declare -A SCRIPTED_CLONE_OF=(
    [doom_tiny]=pico-doom
    [doom_tiny_full]=pico-doom-full
    [duke3d_game]=pico-duke3D
    [pico-quake2]=pico-quake2
    [pico-lutionX]=pico-lutionX
    [colecojam]=Adafruit_ColecoJam
    [picoNESmite]=nesmite
)
# The git ref each variant is actually cloned at — a tag when one exists, else
# the SCRIPTED_BRANCH above. Filled in by resolve_refs; REF_OF keeps the display
# and manifest form, which for a branch build carries the sha too.
declare -A SCRIPTED_CLONE_REF=()
# Per-variant build script and build tree, as printf formats over the board tag.
# picoNESmite has no build script: its CMake build is run by _build_nesmite.
declare -A SCRIPTED_SCRIPT_FMT=(
    [doom_tiny]="%s-build-forbootloader.sh"
    [doom_tiny_full]="%s-build-full-forbootloader.sh"
    [duke3d_game]="%s-build-forbootloader.sh"
    [pico-quake2]="%s-build-forbootloader.sh"
    [pico-lutionX]="%s-build-forbootloader.sh"
    [colecojam]="%s-build-forbootloader.sh"
)
declare -A SCRIPTED_BUILD_FMT=(
    [doom_tiny]="build_bl_%s"
    [doom_tiny_full]="build_bl_full_%s"
    [duke3d_game]="build_bl_%s"
    [pico-quake2]="build_bl_%s"
    [pico-lutionX]="build_bl_%s"
    [colecojam]="build_bl_%s"
    [picoNESmite]="build_bl_%s"
)
# Where under the build tree the produced UF2s land. pico-doom puts them in
# src/; pico-duke3D, pico-quake2 and pico-lutionX one level deeper, in
# src/pico/; Adafruit_ColecoJam in the build tree itself.
declare -A SCRIPTED_OUT_SUBDIR=(
    [doom_tiny]="src"
    [doom_tiny_full]="src"
    [duke3d_game]="src/pico"
    [pico-quake2]="src/pico"
    [pico-lutionX]="src/pico"
    [colecojam]="."
    [picoNESmite]="."
)
# The app UF2's file name in that directory, for a variant whose CMake target is
# not named after its program name. Any variant not listed produces <prog>.uf2.
# It is installed as emu/<hw>/<prog>.uf2 either way.
declare -A SCRIPTED_UF2_OF=(
    [pico-quake2]="quake2.uf2"
    [pico-lutionX]="pico_lutionx.uf2"
    [picoNESmite]="mite.uf2"
)
# Companion DATA-family UF2 the variant must produce (emulators.txt aux_uf2
# column), or "" when it needs none. Every per-board build script that emits one
# emits it under exactly this name.
declare -A SCRIPTED_AUX_OF=(
    [doom_tiny]="doom1-whx-bootloader.uf2"
    [doom_tiny_full]=""
    [duke3d_game]=""
    [pico-quake2]=""
    [pico-lutionX]=""
    [colecojam]=""
    [picoNESmite]=""
)
# 1 for a variant whose build resolves its toolchain through pico-extras.
# pico-doom does (via its pico-env.sh); pico-duke3D, pico-quake2, pico-lutionX
# and Adafruit_ColecoJam do not, so they must still build when PICO_EXTRAS_PATH
# is unset.
declare -A SCRIPTED_NEEDS_EXTRAS=(
    [doom_tiny]=1
    [doom_tiny_full]=1
    [duke3d_game]=0
    [pico-quake2]=0
    [pico-lutionX]=0
    [colecojam]=0
    [picoNESmite]=0
)
# 1 for a variant that needs PICO_PIO_USB_PATH on every board it builds for,
# including boards outside PIOUSB_CONFIGS. pico-quake2 drives USB host over PIO
# on HW_CONFIG 2 as well, and its CMake stops without Pico-PIO-USB; pico-lutionX's
# CMake stops without it on every board too.
declare -A SCRIPTED_NEEDS_PIOUSB=(
    [pico-quake2]=1
    [pico-lutionX]=1
)
# HW_CONFIG -> board "tag" naming the per-board build script and build tree.
# Shared across the family: the tag is the board's canonical short name and every
# repo uses the same spelling. Each tag <T> implies, for a variant with script
# format <SF>, build format <BF>, output subdir <SD> and program name <P>:
#                   build script   printf <SF> <T>
#                   build output    printf <BF> <T>/<SD>/<P>.uf2   (app; or
#                                   SCRIPTED_UF2_OF[<P>] instead of <P>.uf2)
#                   aux produced    printf <BF> <T>/<SD>/${SCRIPTED_AUX_OF[<P>]}
declare -A BOARD_TAG=(
    [2]=adafruitdvisd    # Adafruit DVI + MicroSD breakouts
    [5]=metrorp2350      # Adafruit Metro RP2350
    [6]=rp2350zero       # Waveshare RP2350-Zero with custom PCB
    [7]=pizero           # Waveshare RP2350-PiZero
    [8]=fruitjam         # Adafruit Fruit Jam
    [9]=rp2350usba       # Waveshare RP2350-USB-A
    [13]=murmulatorm2    # Murmulator M2
    [14]=featherrp2350   # Adafruit Feather RP2350 + TLV320DAC3100
    [15]=olimexpicopc    # Olimex RP2040-PICO-PC + Pico 2
    [17]=picocomputer3   # Pico Computer 3 (PC3)
    [18]=pizeroliupcb    # Waveshare RP2350-PiZero on Liu Szuping's PCB
    [19]=fruitjamtd      # Adafruit Fruit Jam with the Touch Deck 2.8" LCD
    [20]=picopocket      # PicoPocket / PicoPocket Royale handhelds with a Pico 2
)
# The HW_CONFIGs each variant has a build script for (picoNESmite: a named
# build); any other config is skipped cleanly. Every entry must have a BOARD_TAG.
declare -A SCRIPTED_HWCONFIGS=(
    [doom_tiny]="2 8 13 14 15 17 18 19 20"
    [doom_tiny_full]="2 8 13 14 15 17 18 19"
    [duke3d_game]="2 8 13 15 17 18 19"
    [pico-quake2]="2 8 13 15 17 18 19"
    [pico-lutionX]="2 8 13 15 17 18 19"
    [colecojam]="8"
    [picoNESmite]="2 5 6 7 8 9 13 14 15 17 18"
)
# HW_CONFIG -> NESmite's name for the build of that board. The same table as in
# NESmite's own scripts/build_for_pico_bootloader.sh, which is not used because it
# takes the Pico SDK from ~/.pico-sdk only. The word piousb is in the name of the
# boards whose USB port for controllers is a PIO-USB one.
declare -A NESMITE_BUILD_OF=(
    [2]=picoplus_pico2_hdmi
    [5]=picoplus_adafruit_metro_rp2350_hdmi
    [6]=picoplus_picones_mini_rp2350_hdmi
    [7]=picoplus_waveshare_rp2350_pizero_hdmi_piousb
    [8]=picoplus_adafruit_fruit_jam_hdmi_piousb
    [9]=picoplus_picones_micro_hdmi_piousb
    [13]=picoplus_murmulator_m2_hdmi
    [14]=picoplus_adafruit_feather_rp2350_hdmi_piousb
    [15]=picoplus_olimex_pico_pc_hdmi
    [17]=picoplus_pico_computer_3_hdmi
    [18]=picoplus_waveshare_rp2350_pizero_liu_pcb_hdmi_piousb
)

# Supported RP2350-ARM hwconfigs + descriptors from pico_shared/bld.sh case
# statement. Configs 1, 2, 6, 11 are not Pico-2-only at the board level, but
# we always pass -2 to bld.sh so they build for RP2350.
HWCONFIGS=(1 2 5 6 7 8 9 13 14 15 17 18 19 20)
declare -A HW_DESC=(
    [1]="Pimoroni Pico DV Demo Base"
    [2]="Adafruit DVI + MicroSD breakouts / custom PCB"
    [5]="Adafruit Metro RP2350"
    [6]="WaveShare RP2350-Zero with custom PCB"
    [7]="WaveShare RP2350-PiZero (PIO USB)"
    [8]="Adafruit Fruit Jam (PIO USB)"
    [9]="WaveShare RP2350-USBA (PIO USB)"
    [13]="Murmulator M2"
    [14]="Adafruit Feather RP2350 + TLV320DAC3100 (PIO USB)"
    [15]="Olimex RP2040-PICO-PC + Pico 2"
    [17]="Pico Computer 3 (PC3)"
    [18]="WaveShare RP2350-PiZero on Liu Szuping's PCB (PIO USB)"
    [19]="Adafruit Fruit Jam with the Touch Deck 2.8\" LCD (PIO USB)"
    [20]="PicoPocket and PicoPocket Royale handhelds (ST7789 LCD)"
)
# Hwconfigs that imply PIO USB (mirrors pico_shared/bld.sh).
PIOUSB_CONFIGS=(7 8 9 14 18 19)

# prog_name -> space-separated HW_CONFIGs it must NOT be built for.
#
# picosnesPlus supports only the seven HSTX boards (2, 8, 13, 14, 15, 17, 18) and the
# Fruit Jam with the Touch Deck (19), which keeps the HSTX framebuffer API on its LCD: it
# needs 8 MB of PSRAM and a framebuffer, so on the others the link fails outright —
# SCRATCH_X overflows and pico_shared's !HSTX screensaver asset
# (DefaultSS160_444, see pico_shared/DefaultSS.h) is never linked in. Listing
# them here turns four noisy FAILs into clean SKIPs and keeps an unsupported
# binary off the card.
#
# picoOutRun is restricted to the same eight boards, for its own reasons: the
# engine's buffers come out of PSRAM through Frens::f_malloc, and HSTX is
# required because the bit-banged PicoDVI path ties the system clock to the
# pixel clock (capped at 324 MHz, where the engine is too slow) and puts the
# sound chain back on core0. See pico-outrun/buildAll.sh.
#
# picoSalamander is restricted to the same eight boards and the PicoPocket handhelds (20)
# because it runs at a fixed 384 MHz, which the PicoDVI path cannot; the LCDs of 19 and 20
# can. PSRAM is optional: without it the machine's data is copied into flash. Its CMake stops
# on a board without HSTX or an LCD. See pico-salamander/buildAll.sh.
#
# picoDDragon, picoContra, picoRastan, picoTMNT, picoSystem16, picoRoboCop,
# picoBubbleBobble and picoToaplan are restricted to the same nine boards for the same
# reason (a fixed 384 MHz). PSRAM is optional for them too: without it a game is copied into
# flash, and a game too large for the board's flash is not offered. picoRoboCop2, picoCPS1
# and picoNamcoS1 run at the same clock on the same eight boards, without 20: CPS1 and
# Namco System 1 need PSRAM, RoboCop 2 needs PSRAM or 16 MB of flash. See their buildAll.sh.
#
# picoNeoGeo runs at the same fixed 384 MHz and needs PSRAM; the loader hides it
# without. Its releases have no build for the Feather (14), so that one is excluded too.
# See pico-neogeo/buildAll.sh.
#
# picoSystem18 runs at the same fixed 384 MHz and needs PSRAM; the loader hides it without.
# It is the only one of these built for the Metro RP2350 (5), which can have a PSRAM chip;
# it has not been tested there. See pico-system18/buildAll.sh.
#
# The PicoPocket handhelds (20) have no PSRAM, 4 MB of flash and only their own eight
# buttons. They get the emulators that read those buttons (NES, Genesis, PC Engine, Game Boy,
# SMS/GG, Neo Geo Pocket, Videopac, TI-99/4A and C64) and the arcade games that run without
# PSRAM and read them too: Phoenix, Moon Cresta, Galagino, Dragon's Lair, 1943, Salamander,
# Double Dragon, Contra, Rastan, TMNT, System 16, RoboCop, Bubble Bobble and Toaplan, and of the native
# ports the shareware Doom (doom_tiny, SCRIPTED_HWCONFIGS below): its WHX ends below the 4 MB
# mark. Every other application excludes 20: the SNES emulator, OutRun, CPS1, Namco System 1,
# Neo Geo, System 18 and the full Doom need PSRAM, RoboCop 2 needs PSRAM or 16 MB of flash,
# and Duke Nukem 3D, Quake II and lutionX have no build for the handhelds.
declare -A EXCLUDE_HWCONFIGS=(
    [picogenesisPlus]="7"
    [picosnesPlus]="1 5 6 7 9 20"
    [picoOutRun]="1 5 6 7 9 20"
    [picoSalamander]="1 5 6 7 9"
    [picoDDragon]="1 5 6 7 9"
    [picoContra]="1 5 6 7 9"
    [picoRastan]="1 5 6 7 9"
    [picoTMNT]="1 5 6 7 9"
    [picoSystem16]="1 5 6 7 9"
    [picoRoboCop]="1 5 6 7 9"
    [picoRoboCop2]="1 5 6 7 9 20"
    [picoBubbleBobble]="1 5 6 7 9"
    [picoToaplan]="1 5 6 7 9"
    [picoCPS1]="1 5 6 7 9 20"
    [picoNamcoS1]="1 5 6 7 9 20"
    [picoNeoGeo]="1 5 6 7 9 14 20"
    [picoSystem18]="1 6 7 9 20"
)

die()  { echo "ERROR: $*" >&2; exit 1; }
warn() { echo "WARN:  $*" >&2; }
info() { echo "==> $*"; }
step() { echo "    -> $*"; }
hr()   { echo "=============================================================="; }

# Resolve a remote's default branch — the ref its HEAD points at (e.g. "main"
# or "master"). Prints the bare branch name, or nothing if it can't be found.
# Used by -m so repos that call their default branch "master" still build.
default_branch_of() {
    local url="$1"
    git ls-remote --symref "$url" HEAD 2>/dev/null \
        | awk '$1 == "ref:" { sub(/^refs\/heads\//, "", $2); print $2; exit }'
}

# Resolve a remote's newest release tag — the same selection the release
# workflow makes. Prints the bare tag name, or nothing when the repo has no tags
# or cannot be reached. Captures first instead of piping into head: under
# `set -o pipefail` a large tag list would give git SIGPIPE and fail the caller.
#
# A tag whose GitHub release is marked as a pre-release is passed over — a beta
# such as Adafruit_ColecoJam's 2.0b1, or a v*.*-alpha dry run — so a bundle
# ships releases only. git cannot tell, so this asks the GitHub API through gh;
# without gh, or when the API cannot be reached, every tag is a candidate.
# A bootloader-only <tag>_bl has no release at all, so it is never skipped.
#
# The tags are sorted here, not by git: git's version order puts v0.3_bl above
# v0.3.1 ('_' sorts after '.'), which would build the _bl tag instead of the
# patch release that followed it. The sort key spells <tag>_bl as <tag>.0.1, which
# sits just above <tag> and below <tag>.1 and every later release.
latest_tag_of() {
    local url="$1" out slug pre="" tag
    out=$(git ls-remote --tags --refs "$url" 2>/dev/null) || return 0
    out=$(sed -n 's#.*refs/tags/##p' <<<"$out" \
            | awk '{ k = $0; if (sub(/_bl$/, "", k)) k = k ".0.1"; print k "\t" $0 }' \
            | sort -t "$(printf '\t')" -k1,1Vr | cut -f2)
    slug="${url#https://github.com/}"
    slug="${slug%.git}"
    if command -v gh >/dev/null 2>&1; then
        pre=$(gh api "repos/$slug/releases?per_page=100" \
                --jq '.[] | select(.prerelease) | .tag_name' 2>/dev/null) || {
            pre=""
            warn "$slug: could not ask GitHub which tags are pre-releases — every tag is a candidate"
        }
    fi
    while IFS= read -r tag; do
        tag="${tag##*refs/tags/}"
        [ -n "$tag" ] || continue
        if grep -qxF -- "$tag" <<<"$pre"; then
            echo "    -> $slug: $tag is a pre-release, skipped" >&2
            continue
        fi
        echo "$tag"
        return 0
    done <<<"$out"
}

# Stamp a version into the emulator's OWN pico_shared/menu.h, exactly as each
# emulator repo's release workflow does, so the built UF2 reports that version
# instead of falling back to the build date (see pico_shared/menu.cpp
# getVersionString(), which special-cases the "VX.X" placeholder).
#
# Must be called with the cwd inside the emulator's clone. Anchored on the
# #define rather than on the "VX.X" placeholder text, so it stays idempotent and
# keeps working if the placeholder is ever renamed. Repos without pico_shared
# (pico-doom) are a no-op.
#
# Deliberately NOT touching pico_set_program_version() in the emulator's
# CMakeLists.txt: the bootloader reads only the program *name* from binary_info,
# never a version, and the emulator repos don't spell that call uniformly.
stamp_swversion() {
    local ver="$1"
    [ -f pico_shared/menu.h ] || return 0
    sed -i -E "s|^#define[[:space:]]+SWVERSION[[:space:]]+\".*\"|#define SWVERSION \"${ver}\"|" pico_shared/menu.h
    step "stamped $(grep -m1 SWVERSION pico_shared/menu.h)"
}

human_size() {
    local bytes="$1"
    if (( bytes >= 1024*1024 )); then
        printf "%.1f MiB" "$(echo "$bytes 1048576" | awk '{print $1/$2}')"
    elif (( bytes >= 1024 )); then
        printf "%.1f KiB" "$(echo "$bytes 1024" | awk '{print $1/$2}')"
    else
        printf "%d B" "$bytes"
    fi
}

human_time() {
    local s="$1"
    if (( s >= 60 )); then
        printf "%dm%02ds" "$((s/60))" "$((s%60))"
    else
        printf "%ds" "$s"
    fi
}

# --- Pre-flight ---------------------------------------------------------------
info "Environment check"
command -v git >/dev/null 2>&1 || die "git not found in PATH"
step "git           : $(git --version | head -1)"
[ -n "${PICO_SDK_PATH:-}" ] || die "PICO_SDK_PATH is not set"
[ -d "$PICO_SDK_PATH" ]     || die "PICO_SDK_PATH ($PICO_SDK_PATH) is not a directory"
step "PICO_SDK_PATH : $PICO_SDK_PATH"
step "PICO_PIO_USB  : ${PICO_PIO_USB_PATH:-(unset)}"
step "PICO_EXTRAS   : ${PICO_EXTRAS_PATH:-(unset)}  (pico-doom only)"
[ -f "$LOADER_DIR/emu/emulators.txt" ] || die "emu/emulators.txt not found (run from pico-bootLoader root)"
step "loader dir    : $LOADER_DIR"
step "build tree    : $BUILD_DIR  (kept outside the repo)"
step "host cores    : $NPROC"

# --- Load prog_names from emulators.txt --------------------------------------
PROG_NAMES=()
# The `|| [ -n "$prog" ]` keeps the final line even when emulators.txt has no
# trailing newline (otherwise read returns 1 and the body is skipped).
while IFS=';' read -r prog _rest || [ -n "${prog:-}" ]; do
    [ -z "${prog:-}" ] && continue
    [[ "$prog" == \#* ]] && continue
    if [ -z "${REPO_OF[$prog]+x}" ]; then
        warn "unknown prog_name '$prog' in emulators.txt (no repo mapping) — skipping"
        continue
    fi
    PROG_NAMES+=("$prog")
done < "$LOADER_DIR/emu/emulators.txt"

[ ${#PROG_NAMES[@]} -gt 0 ] || die "no buildable emulators found in emu/emulators.txt"
echo
info "Emulators discovered in emu/emulators.txt (${#PROG_NAMES[@]}):"
for prog in "${PROG_NAMES[@]}"; do
    step "$prog  ->  $(repo_url "$prog")"
done

# --- Determine hwconfig(s) to build ------------------------------------------
# pico-doom sources its toolchain from the environment (its pico-env.sh) and
# needs pico-extras; the bld.sh emulators do not. Mirrors piousb_available().
doom_extras_available() { [ -n "${PICO_EXTRAS_PATH:-}" ] && [ -f "${PICO_EXTRAS_PATH}/external/pico_extras_import.cmake" ]; }

is_known_hwconfig() { local hw="$1" h; for h in "${HWCONFIGS[@]}"; do [ "$h" = "$hw" ] && return 0; done; return 1; }
hwconfig_needs_piousb() { local hw="$1" c; for c in "${PIOUSB_CONFIGS[@]}"; do [ "$c" = "$hw" ] && return 0; done; return 1; }
piousb_available() { [ -n "${PICO_PIO_USB_PATH:-}" ] && [ -r "${PICO_PIO_USB_PATH}/src/pio_usb.h" ]; }

# If -c wasn't given, ask interactively (accepting a number or 'all').
if [ -z "$HWCONFIG_ARG" ]; then
    echo
    echo "Available hardware configurations:"
    for hw in "${HWCONFIGS[@]}"; do
        printf "  HW_CONFIG=%-2s  %s\n" "$hw" "${HW_DESC[$hw]}"
    done
    echo
    read -r -p "Pick a HW_CONFIG number (e.g. ${HWCONFIGS[0]}, ${HWCONFIGS[2]}, ${HWCONFIGS[5]}), or 'all': " HWCONFIG_ARG
fi

HWCONFIGS_TO_BUILD=()
MULTI=0
if [ "$HWCONFIG_ARG" = "all" ]; then
    MULTI=1
    for hw in "${HWCONFIGS[@]}"; do
        if hwconfig_needs_piousb "$hw" && ! piousb_available; then
            warn "skipping HW_CONFIG=$hw (${HW_DESC[$hw]}): needs PIO USB but PICO_PIO_USB_PATH is unset/unusable"
            continue
        fi
        HWCONFIGS_TO_BUILD+=("$hw")
    done
    [ ${#HWCONFIGS_TO_BUILD[@]} -gt 0 ] || die "no buildable hwconfigs (every supported config needs PIO USB; set PICO_PIO_USB_PATH)"
    info "Building ALL hwconfigs: ${HWCONFIGS_TO_BUILD[*]}"
else
    is_known_hwconfig "$HWCONFIG_ARG" || die "invalid HW_CONFIG: '$HWCONFIG_ARG' (must be one of: ${HWCONFIGS[*]}, or 'all')"
    # Explicitly-targeted config: hard-fail if it needs PIO USB and it's missing.
    if hwconfig_needs_piousb "$HWCONFIG_ARG" && ! piousb_available; then
        die "HW_CONFIG=$HWCONFIG_ARG requires PIO USB; set PICO_PIO_USB_PATH to a Pico-PIO-USB checkout"
    fi
    HWCONFIGS_TO_BUILD=("$HWCONFIG_ARG")
    info "Selected HW_CONFIG=$HWCONFIG_ARG (${HW_DESC[$HWCONFIG_ARG]})"
fi

# --- Branch picker helper ----------------------------------------------------
# Usage: pick_branch <prompt-label> <repo-url> <default-branch> [<no-branch-label>]
# Prints chosen branch on stdout; reads from /dev/tty so it stays interactive
# even though command substitution captures stdout. With a <no-branch-label> the
# list starts with that entry, number 0, which is then the default and prints
# nothing.
pick_branch() {
    local label="$1" url="$2" default="$3" none="${4:-}"
    local branches=() line ref
    echo >&2
    echo "Fetching branches for $label ($url) ..." >&2
    while IFS=$'\t' read -r _sha ref; do
        branches+=("${ref#refs/heads/}")
    done < <(git ls-remote --heads "$url")
    [ ${#branches[@]} -gt 0 ] || { echo "(no branches found — falling back to free-text)" >&2; }

    local default_idx=0
    if [ ${#branches[@]} -gt 0 ]; then
        echo "Available branches for $label:" >&2
        [ -z "$none" ] || printf "* %2d) %s\n" 0 "$none" >&2
        for i in "${!branches[@]}"; do
            local mark="  "
            if [ -z "$none" ] && [ "${branches[$i]}" = "$default" ]; then
                mark="* "
                default_idx=$((i+1))
            fi
            printf "%s%2d) %s\n" "$mark" "$((i+1))" "${branches[$i]}" >&2
        done
    fi

    local prompt
    if [ -n "$none" ]; then
        prompt="Pick branch for $label [number, or name, default=0, ${none}]: "
    elif (( default_idx > 0 )); then
        prompt="Pick branch for $label [number, or name, default=${default}]: "
    else
        prompt="Pick branch for $label [number, or name]: "
    fi

    local reply
    read -r -p "$prompt" reply </dev/tty
    if [ -n "$none" ] && { [ -z "$reply" ] || [ "$reply" = 0 ]; }; then
        return
    fi
    if [ -z "$reply" ]; then
        if (( default_idx > 0 )); then
            echo "$default"
            return
        fi
        die "no branch chosen and no default available"
    fi
    if [[ "$reply" =~ ^[0-9]+$ ]] && (( reply >= 1 && reply <= ${#branches[@]} )); then
        echo "${branches[$((reply-1))]}"
        return
    fi
    echo "$reply"
}

# --- Ask: emulator + pico_shared branches (only with -B) ---------------------
# The branch pico_shared is moved to; empty leaves it at the commit each repo pins.
# Only -B can set it.
SHARED_BRANCH=""
if (( TAG_MODE )); then
    info "Tag mode (default): each emulator repo builds its latest release tag"
    info "          (or the bootloader-only <tag>_bl above it), with the tag"
    info "          stamped into its SWVERSION."
    EMU_BRANCH="(latest tag per repo)"
elif (( MAIN_MODE )); then
    info "Main mode: building each repo's default branch (main or master),"
    info "          resolved per repo from the remote's HEAD."
    # Emulator repos are resolved individually in build_one_emulator (they may
    # not all use the same default-branch name); this is just a display label.
    EMU_BRANCH="(default branch per repo)"
else
    # --- Ask: emulator branch (probed against first repo) --------------------
    EMU_BRANCH="$(pick_branch "emulator repos" "$(repo_url "${PROG_NAMES[0]}")" "bootloader")"
    info "Emulator branch: $EMU_BRANCH"

    # --- Ask: pico_shared branch ---------------------------------------------
    SHARED_BRANCH="$(pick_branch "pico_shared" "https://github.com/${GITHUB_OWNER}/pico_shared.git" \
        "" "pinned by each repo (no change)")"
fi
SHARED_DESC="${SHARED_BRANCH:-pinned by each repo}"
info "pico_shared: $SHARED_DESC"

# --- Resolve the ref to build for every emulator, ONCE ------------------------
# prog_name -> the ref actually built: a tag in tag mode, a branch name in
# -B/-m, or "<branch>@<shortsha>" when a repo has no tag to build yet — which is
# pico-doom's situation today, so its sha is the only version string available.
# Empty means "no ref could be resolved" — build_one_emulator turns that into a
# SKIP.
#
# Resolving up front rather than inside build_one_emulator matters for more than
# tidiness: with -c all the same repo would otherwise be probed once per
# hwconfig, so a tag pushed mid-run could put v0.43 on one board and v0.44 on
# another *within the same zip*. One resolution per repo also collapses 9x9
# ls-remote round-trips to 9, and REF_OF is exactly the manifest -z writes.
#
# Populated in the parent shell before the hwconfig loop forks its -j>1
# subshells, so children inherit it; nothing writes back.
declare -A REF_OF=()
# One file per emulator with the pico_shared commit it was built against and the
# number of commits of pico_shared main it lacks: "<sha>|<count>". Written by
# build_one_emulator, which may run in a subshell; read for the summary and for
# emu/versions.txt.
PIN_DIR=$(mktemp -d -t pico-emu-pins.XXXXXX)
trap 'rm -rf "$PIN_DIR"' EXIT
resolve_refs() {
    local prog repo url ref
    echo
    info "Resolving refs to build (${#PROG_NAMES[@]} repo(s))"
    step "$(printf '%-16s %-20s %s' "pico_shared" "pico_shared" "$SHARED_DESC")"
    for prog in "${PROG_NAMES[@]}"; do
        repo="${REPO_OF[$prog]}"
        url="$(repo_url "$prog")"
        ref=""
        if [ -n "${SCRIPTED_BRANCH[$prog]+x}" ]; then
            # A script-built port builds from a tag when its repo has one — they
            # use the same v*.* convention as the emulators — and otherwise from
            # its branch, where branch@shortsha is the only version string
            # available.
            local branch="${SCRIPTED_BRANCH[$prog]}" tag="" sha=""
            if (( TAG_MODE )); then
                tag="$(latest_tag_of "$url")"
            elif (( MAIN_MODE )); then
                # -m builds each repo's default branch, the script-built ports
                # included; the table is only the fallback when the remote's
                # HEAD cannot be read.
                branch="$(default_branch_of "$url" || true)"
                [ -n "$branch" ] || branch="${SCRIPTED_BRANCH[$prog]}"
            fi
            if [ -n "$tag" ]; then
                ref="$tag"
                SCRIPTED_CLONE_REF[$prog]="$tag"
            else
                sha=$(git ls-remote --heads "$url" "$branch" 2>/dev/null | cut -c1-7) || sha=""
                if [ -n "$sha" ]; then
                    ref="${branch}@${sha}"
                    SCRIPTED_CLONE_REF[$prog]="$branch"
                    (( TAG_MODE )) && warn "[$prog] $repo has no tags yet — building branch '$branch'"
                else
                    warn "[$prog] could not resolve $repo branch '$branch'"
                fi
            fi
        elif (( TAG_MODE )); then
            ref="$(latest_tag_of "$url")"
            [ -n "$ref" ] || warn "[$prog] no tags found in $repo"
        elif (( MAIN_MODE )); then
            ref="$(default_branch_of "$url" || true)"
            [ -n "$ref" ] || warn "[$prog] could not resolve default branch for $repo"
        else
            ref="$EMU_BRANCH"
        fi
        REF_OF[$prog]="$ref"
        step "$(printf '%-16s %-20s %s' "$prog" "$repo" "${ref:-(unresolved)}")"
    done
}
resolve_refs

# --- Build NESmite -----------------------------------------------------------
# Configures and builds NESmite for $HWCONFIG in the build tree $1 of its clone,
# which must be the current directory. It produces mite.uf2 there, linked at the
# application partition (MITE_PICO_BOOTLOADER) and named picoNESmite.
#
# NESmite looks for the Pico SDK in ~/.pico-sdk, so it is told where ours is. Its
# linker scripts follow one SDK version, 2.3.1 for v1.0.3. The compiler does come
# from ~/.pico-sdk, where the Pico VS Code extension installs it (15_2_Rel1 for
# v1.0.3); NESmite's CMake stops with a message when it is missing. Ninja and
# CMake 3.25 or newer are needed too.
#
# The && matters: errexit is off here, as build_for_hwconfig runs in an if.
_build_nesmite() {
    local build_subdir="$1"
    local name="${NESMITE_BUILD_OF[$HWCONFIG]}"
    cmake -S . -B "$build_subdir" -G Ninja -DMITE_BUILD="$name" \
            -DMITE_PICO_BOOTLOADER=ON -DPICO_SDK_PATH="$PICO_SDK_PATH" \
        && cmake --build "$build_subdir" --target mite_uf2 -j "$PER_PROC"
}

# --- Build a script-built app (Doom!, Duke Nukem 3D, ColecoVision, NESmite) --
# Handles every member of the family — the ref, build script, build tree, output
# subdirectory and companion data image all come from the SCRIPTED_* tables
# above. Builds for whichever HW_CONFIGs the variant lists in SCRIPTED_HWCONFIGS;
# any other config is skipped cleanly. Clones the resolved ref (a release tag
# when the repo has one, otherwise SCRIPTED_BRANCH) and runs its per-board build
# script, which emits the app UF2 (and, for doom_tiny, a DATA-family WAD UF2) in
# <build tree>/<out subdir>/. Installs the app as emu/<hw>/<prog>.uf2 and the aux
# image, if any, as emu/<hw>/<aux>, then writes the same status contract as
# build_one_emulator(). picoNESmite has no build script: _build_nesmite takes its
# place. The clone is reused across configs within one run so a
# variant's boards share one checkout.
#
# These repos take their toolchain from the environment: PICO_SDK_PATH,
# PICO_PIO_USB_PATH for the PIO-USB boards (Adafruit_ColecoJam fetches its own
# copy instead), and — for the variants that say so in SCRIPTED_NEEDS_EXTRAS —
# PICO_EXTRAS_PATH.
_build_scripted() {
    local prog="$1" status_file="$2" t0="$3"
    local repo="${REPO_OF[$prog]}" branch="${SCRIPTED_BRANCH[$prog]}"
    # The git ref to check out: a tag if the repo has one, else the branch.
    local cloneref="${SCRIPTED_CLONE_REF[$prog]:-$branch}"
    local dest="$BUILD_DIR/${SCRIPTED_CLONE_OF[$prog]}"
    local url
    url="$(repo_url "$prog")"
    local aux="${SCRIPTED_AUX_OF[$prog]:-}"
    local elapsed

    # Only the configs this variant has a per-board build script for. Note this
    # "board" is the repo's own board tag (fruitjam, adafruitdvisd, ...), which
    # names its script and build tree — nothing to do with a git tag.
    local supported="${SCRIPTED_HWCONFIGS[$prog]:-}" board="" hw
    for hw in $supported; do
        [ "$hw" = "$HWCONFIG" ] && { board="${BOARD_TAG[$hw]:-}"; break; }
    done
    if [ -z "$board" ]; then
        elapsed=$(( SECONDS - t0 ))
        echo "SKIP:$prog not supported for HW_CONFIG=$HWCONFIG ($prog builds for: $supported)|$elapsed" > "$status_file"
        return 0
    fi

    # pico-doom's pico-env.sh requires pico-extras; the emulators and pico-duke3D
    # do not, so this is a per-variant skip rather than a pre-flight die. Catch
    # it here instead of letting the build script fail a minute in with its own
    # error.
    if [ "${SCRIPTED_NEEDS_EXTRAS[$prog]:-0}" = 1 ] && ! doom_extras_available; then
        elapsed=$(( SECONDS - t0 ))
        echo "SKIP:PICO_EXTRAS_PATH unset or not a pico-extras checkout ($repo needs it)|$elapsed" > "$status_file"
        return 0
    fi
    # The PIO-USB boards are dropped up front when Pico-PIO-USB is missing; this
    # catches a variant that also needs it on a board outside PIOUSB_CONFIGS.
    if [ "${SCRIPTED_NEEDS_PIOUSB[$prog]:-0}" = 1 ] && ! piousb_available; then
        elapsed=$(( SECONDS - t0 ))
        echo "SKIP:PICO_PIO_USB_PATH unset or not a Pico-PIO-USB checkout ($repo needs it)|$elapsed" > "$status_file"
        return 0
    fi
    local build_script="" build_subdir
    if [ -n "${SCRIPTED_SCRIPT_FMT[$prog]:-}" ]; then
        printf -v build_script "${SCRIPTED_SCRIPT_FMT[$prog]}" "$board"
    fi
    printf -v build_subdir "${SCRIPTED_BUILD_FMT[$prog]}" "$board"

    hr
    echo " $prog  ($repo @ ${REF_OF[$prog]:-$cloneref})  [HW_CONFIG $HWCONFIG / $board]"
    echo " clone -> $dest"
    hr

    # Drop any artifacts from a previous run up front, so a failed rebuild can
    # never leave a stale <prog>.uf2 (or its aux image) behind in emu/$HWCONFIG/.
    # Only touch this variant's files: with -j >1 another variant may be building
    # into the same directory right now.
    local out_dir="$LOADER_DIR/emu/$HWCONFIG"
    mkdir -p "$out_dir"
    info "[$prog] removing any previous emu/$HWCONFIG/ $prog artifacts"
    rm -f "$out_dir/${prog}.uf2"
    if [ -n "$aux" ]; then
        rm -f "$out_dir/$aux"
        # Also sweep the WAD names emulators.txt used to declare, so a card
        # refreshed from an earlier build doesn't keep an orphan around.
        shopt -s nullglob
        local stale
        for stale in "$out_dir"/doom1-whx-for-*.uf2 "$out_dir"/doom1-whx.uf2; do rm -f "$stale"; done
        shopt -u nullglob
    fi

    # Reuse an existing checkout of the right repo across configs: clone once,
    # then move it to the wanted ref for later boards. Detaching works for both a
    # tag and a branch tip, so the same path serves either. If the update fails
    # for any reason, fall back to a clean clone. A checkout of another remote
    # (a repository that has since moved, say from fhoedemakers to
    # PicoPlus-devel) is discarded first: left in place, it would skip both the
    # update and the clone below and be built at whatever ref it last had.
    if [ -d "$dest/.git" ] && \
       [ "$(git -C "$dest" config --get remote.origin.url 2>/dev/null)" != "$url" ]; then
        warn "[$prog] $dest is a clone of another remote; re-cloning from scratch"
        rm -rf "$dest"
    fi
    if [ -d "$dest/.git" ]; then
        info "[$prog] reusing existing clone at $dest; updating to ${cloneref}"
        if ! ( cd "$dest" \
                && git fetch --depth 1 origin "$cloneref" \
                && git checkout -q --detach FETCH_HEAD \
                && git submodule update --init --recursive ); then
            warn "[$prog] could not update existing clone; re-cloning from scratch"
            rm -rf "$dest"
        fi
    fi
    if [ ! -d "$dest/.git" ]; then
        info "[$prog] cleaning previous clone (if any)"
        rm -rf "$dest"
        info "[$prog] cloning ${repo}@${cloneref}"
        if ! git clone --branch "$cloneref" --recurse-submodules --depth 1 "$url" "$dest"; then
            elapsed=$(( SECONDS - t0 ))
            echo "FAIL:clone of ${repo}@${cloneref} failed|$elapsed" > "$status_file"
            return 0
        fi
    fi
    # Force a clean build tree for THIS board+variant so a prior run can't leave
    # stale objects behind (each combination has its own build tree).
    rm -rf "$dest/$build_subdir"

    # Guard against a ref that doesn't carry this variant's scripts. pico-doom's
    # main, for one, still has only the shareware -build-forbootloader.sh family;
    # both variants live on full-version.
    if [ -n "$build_script" ] && [ ! -f "$dest/$build_script" ]; then
        elapsed=$(( SECONDS - t0 ))
        echo "FAIL:$build_script not found in ${repo}@${cloneref}|$elapsed" > "$status_file"
        return 0
    fi

    set +e
    (
        set -e
        cd "$dest"
        if [ -n "$build_script" ]; then
            chmod +x "$build_script" 2>/dev/null || true
            info "[$prog] running ./$build_script"
            "./$build_script"
        else
            info "[$prog] building ${NESMITE_BUILD_OF[$HWCONFIG]} with CMake"
            _build_nesmite "$build_subdir"
        fi
    )
    local rc=$?
    set -e
    if [ "$rc" -ne 0 ]; then
        elapsed=$(( SECONDS - t0 ))
        echo "FAIL:build failed (rc=$rc)|$elapsed" > "$status_file"
        return 0
    fi

    info "[$prog] locating produced UF2s"
    # The subdirectory differs per repo: pico-doom emits into src/, pico-duke3D
    # and pico-quake2 into src/pico/. Naming the exact file rather than globbing
    # *.uf2 also keeps us off pico-duke3D's duke3d.uf2, the M0 bring-up harness
    # its Fruit Jam build tree carries alongside the game.
    local src_dir="$dest/$build_subdir/${SCRIPTED_OUT_SUBDIR[$prog]}"
    local app_uf2="$src_dir/${SCRIPTED_UF2_OF[$prog]:-${prog}.uf2}"
    # -s, not -f: this build has been observed to leave a 0-byte doom_tiny.uf2
    # behind, which a plain -f test happily reported as BUILT and shipped.
    if [ ! -s "$app_uf2" ]; then
        elapsed=$(( SECONDS - t0 ))
        echo "MISSING|$elapsed" > "$status_file"
        [ -f "$app_uf2" ] && warn "[$prog] $(basename "$app_uf2") is empty (0 bytes) — not installing"
        return 0
    fi

    # Companion DATA-family image (emulators.txt aux_uf2), for the variants that
    # bake one into flash. Those variants are unplayable without it, so a missing
    # image is a build failure. doom_tiny_full has none (it reads the full WHD off
    # the SD card at boot) and neither does duke3d_game (DUKE3D.GRP streams from
    # the card).
    local aux_uf2=""
    if [ -n "$aux" ]; then
        aux_uf2="$src_dir/$aux"
        if [ ! -s "$aux_uf2" ]; then
            elapsed=$(( SECONDS - t0 ))
            echo "FAIL:aux image $aux not produced by $build_script (missing or empty)|$elapsed" > "$status_file"
            return 0
        fi
    fi

    cp "$app_uf2" "$out_dir/${prog}.uf2"
    if [ -n "$aux" ]; then
        cp "$aux_uf2" "$out_dir/$aux"
        info "[$prog] installed aux image $(basename "$aux_uf2") -> emu/$HWCONFIG/$aux"
    else
        info "[$prog] no companion data image: reads its game data off the SD card"
    fi

    local bytes
    bytes=$(stat -c%s "$out_dir/${prog}.uf2")
    info "[$prog] installed ${prog}.uf2 -> emu/$HWCONFIG/${prog}.uf2  ($(human_size "$bytes"))"
    elapsed=$(( SECONDS - t0 ))
    echo "BUILT:${prog}.uf2|$bytes|$elapsed" > "$status_file"
}

# --- Check the pico_shared an emulator is built against ----------------------
# A setting of a BootPartition.cmake, such as FRENS_XIP_BASE.
_partition_setting() {
    sed -n -E "s/^set\($2[[:space:]]+\"([^\"]*)\".*/\1/p" "$1" 2>/dev/null | head -n 1
}
# Run in the clone of emulator $1, whose pico_shared must hold its history. Records
# the commit in $PIN_DIR and returns 74 when it is older than SHARED_MIN, or 75 when
# its flash map is not the loader's: such an emulator would be linked at an address
# where the loader does not install it.
check_shared_pin() {
    local prog="$1" sha behind name mine theirs
    sha=$(git -C pico_shared rev-parse --short=7 HEAD) || return 1
    behind=$(git -C pico_shared rev-list --count HEAD..origin/main 2>/dev/null) || behind="?"
    info "[$prog] pico_shared @ $sha ($SHARED_DESC)"
    git -C pico_shared merge-base --is-ancestor "$SHARED_MIN" HEAD 2>/dev/null || return 74
    for name in FRENS_XIP_BASE FRENS_BOOTLOADER_SIZE; do
        mine=$(_partition_setting "$LOADER_DIR/pico_shared/BootPartition.cmake" "$name")
        theirs=$(_partition_setting pico_shared/BootPartition.cmake "$name")
        if [ -z "$mine" ] || [ "$mine" != "$theirs" ]; then
            warn "[$prog] $name is '$theirs' in its pico_shared and '$mine' in the loader's"
            return 75
        fi
    done
    echo "$sha|$behind" > "$PIN_DIR/$prog"
}

# --- Build one emulator (used both serially and in parallel) -----------------
# Writes a one-line status to $STATUS_DIR/<prog>.status:
#   BUILT:<basename>|<bytes>|<elapsed_s>   built OK, UF2 installed
#   SKIP:<reason>|<elapsed_s>              intentionally not built (branch/config N/A)
#   FAIL:<reason>|<elapsed_s>              genuine clone/build failure
#   MISSING|<elapsed_s>                    build ran but produced no UF2
build_one_emulator() {
    local prog="$1"
    local status_file="$STATUS_DIR/$prog.status"
    local t0 elapsed
    t0=$SECONDS

    # The script-built apps build nothing like the emulators (a few specific
    # boards, no pico_shared, their own per-board script, maybe an aux data
    # UF2). Hand them off entirely.
    if [ -n "${SCRIPTED_BRANCH[$prog]+x}" ]; then
        _build_scripted "$prog" "$status_file" "$t0"
        return 0
    fi

    # Some emulators don't work on certain boards; skip those combinations and
    # drop any stale UF2 so an excluded config can't keep shipping an old one.
    local excluded
    for excluded in ${EXCLUDE_HWCONFIGS[$prog]:-}; do
        if [ "$excluded" = "$HWCONFIG" ]; then
            rm -f "$LOADER_DIR/emu/$HWCONFIG/${prog}.uf2"
            elapsed=$(( SECONDS - t0 ))
            echo "SKIP:excluded for HW_CONFIG=$HWCONFIG (${HW_DESC[$HWCONFIG]})|$elapsed" > "$status_file"
            return 0
        fi
    done

    local repo="${REPO_OF[$prog]}"
    local dest url
    dest="$BUILD_DIR/$(repo_name "$prog")"
    url="$(repo_url "$prog")"

    # The ref was resolved once for every repo by resolve_refs() before the
    # hwconfig loop started, so every board in a -c all run builds the same
    # revision even if a tag lands mid-run.
    local ref="${REF_OF[$prog]:-}" ref_desc
    if [ -z "$ref" ]; then
        elapsed=$(( SECONDS - t0 ))
        if (( TAG_MODE )); then
            echo "SKIP:no tags found in $repo|$elapsed" > "$status_file"
        else
            echo "FAIL:could not resolve a ref for $repo|$elapsed" > "$status_file"
        fi
        return 0
    fi
    if (( TAG_MODE )); then
        ref_desc="tag $ref, pico_shared: $SHARED_DESC"
    elif (( MAIN_MODE )); then
        ref_desc="$ref (default branch), pico_shared: $SHARED_DESC"
    else
        ref_desc="$ref, pico_shared: $SHARED_DESC"
    fi

    hr
    echo " $prog  ($repo @ $ref_desc)"
    echo " clone -> $dest"
    echo " using $PER_PROC build processors"
    hr

    # Drop any artifact from a previous run up front, so a failed rebuild can
    # never leave a stale emu/$HWCONFIG/${prog}.uf2 behind.
    local dest_uf2="$LOADER_DIR/emu/$HWCONFIG/${prog}.uf2"
    if [ -f "$dest_uf2" ]; then
        info "[$prog] removing previous emu/$HWCONFIG/${prog}.uf2"
        rm -f "$dest_uf2"
    fi

    info "[$prog] cleaning previous clone (if any)"
    rm -rf "$dest"

    info "[$prog] cloning ${repo}@${ref}"
    # Tag mode: recurse submodules, so that they land at the exact revisions the
    # tag pins. Branch mode: they are initialised below.
    local recurse_flag="--no-recurse-submodules"
    (( TAG_MODE )) && recurse_flag="--recurse-submodules"
    if ! git clone --branch "$ref" "$recurse_flag" --depth 1 "$url" "$dest"; then
        elapsed=$(( SECONDS - t0 ))
        # In -m/-t we resolved $ref from the remote, so a clone failure is a real
        # error. In interactive branch mode the chosen branch may legitimately
        # not exist in every repo, so that stays a (non-fatal) skip.
        if (( MAIN_MODE || TAG_MODE )); then
            echo "FAIL:clone of '$ref' failed for $repo|$elapsed" > "$status_file"
        else
            echo "SKIP:no '$ref' branch in $repo|$elapsed" > "$status_file"
        fi
        return 0
    fi

    set +e
    (
        set -e
        cd "$dest"
        if (( TAG_MODE )); then
            # --recurse-submodules already checked them out at the tag's pins.
            info "[$prog] submodules pinned by tag"
        else
            info "[$prog] initialising submodules (pinned revisions)"
            git submodule update --init --recursive
        fi
        # Only a branch picked with -B moves pico_shared away from the pin. No
        # --depth: check_shared_pin needs the history.
        if [ -n "$SHARED_BRANCH" ]; then
            info "[$prog] switching pico_shared submodule to '${SHARED_BRANCH}'"
            (
                cd pico_shared
                git fetch origin "$SHARED_BRANCH" || exit 73
                git checkout --detach FETCH_HEAD
            ) || exit 73
        fi
        check_shared_pin "$prog" || exit $?
        # Report the tag on the emulator's own menu screen instead of the build
        # date. Tag mode only: -B/-m have no version to stamp, and leaving the
        # placeholder is what marks those as dev builds.
        if (( TAG_MODE )); then
            info "[$prog] stamping SWVERSION = $ref"
            stamp_swversion "$ref"
        fi
        chmod +x build*.sh bld.sh pico_shared/bld.sh 2>/dev/null || true
        info "[$prog] running ./bld.sh -c $HWCONFIG -2 -b -p $PER_PROC"
        ./bld.sh -c "$HWCONFIG" -2 -b -p "$PER_PROC"
    )
    local rc=$?
    set -e
    elapsed=$(( SECONDS - t0 ))
    if [ "$rc" -eq 73 ]; then
        echo "SKIP:pico_shared lacks branch '$SHARED_BRANCH'|$elapsed" > "$status_file"
        return 0
    elif [ "$rc" -eq 74 ]; then
        echo "FAIL:its pico_shared is older than $SHARED_MIN — tag a newer $repo first|$elapsed" > "$status_file"
        return 0
    elif [ "$rc" -eq 75 ]; then
        echo "FAIL:the flash map of its pico_shared is not the loader's (BootPartition.cmake)|$elapsed" > "$status_file"
        return 0
    elif [ "$rc" -ne 0 ]; then
        echo "FAIL:build failed (rc=$rc)|$elapsed" > "$status_file"
        return 0
    fi

    info "[$prog] locating produced UF2"
    shopt -s nullglob
    local matches=("$dest"/releases_bl/"${prog}"_*_bl.uf2)
    if [ ${#matches[@]} -eq 0 ]; then
        matches=("$dest"/releases_bl/"${prog}"_*.uf2)
    fi
    shopt -u nullglob
    if [ ${#matches[@]} -eq 0 ]; then
        elapsed=$(( SECONDS - t0 ))
        echo "MISSING|$elapsed" > "$status_file"
        return 0
    fi
    local src_uf2="${matches[0]}"
    # -s, not -f: an interrupted or failed link step can leave a 0-byte UF2
    # behind, and shipping that in the zip looks like a successful build until
    # the board refuses to boot.
    if [ ! -s "$src_uf2" ]; then
        elapsed=$(( SECONDS - t0 ))
        echo "MISSING|$elapsed" > "$status_file"
        warn "[$prog] $(basename "$src_uf2") is empty (0 bytes) — not installing"
        return 0
    fi
    cp "$src_uf2" "$dest_uf2"
    local bytes
    bytes=$(stat -c%s "$dest_uf2")
    info "[$prog] installed $(basename "$src_uf2") -> uf2/$HWCONFIG/${prog}.uf2  ($(human_size "$bytes"))"
    elapsed=$(( SECONDS - t0 ))
    echo "BUILT:$(basename "$src_uf2")|$bytes|$elapsed" > "$status_file"
}

# On a failed/missing build, surface the tail of that emulator's log so the
# error is visible without hunting for it. Only parallel mode (JOBS>1) writes a
# per-emulator log; serial mode already streamed the output live, so there is
# nothing to replay here.
show_log_tail() {
    local prog="$1" logf="${LOGS_DIR:-}/$prog.log"
    [ -n "${LOGS_DIR:-}" ] && [ -f "$logf" ] || return 0
    echo "         ---- last 25 lines of $logf ----"
    tail -n 25 "$logf" | sed 's/^/         > /'
    echo "         ---- (full log above; keep for details) ----"
}

# --- Pretty-print a finished emulator using its status file ------------------
# Reads DONE_COUNT / TOTAL / STATUS_DIR / LOGS_DIR from the calling
# build_for_hwconfig (visible via bash dynamic scope).
report_completion() {
    local prog="$1"
    DONE_COUNT=$(( DONE_COUNT + 1 ))
    local status_file="$STATUS_DIR/$prog.status"
    if [ ! -r "$status_file" ]; then
        echo "    [$DONE_COUNT/$TOTAL] ??? $prog (no status file)"
        return
    fi
    local raw="$(cat "$status_file")"
    local body="${raw%%|*}"
    local rest="${raw#*|}"
    case "$body" in
        BUILT:*)
            local fname="${body#BUILT:}"
            local bytes="${rest%%|*}"
            local elapsed="${rest#*|}"
            echo "    [$DONE_COUNT/$TOTAL] OK   $prog  ($(human_size "$bytes"), $(human_time "$elapsed"))  ${fname}"
            ;;
        SKIP:*)
            local reason="${body#SKIP:}"
            local elapsed="$rest"
            echo "    [$DONE_COUNT/$TOTAL] SKIP $prog  ($(human_time "$elapsed"))  $reason"
            ;;
        FAIL:*)
            local reason="${body#FAIL:}"
            local elapsed="$rest"
            echo "    [$DONE_COUNT/$TOTAL] FAIL $prog  ($(human_time "$elapsed"))  $reason"
            show_log_tail "$prog"
            ;;
        MISSING)
            echo "    [$DONE_COUNT/$TOTAL] MISS $prog  ($(human_time "$rest"))  build succeeded but no UF2 found"
            show_log_tail "$prog"
            ;;
        *)
            echo "    [$DONE_COUNT/$TOTAL] ??? $prog  raw='$raw'"
            ;;
    esac
}

# --- Build every emulator for ONE hwconfig -----------------------------------
# Sets globals LAST_BUILT_COUNT / LAST_FAILED_COUNT / LAST_TOTAL for the caller's
# grand summary. Returns 1 if any emulator failed (or nothing built), else 0.
build_for_hwconfig() {
    HWCONFIG="$1"
    mkdir -p "$BUILD_DIR"
    mkdir -p "$LOADER_DIR/emu/$HWCONFIG"
    STATUS_DIR=$(mktemp -d -t pico-emu-build.XXXXXX)
    LOGS_DIR="$STATUS_DIR/logs"
    mkdir -p "$LOGS_DIR"

    echo
    hr
    echo " Build plan"
    hr
    info "hwconfig         : $HWCONFIG (${HW_DESC[$HWCONFIG]})"
    info "emulator branch  : $EMU_BRANCH"
    info "pico_shared      : $SHARED_DESC"
    info "emulators        : ${#PROG_NAMES[@]}"
    info "parallelism      : $JOBS emulator(s) at a time"
    info "per-build cores  : $PER_PROC of $NPROC"
    info "install dir      : $LOADER_DIR/emu/$HWCONFIG/"
    info "status dir       : $STATUS_DIR"
    if (( JOBS > 1 )); then
        info "per-emulator logs: $LOGS_DIR/<prog>.log"
        info "live-tail one    : tail -f $LOGS_DIR/${PROG_NAMES[0]}.log"
    fi
    echo

    # Track outcomes for live progress reporting (fresh per hwconfig).
    declare -A PID_TO_PROG=()
    DONE_COUNT=0
    TOTAL=${#PROG_NAMES[@]}
    local RUN_T0=$SECONDS
    local idx=0 running=0 finished_pid prog

    if (( JOBS == 1 )); then
        # Serial path: stream output live, report each as it finishes.
        for prog in "${PROG_NAMES[@]}"; do
            idx=$(( idx + 1 ))
            info "[$idx/$TOTAL] starting $prog"
            build_one_emulator "$prog"
            report_completion "$prog"
            echo
        done
    else
        # Parallel path: each build's output goes to its own log file; print a
        # one-line completion notice as each finishes.
        for prog in "${PROG_NAMES[@]}"; do
            while (( running >= JOBS )); do
                finished_pid=""
                wait -n -p finished_pid || true
                if [ -n "$finished_pid" ] && [ -n "${PID_TO_PROG[$finished_pid]+x}" ]; then
                    report_completion "${PID_TO_PROG[$finished_pid]}"
                    unset 'PID_TO_PROG[$finished_pid]'
                fi
                running=$(( running - 1 ))
            done
            idx=$(( idx + 1 ))
            info "[$idx/$TOTAL] queued $prog  (log: $LOGS_DIR/$prog.log)"
            ( build_one_emulator "$prog" ) >"$LOGS_DIR/$prog.log" 2>&1 &
            PID_TO_PROG[$!]="$prog"
            running=$(( running + 1 ))
        done
        # Drain remaining background jobs.
        while (( running > 0 )); do
            finished_pid=""
            wait -n -p finished_pid || true
            if [ -n "$finished_pid" ] && [ -n "${PID_TO_PROG[$finished_pid]+x}" ]; then
                report_completion "${PID_TO_PROG[$finished_pid]}"
                unset 'PID_TO_PROG[$finished_pid]'
            fi
            running=$(( running - 1 ))
        done
    fi

    local RUN_ELAPSED=$(( SECONDS - RUN_T0 ))

    # --- Summary -------------------------------------------------------------
    local BUILT=() SKIPPED=() FAILED=() MISSING=()
    local status_file raw body rest
    for prog in "${PROG_NAMES[@]}"; do
        status_file="$STATUS_DIR/$prog.status"
        if [ ! -r "$status_file" ]; then
            FAILED+=("$prog | (no status file — crashed?)")
            continue
        fi
        raw=$(cat "$status_file")
        body="${raw%%|*}"
        rest="${raw#*|}"
        case "$body" in
            BUILT:*)
                local fname="${body#BUILT:}" bytes="${rest%%|*}" elapsed="${rest#*|}"
                BUILT+=("$prog | $(human_size "$bytes") | $(human_time "$elapsed") | ${fname}")
                ;;
            SKIP:*)
                local reason="${body#SKIP:}" elapsed="$rest"
                SKIPPED+=("$prog | $(human_time "$elapsed") | $reason")
                ;;
            FAIL:*)
                local reason="${body#FAIL:}" elapsed="$rest"
                FAILED+=("$prog | $(human_time "$elapsed") | $reason")
                ;;
            MISSING)
                MISSING+=("$prog | $(human_time "$rest") | build succeeded but no UF2 found")
                ;;
            *)
                FAILED+=("$prog | unknown status: $raw")
                ;;
        esac
    done

    echo
    hr
    echo " Summary  (HW_CONFIG=$HWCONFIG, emu=$EMU_BRANCH, pico_shared: $SHARED_DESC)"
    echo " Total wall-clock: $(human_time "$RUN_ELAPSED")"
    hr
    echo "Built (${#BUILT[@]}/${TOTAL}):"
    for p in "${BUILT[@]}";   do echo "  + $p"; done
    echo "Failed (${#FAILED[@]}/${TOTAL}):"
    for p in "${FAILED[@]}";  do echo "  ! $p"; done
    echo "Skipped (${#SKIPPED[@]}/${TOTAL}):"
    for p in "${SKIPPED[@]}"; do echo "  - $p"; done
    echo "Missing output (${#MISSING[@]}/${TOTAL}):"
    for p in "${MISSING[@]}"; do echo "  ? $p"; done

    echo
    info "Installed files now in $LOADER_DIR/emu/$HWCONFIG/:"
    ls -lh "$LOADER_DIR/emu/$HWCONFIG/" 2>/dev/null | tail -n +2 | sed 's/^/    /' || true

    if (( JOBS > 1 )); then
        echo
        info "Per-emulator logs preserved in: $LOGS_DIR/"
    fi

    LAST_BUILT_COUNT=${#BUILT[@]}
    LAST_FAILED_COUNT=$(( ${#FAILED[@]} + ${#MISSING[@]} ))
    LAST_TOTAL=$TOTAL
    if (( LAST_FAILED_COUNT > 0 )); then
        warn "$LAST_FAILED_COUNT emulator(s) failed for HW_CONFIG=$HWCONFIG (see FAIL/MISS above)"
        return 1
    fi
    if [ ${#BUILT[@]} -eq 0 ]; then
        warn "no emulators were built for HW_CONFIG=$HWCONFIG"
        return 1
    fi
    return 0
}

# --- Drive the selected hwconfig(s) ------------------------------------------
declare -A CONFIG_RESULT
overall_rc=0
OVERALL_T0=$SECONDS
for HW in "${HWCONFIGS_TO_BUILD[@]}"; do
    if build_for_hwconfig "$HW"; then :; else overall_rc=1; fi
    if (( ${LAST_FAILED_COUNT:-0} > 0 )); then
        CONFIG_RESULT[$HW]="${LAST_BUILT_COUNT}/${LAST_TOTAL} built, ${LAST_FAILED_COUNT} failed"
    else
        CONFIG_RESULT[$HW]="${LAST_BUILT_COUNT}/${LAST_TOTAL} built"
    fi
done

if (( MULTI )); then
    echo
    hr
    echo " Grand summary  (${#HWCONFIGS_TO_BUILD[@]} hwconfig(s), total $(human_time $(( SECONDS - OVERALL_T0 ))))"
    hr
    for HW in "${HWCONFIGS_TO_BUILD[@]}"; do
        printf "    HW_CONFIG=%-2s  %-28s  %s\n" "$HW" "${CONFIG_RESULT[$HW]}" "${HW_DESC[$HW]}"
    done
    (( overall_rc != 0 )) && warn "one or more hwconfigs had build failures or produced no UF2s"
fi

# Which emulators do not have the newest pico_shared. Nothing is wrong with that;
# it shows which ones lack its latest changes until their next tag.
report_shared_pins() {
    local prog sha behind count=0 behind_list=()
    for prog in "${PROG_NAMES[@]}"; do
        [ -f "$PIN_DIR/$prog" ] || continue
        count=$(( count + 1 ))
        IFS='|' read -r sha behind < "$PIN_DIR/$prog"
        [ "$behind" = 0 ] || behind_list+=("$(printf '%-18s %s, %s commit(s) behind' "$prog" "$sha" "$behind")")
    done
    (( count > 0 )) || return 0
    echo
    if [ ${#behind_list[@]} -eq 0 ]; then
        info "pico_shared: every emulator built is on its main"
    else
        info "pico_shared: ${#behind_list[@]} emulator(s) behind its main"
        for prog in "${behind_list[@]}"; do step "$prog"; done
    fi
}
report_shared_pins

# --- Version manifest + SD-card archive (-z) ---------------------------------
# emu/versions.txt records the ref every shipped emulator was built from. It is a
# tracked file with three jobs: it ships inside the zip so users can see what
# they have, the release workflow renders it into the release notes, and its git
# diff is the record of what changed between two releases.
#
# Only emulators that actually produced a UF2 for at least one board are listed —
# the manifest describes what shipped, not what was attempted.
write_versions_manifest() {
    local out="$LOADER_DIR/emu/versions.txt"
    local prog hw listed=0
    {
        echo "# pico-bootLoader SD-card bundle — emulator versions"
        echo "# generated by build_emulators.sh; do not edit by hand"
        echo "#"
        echo "# Format: <program_name>;<repo>;<ref>;<pico_shared>"
        echo "#   repo         the repository name under ${GITHUB_OWNER}, or"
        echo "#                <owner>/<repo> for one hosted elsewhere."
        echo "#   ref          the release tag the emulator was built from, a"
        echo "#                bootloader-only <release tag>_bl (tagged, never"
        echo "#                released), or <branch>@<shortsha> for a repo that"
        echo "#                has no tag yet."
        echo "#   pico_shared  the shared-framework revision it was built against:"
        echo "#                the one its ref pins. Empty for an application that"
        echo "#                does not use pico_shared."
        for prog in "${PROG_NAMES[@]}"; do
            [ -n "${REF_OF[$prog]:-}" ] || continue
            for hw in "${HWCONFIGS_TO_BUILD[@]}"; do
                if [ -s "$LOADER_DIR/emu/$hw/${prog}.uf2" ]; then
                    # The script-built apps vendor no pico_shared, so they have
                    # no file in PIN_DIR and that column stays empty.
                    local shared=""
                    [ -f "$PIN_DIR/$prog" ] && IFS='|' read -r shared _ < "$PIN_DIR/$prog"
                    echo "${prog};${REPO_OF[$prog]};${REF_OF[$prog]};${shared}"
                    listed=$(( listed + 1 ))
                    break
                fi
            done
        done
    } > "$out"
    info "wrote emu/versions.txt ($listed emulator(s))"
    sed 's/^/    /' "$out"
}

if (( PACK_ZIP )); then
    echo
    hr
    echo " SD-card archive"
    hr
    write_versions_manifest

    # updateAll.exe, the arcade ROM installer for Windows, ships in the archive
    # next to emu/; the packer takes it from updateAll/win/build/.
    echo
    if bash "$LOADER_DIR/updateAll/win/build.sh"; then
        info "built updateAll.exe"
    else
        warn "building updateAll.exe failed (apt install mingw-w64?) — the archive ships the updateAll scripts without it"
        overall_rc=1
    fi

    # Two Windows programs ship next to emu/, each in a folder of its own: ld2pico.exe,
    # the Dragon's Lair laserdisc converter, and ngoTool.exe, which prepares Neo Geo
    # games. They are not built here: each is the asset of the release whose tag was
    # just bundled, so the archive carries the same binary as that release. A
    # bootloader-only <tag>_bl has no release, so its program comes from <tag>, the
    # release it is based on. The packer takes them from <folder>/build/; an old copy
    # is removed first so a failed download cannot ship a stale one.
    fetch_release_program() {
        local prog="$1" out="$2" name repo tag url
        name="$(basename "$out")"
        rm -f "$out"
        [ -n "${REF_OF[$prog]:-}" ] || return 0
        repo="${REPO_OF[$prog]}"
        [[ "$repo" == */* ]] || repo="$GITHUB_OWNER/$repo"
        tag="${REF_OF[$prog]%_bl}"
        url="https://github.com/$repo/releases/download/${tag}/$name"
        mkdir -p "$(dirname "$out")"
        if curl -fsSL -o "$out" "$url" && [ "$(head -c 2 "$out")" = "MZ" ]; then
            info "downloaded $name from $repo $tag"
        else
            rm -f "$out"
            warn "downloading $name failed ($url) — the archive ships without it"
            overall_rc=1
        fi
    }
    fetch_release_program picoDragonsLair "$LOADER_DIR/ld2pico/build/ld2pico.exe"
    fetch_release_program picoNeoGeo "$LOADER_DIR/ngotool/build/ngoTool.exe"

    PACKER="$LOADER_DIR/.github/scripts/pack_sdcard.sh"
    [ -f "$PACKER" ] || die "packer not found: $PACKER"
    [ -x "$PACKER" ] || chmod +x "$PACKER" 2>/dev/null || true
    ZIP_OUT="$LOADER_DIR/releases/pico-bootLoader_sdcard.zip"
    mkdir -p "$LOADER_DIR/releases"
    echo
    if "$PACKER" "$LOADER_DIR" "$ZIP_OUT" ${RELEASE_TAG:+"$RELEASE_TAG"}; then
        info "SD-card archive: $ZIP_OUT ($(human_size "$(stat -c%s "$ZIP_OUT")"))"
    else
        warn "packing the SD-card archive failed"
        overall_rc=1
    fi
fi

exit "$overall_rc"
