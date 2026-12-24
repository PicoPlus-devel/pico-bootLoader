#!/usr/bin/env python3
"""An entry of "data" in updateAll/updateAll.json, made from the zip it installs.

    tools/updateall_data_entry.py ZIP --id ID --name NAME --set SET --url URL \\
        --destination DIR [--strip PREFIX] [--config updateAll/updateAll.json]

Every file of ZIP under PREFIX (all files when PREFIX is not given) becomes a
line of "files", named by its path below PREFIX, with its size and CRC32, as
updateAll identifies it. Without --config the entry is printed; with --config
it replaces the entry of the same id in that file's "data" list, or is added at
the end of the list, in the layout of the file. The file is checked to read as
JSON, with the new entry in it, before it is written.

Example, the carousel pictures of the first pico-neogeo release. From v0.2 on they are
a metadata pack instead, which tools/metadata_packs.py writes:

    tools/updateall_data_entry.py ../pico-neogeo/metadata/NeoGeoMetadata.zip \\
        --id neogeo_pictures --name "Neo Geo pictures" \\
        --set "carousel pictures of picoNeoGeo v0.1" \\
        --url https://github.com/PicoPlus-devel/pico-neogeo/releases/download/v0.1/NeoGeoMetadata.zip \\
        --destination /metadata/neogeo/images/128 --strip Metadata/neogeo/images/128/ \\
        --config updateAll/updateAll.json
"""
import argparse
import json
import sys
import zipfile

INDENT = "    "  # an entry of "data", as the file lays them out


def entry_files(zip_path, strip):
    files = []
    with zipfile.ZipFile(zip_path) as zf:
        for info in zf.infolist():
            if info.is_dir():
                continue
            name = info.filename.replace("\\", "/")
            if strip:
                if not name.lower().startswith(strip.lower()):
                    continue
                name = name[len(strip):]
            parts = name.split("/")
            if not name or any(p in ("", ".", "..") for p in parts) or any(ord(c) > 127 for c in name):
                sys.exit(f"{zip_path}: unsafe file name {info.filename}")
            files.append((name, info.file_size, f"{info.CRC:08x}"))
    if not files:
        sys.exit(f"{zip_path}: no files" + (f" under {strip}" if strip else ""))
    return sorted(files)


def entry_text(a, files):
    """The entry in the layout of updateAll.json: one line a file, the columns aligned."""
    head = {"id": a.id, "name": a.name, "set": a.set, "url": a.url, "destination": a.destination}
    out = [INDENT + "{"]
    out += [f"{INDENT}  {json.dumps(k)}: {json.dumps(v)}," for k, v in head.items()]
    out.append(f'{INDENT}  "files": [')
    wname = max(len(json.dumps(n)) for n, _, _ in files) + 1
    wsize = max(len(str(s)) for _, s, _ in files) + 1
    for i, (n, s, c) in enumerate(files):
        line = (f'{INDENT}    {{ "name": {(json.dumps(n) + ",").ljust(wname)} '
                f'"size": {(str(s) + ",").ljust(wsize)} "crc": "{c}" }}')
        out.append(line + ("," if i + 1 < len(files) else ""))
    out.append(f"{INDENT}  ]")
    out.append(INDENT + "}")
    return "\n".join(out)


def into_config(path, a, text):
    lines = open(path, encoding="utf-8").read().split("\n")
    try:
        start = lines.index('  "data": [')
    except ValueError:
        sys.exit(f'{path}: no "data" list')
    end = next(i for i in range(start + 1, len(lines)) if lines[i].startswith("  ]"))
    # the entries of the list: from "    {" to "    }" or "    },"
    blocks, i = [], start + 1
    while i < end:
        if lines[i] == INDENT + "{":
            j = next(k for k in range(i, end) if lines[k] in (INDENT + "}", INDENT + "},"))
            blocks.append((i, j))
            i = j + 1
        else:
            i += 1
    new = text.split("\n")
    mine = [b for b in blocks if f'{INDENT}  "id": {json.dumps(a.id)},' in lines[b[0]:b[1] + 1]]
    if mine:
        i, j = mine[0]
        comma = lines[j].endswith(",")
        lines[i:j + 1] = new[:-1] + [new[-1] + ("," if comma else "")]
        what = "replaced"
    else:
        i, j = blocks[-1]
        lines[j] = INDENT + "},"
        lines[j + 1:j + 1] = new
        what = "added"
    result = "\n".join(lines)
    cfg = json.loads(result)  # still JSON, with the entry as made
    got = [d for d in cfg["data"] if d["id"] == a.id]
    if len(got) != 1 or got[0] != json.loads(text):
        sys.exit(f"{path}: the entry did not come out as made; nothing written")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(result)
    return what


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("zip")
    ap.add_argument("--id", required=True)
    ap.add_argument("--name", required=True)
    ap.add_argument("--set", required=True)
    ap.add_argument("--url", required=True)
    ap.add_argument("--destination", required=True)
    ap.add_argument("--strip", default="", help="the folder in the zip that becomes the destination")
    ap.add_argument("--config", help="updateAll.json to put the entry into, instead of printing it")
    a = ap.parse_args()
    if a.strip and not a.strip.endswith("/"):
        a.strip += "/"
    files = entry_files(a.zip, a.strip)
    text = entry_text(a, files)
    if not a.config:
        print(text)
        return
    what = into_config(a.config, a, text)
    distinct = len({(s, c) for _, s, c in files})
    print(f"{a.config}: {a.id} {what}, {len(files)} files ({distinct} different), "
          f"{sum(s for _, s, _ in files)} bytes")


if __name__ == "__main__":
    main()
