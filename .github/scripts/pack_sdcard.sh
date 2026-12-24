#!/usr/bin/env bash
# Pack the SD-card archive for a pico-bootLoader release.
#
# Source of truth is the loader repo's own emu/ tree — exactly what
# build_emulators.sh installs and what a working SD card looks like. Nothing is
# re-derived from emulator build trees, so there is no per-board filename table
# to keep in sync with pico_shared/bld.sh, and every board and program that got
# built is packed automatically.
#
# Archive layout (matches boot.txt's BASEDIR=/emu; emu/, updateAll/, ld2pico/ and
# ngotool/ sit at the archive root, so unzipping at the root of the card is all a
# user has to do):
#   emu/<HW_CONFIG>/<prog_name>.uf2      (no aux data UF2s: updateAll makes Doom's
#                                        WAD image from pico-doom's doom1.whx, in
#                                        /roms/doom/)
#   emu/emulators.txt
#   emu/categories.txt                   (if present, with the config files it names)
#   emu/boot.example.txt
#   emu/versions.txt                     (if present; written by build_emulators.sh -z)
#   emu/attract/<EMU>.txt                (if present) the popular games attract mode
#                                        favours, made by tools/make_attract_lists.py
#   emu/release.txt                      the release tag, when one is given: what
#                                        updateAll compares with the newest release
#   emu/assets/themes/<0-9>/<image_key>.{444,555}   (or the .png/.jpg source,
#                                        for a key that has no cache to ship)
#   emu/assets/themes/<0-9>/Categories/<image_key>.{444,555}
#   emu/assets/screensaver/<sprite>.{444,555}
#   updateAll/updateAll.exe              the arcade ROM and game data installer for
#                                        Windows, built by updateAll/win/build.sh
#   updateAll/updateAll.{json,py,ps1}    its sets, and the same installer as scripts
#   updateAll/README.md
#   ld2pico/ld2pico.exe                  the Dragon's Lair laserdisc converter for
#                                        Windows, downloaded by build_emulators.sh -z
#                                        from the pico-dragonslair release
#   ld2pico/README.md
#   ngotool/ngoTool.exe                  the Neo Geo converter for Windows, downloaded
#                                        by build_emulators.sh -z from the
#                                        pico-neogeo release
#   ngotool/README.md
#
# Usage: pack_sdcard.sh <loader_dir> <output_zip> [release_tag]
set -euo pipefail

if [ $# -lt 2 ] || [ $# -gt 3 ]; then
    echo "Usage: $0 <loader_dir> <output_zip> [release_tag]" >&2
    exit 1
fi

LOADER="$1"
OUT_ZIP="$2"
RELEASE_TAG="${3:-}"

[ -f "$LOADER/emu/emulators.txt" ] || { echo "emulators.txt not found at $LOADER/emu/emulators.txt" >&2; exit 1; }

# Zip with whatever is on the box. UF2s are mostly padding, so compression is
# not optional here — it is the difference between a ~10 MB and a ~90 MB
# download. `python3 -m zipfile -c` is deliberately not used: its CLI writes
# ZIP_STORED (no compression).
if command -v zip >/dev/null 2>&1; then
    ZIP_IMPL=zip
elif command -v python3 >/dev/null 2>&1; then
    ZIP_IMPL=python3
else
    echo "ERROR: need either 'zip' or 'python3' to build the archive (apt install zip)" >&2
    exit 1
fi

# make_zip <staging_dir> <out_zip>   — archives the staging dir's emu/,
# updateAll/, ld2pico/ and ngotool/ subtrees, all at the archive root, deflated.
make_zip() {
    local stage="$1" out="$2" roots=(emu)
    [ -d "$stage/updateAll" ] && roots+=(updateAll)
    [ -d "$stage/ld2pico" ] && roots+=(ld2pico)
    [ -d "$stage/ngotool" ] && roots+=(ngotool)
    case "$ZIP_IMPL" in
        zip)
            ( cd "$stage" && zip -r -q "$out" "${roots[@]}" )
            ;;
        python3)
            ( cd "$stage" && python3 - "$out" "${roots[@]}" <<'PY'
import os, sys, zipfile
out = sys.argv[1]
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
    for top in sys.argv[2:]:
        for root, dirs, files in os.walk(top):
            dirs.sort()
            for name in sorted(files):
                path = os.path.join(root, name)
                zf.write(path, path)
PY
            )
            ;;
    esac
}

# Absolute, so the staging-dir cd below can't break it.
case "$OUT_ZIP" in
    /*) ;;
    *) OUT_ZIP="$PWD/$OUT_ZIP" ;;
esac

warn() { echo "WARN:  $*" >&2; }
die()  { echo "ERROR: $*" >&2; exit 1; }

STAGE="$(mktemp -d -t pico-sdcard.XXXXXX)"
trap 'rm -rf "$STAGE"' EXIT
DEST="$STAGE/emu"
mkdir -p "$DEST"

shopt -s nullglob

# --- The index and the boot.txt example --------------------------------------
cp "$LOADER/emu/emulators.txt" "$DEST/emulators.txt"

# boot.txt lives at the repo root as the documented example; on the card the
# loader reads /boot.txt at the root, so it ships as boot.example.txt for the
# user to copy there. emu/boot.example.txt is a copy of it in-tree; prefer
# whichever exists, root first.
if [ -f "$LOADER/boot.txt" ]; then
    cp "$LOADER/boot.txt" "$DEST/boot.example.txt"
elif [ -f "$LOADER/emu/boot.example.txt" ]; then
    cp "$LOADER/emu/boot.example.txt" "$DEST/boot.example.txt"
else
    warn "no boot.txt / emu/boot.example.txt to pack"
fi

if [ -f "$LOADER/emu/versions.txt" ]; then
    cp "$LOADER/emu/versions.txt" "$DEST/versions.txt"
else
    warn "emu/versions.txt not found — the archive will not record emulator versions"
fi

# The popular-games lists attract mode reads (pico_shared, /emu/attract/<EMU>.txt).
if compgen -G "$LOADER/emu/attract/*.txt" > /dev/null; then
    mkdir -p "$DEST/attract"
    cp "$LOADER"/emu/attract/*.txt "$DEST/attract/"
fi

# Without it a card unpacked by hand counts as older than any release, so its
# first updateAll run downloads the archive once more and writes nothing.
if [ -n "$RELEASE_TAG" ]; then
    printf '%s\n' "$RELEASE_TAG" > "$DEST/release.txt"
else
    warn "no release tag given — updateAll will download this archive again on a card unpacked by hand"
fi

# --- Parse the index: program names, plus the artwork keys -------------------
# Format: <program_name>;<image_key>;<display_name>[;<aux_uf2>]
# The aux_uf2 column is not packed: that data file belongs in /roms, where
# updateAll installs it.
PROG_NAMES=()
IMAGE_KEYS=()
declare -A SEEN_KEY=()
while IFS=';' read -r prog img _rest || [ -n "${prog:-}" ]; do
    [ -z "${prog:-}" ] && continue
    [[ "$prog" == \#* ]] && continue
    PROG_NAMES+=("$prog")
    img="$(printf '%s' "${img:-}" | tr -d '[:space:]')"
    if [ -n "$img" ] && [ -z "${SEEN_KEY[$img]+x}" ]; then
        SEEN_KEY[$img]=1
        IMAGE_KEYS+=("$img")
    fi
done < "$LOADER/emu/emulators.txt"
[ ${#PROG_NAMES[@]} -gt 0 ] || die "no emulators listed in emu/emulators.txt"

# --- Categories (optional) ---------------------------------------------------
# Format: <category_name>;<image_key>;<config_file>; an empty config_file is the
# options row and has no list behind it. Each config file uses the emulators.txt
# format and ships alongside it; its artwork lives one level down, in each
# theme's Categories/ subfolder.
CAT_KEYS=()
cat_count=0
if [ -f "$LOADER/emu/categories.txt" ]; then
    cp "$LOADER/emu/categories.txt" "$DEST/categories.txt"
    while IFS=';' read -r name img cfg || [ -n "${name:-}" ]; do
        [ -z "${name:-}" ] && continue
        [[ "$name" == \#* ]] && continue
        img="$(printf '%s' "${img:-}" | tr -d '[:space:]')"
        cfg="$(printf '%s' "${cfg:-}" | tr -d '[:space:]')"
        [ -n "$img" ] && CAT_KEYS+=("$img")
        cat_count=$((cat_count + 1))

        [ -z "$cfg" ] && continue        # the options row
        if [ ! -f "$LOADER/emu/$cfg" ]; then
            warn "categories.txt names '$cfg' for category '$name' but emu/$cfg does not exist — that category will report itself empty"
            continue
        fi
        cp "$LOADER/emu/$cfg" "$DEST/$cfg"
        echo "  pack $cfg  (category '$name')"

        # A category may only name programs the master list also carries: the
        # build and this packer both work from emulators.txt, so a program
        # listed only in a category file would never have a UF2 to launch.
        # Its artwork key may differ from the master list's (Handheld shows the
        # SMS/GG emulator as Game Gear), so collect it for the artwork pass.
        while IFS=';' read -r cprog cimg _rest || [ -n "${cprog:-}" ]; do
            [ -z "${cprog:-}" ] && continue
            [[ "$cprog" == \#* ]] && continue
            cprog="$(printf '%s' "$cprog" | tr -d '[:space:]')"
            cimg="$(printf '%s' "${cimg:-}" | tr -d '[:space:]')"
            if [ -n "$cimg" ] && [ -z "${SEEN_KEY[$cimg]+x}" ]; then
                SEEN_KEY[$cimg]=1
                IMAGE_KEYS+=("$cimg")
            fi
            found=0
            for p in "${PROG_NAMES[@]}"; do
                [ "$p" = "$cprog" ] && { found=1; break; }
            done
            (( found )) || warn "$cfg lists '$cprog', which is not in emulators.txt — it will never be built or packed"
        done < "$LOADER/emu/$cfg"
    done < "$LOADER/emu/categories.txt"
    echo "  pack categories.txt ($cat_count category/categories)"
fi

# --- Per-board binaries ------------------------------------------------------
packed=0
missing=0
empty=0
boards=0
for hwdir in "$LOADER/emu/"[0-9] "$LOADER/emu/"[0-9][0-9]; do
    [ -d "$hwdir" ] || continue
    hw="$(basename "$hwdir")"
    have_any=0

    for prog in "${PROG_NAMES[@]}"; do
        app="$hwdir/${prog}.uf2"
        if [ ! -f "$app" ]; then
            # Not every emulator builds for every board (excluded combinations,
            # Doom's five boards); that is normal, so only note it.
            echo "  --   HW=$hw $prog: no UF2"
            missing=$((missing + 1))
            continue
        fi
        # A 0-byte UF2 is a failed build that looks like a successful one until
        # the board refuses to boot. Never ship it.
        if [ ! -s "$app" ]; then
            warn "HW=$hw $prog: ${prog}.uf2 is empty (0 bytes)"
            empty=$((empty + 1))
            continue
        fi

        mkdir -p "$DEST/$hw"
        cp "$app" "$DEST/$hw/${prog}.uf2"
        echo "  pack HW=$hw $prog.uf2"
        packed=$((packed + 1))
        have_any=1
    done
    (( have_any )) && boards=$((boards + 1))
done

[ "$packed" -gt 0 ] || die "nothing to pack: no non-empty UF2s under $LOADER/emu/<HW_CONFIG>/ (run build_emulators.sh first)"
if [ "$empty" -gt 0 ]; then
    die "$empty UF2(s) were empty (0 bytes) — refusing to build an archive that ships a broken build"
fi

# --- Menu artwork ------------------------------------------------------------
# Preconverted .444/.555 caches ship in preference to anything else: the .png/.jpg
# sources are ~30x larger and shipping both would roughly double the archive.
#
# But a key with no cache would otherwise have no image on the card at all, and
# the loader can only convert what is there — so for those, and only those, the
# source image ships instead and the first boot converts it.
#
# Sources are looked up by image_key from emulators.txt and the category files
# rather than globbed:
# theme folders also hold unused icons (2600.png, gba.png, recent.png, ...) and
# alternates (md-alt.png, sms_gg_alt.png). Globbing would ship those and, worse,
# make the loader convert them at boot — it converts every image in every theme,
# which is the expensive path.
asset_count=0
src_count=0
for theme in "$LOADER/emu/assets/themes/"[0-9]; do
    [ -d "$theme" ] || continue
    tnum="$(basename "$theme")"
    mkdir -p "$DEST/assets/themes/$tnum"
    for ext in 444 555; do
        for src in "$theme/"*."$ext"; do
            base="$(basename "$src")"
            case "$base" in
                *" copy."*) continue ;;
            esac
            cp "$src" "$DEST/assets/themes/$tnum/$base"
            asset_count=$((asset_count + 1))
        done
    done

    for key in "${IMAGE_KEYS[@]}"; do
        # Either cache is enough for the loader to render; it regenerates the
        # other on first boot.
        if [ -s "$theme/$key.444" ] || [ -s "$theme/$key.555" ]; then
            continue
        fi
        packed_src=0
        for ext in png jpg jpeg; do
            if [ -s "$theme/$key.$ext" ]; then
                cp "$theme/$key.$ext" "$DEST/assets/themes/$tnum/$key.$ext"
                echo "  pack theme $tnum $key.$ext  (no .444/.555 cache; converted on first boot)"
                src_count=$((src_count + 1))
                packed_src=1
                break
            fi
        done
        # Theme 0 is the documented fallback for every other theme, so a key it
        # cannot render at all is worth flagging. Partial non-zero themes are by
        # design (README: "Incomplete themes are fine") and stay quiet.
        if [ "$packed_src" -eq 0 ] && [ "$tnum" = 0 ]; then
            warn "theme 0 has no artwork for '$key' (no .444/.555 and no .png/.jpg) — it will show as a black tile"
        fi
    done

    # Category artwork, same rules one level down. Skipped entirely on a card
    # without categories.txt.
    [ ${#CAT_KEYS[@]} -gt 0 ] || continue
    [ -d "$theme/Categories" ] || continue
    mkdir -p "$DEST/assets/themes/$tnum/Categories"
    for ext in 444 555; do
        for src in "$theme/Categories/"*."$ext"; do
            base="$(basename "$src")"
            case "$base" in
                *" copy."*) continue ;;
            esac
            cp "$src" "$DEST/assets/themes/$tnum/Categories/$base"
            asset_count=$((asset_count + 1))
        done
    done
    for key in "${CAT_KEYS[@]}"; do
        if [ -s "$theme/Categories/$key.444" ] || [ -s "$theme/Categories/$key.555" ]; then
            continue
        fi
        packed_src=0
        for ext in png jpg jpeg; do
            if [ -s "$theme/Categories/$key.$ext" ]; then
                cp "$theme/Categories/$key.$ext" "$DEST/assets/themes/$tnum/Categories/$key.$ext"
                echo "  pack theme $tnum Categories/$key.$ext  (no .444/.555 cache; converted on first boot)"
                src_count=$((src_count + 1))
                packed_src=1
                break
            fi
        done
        if [ "$packed_src" -eq 0 ] && [ "$tnum" = 0 ]; then
            warn "theme 0 has no category artwork for '$key' — it will show as a black tile"
        fi
    done
done
echo "  pack $asset_count theme asset(s), $src_count uncached source image(s)"

ss_count=0
if [ -d "$LOADER/emu/assets/screensaver" ]; then
    mkdir -p "$DEST/assets/screensaver"
    for ext in 444 555; do
        for src in "$LOADER/emu/assets/screensaver/"*."$ext"; do
            base="$(basename "$src")"
            case "$base" in
                *" copy."*) continue ;;
            esac
            cp "$src" "$DEST/assets/screensaver/$base"
            ss_count=$((ss_count + 1))
        done
    done
fi
echo "  pack $ss_count screensaver sprite(s)"

# --- updateAll ---------------------------------------------------------------
# The arcade ROM and game data installer travels with the card, in updateAll/
# next to emu/:
# updateAll.exe for Windows, and the equivalent scripts for everything else.
UA_SRC="$LOADER/updateAll"
if [ -d "$UA_SRC" ]; then
    mkdir -p "$STAGE/updateAll"
    ua_count=0
    for f in README.md updateAll.json updateAll.py updateAll.ps1; do
        if [ -f "$UA_SRC/$f" ]; then
            cp "$UA_SRC/$f" "$STAGE/updateAll/$f"
            ua_count=$((ua_count + 1))
        else
            warn "updateAll/$f not found — not packed"
        fi
    done
    if [ -s "$UA_SRC/win/build/updateAll.exe" ]; then
        cp "$UA_SRC/win/build/updateAll.exe" "$STAGE/updateAll/updateAll.exe"
        ua_count=$((ua_count + 1))
    else
        warn "updateAll/win/build/updateAll.exe is not built (updateAll/win/build.sh) — the archive ships the updateAll scripts without it"
    fi
    echo "  pack $ua_count updateAll file(s)"
fi

# --- ld2pico and ngotool -----------------------------------------------------
# The Dragon's Lair laserdisc converter and the Neo Geo converter travel with the
# card too, in ld2pico/ and ngotool/ next to emu/. Only the Windows programs ship;
# without its program a folder is left out, since its README alone would only point
# elsewhere.
pack_program() {
    local dir="$1" exe="$2" src="$LOADER/$1" count=1
    if [ ! -s "$src/build/$exe" ]; then
        warn "$dir/build/$exe is not there (build_emulators.sh -z downloads it) — the archive ships without $dir"
        return 0
    fi
    mkdir -p "$STAGE/$dir"
    cp "$src/build/$exe" "$STAGE/$dir/$exe"
    if [ -f "$src/README.md" ]; then
        cp "$src/README.md" "$STAGE/$dir/README.md"
        count=2
    else
        warn "$dir/README.md not found — not packed"
    fi
    echo "  pack $count $dir file(s)"
}
pack_program ld2pico ld2pico.exe
pack_program ngotool ngoTool.exe

# --- Zip it ------------------------------------------------------------------
rm -f "$OUT_ZIP"
mkdir -p "$(dirname "$OUT_ZIP")"
make_zip "$STAGE" "$OUT_ZIP"
[ -s "$OUT_ZIP" ] || die "zip produced no output at $OUT_ZIP"

entries=$(find "$STAGE" -type f | wc -l)
raw_bytes=$(du -sb "$STAGE" | cut -f1)
zip_bytes=$(stat -c%s "$OUT_ZIP")
echo
echo "Packed $packed file(s) across $boards board(s); $missing expected-but-absent combination(s)."
printf "Archive: %s\n" "$OUT_ZIP"
printf "         %s entries, %s MiB raw -> %s MiB compressed (%s)\n" \
    "$entries" \
    "$(awk -v b="$raw_bytes" 'BEGIN{printf "%.1f", b/1048576}')" \
    "$(awk -v b="$zip_bytes" 'BEGIN{printf "%.1f", b/1048576}')" \
    "$ZIP_IMPL"
