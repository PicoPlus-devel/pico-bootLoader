#!/usr/bin/env python3
"""The "packs" list of updateAll.json: the metadata zip of each emulator, from its release.

    tools/metadata_packs.py [--config updateAll/updateAll.json] [--check DIR] [--only GB,NES]

Each emulator attaches its metadata zip, such as PicoNesMetadata.zip, to its
releases. For each one this takes the newest release that holds it (drafts and
prereleases left out) and makes its entry: the URL of the zip in that release,
its size, and the SHA-256 that GitHub gives for it. The entry pins that release,
so a newer metadata zip only reaches updateAll when this is run again.

Without --config it prints the list; with it, it replaces the list in that file,
or adds it before "bios", and keeps the rest of the file as it is. With --only as
well, only the entries of those systems are replaced, or added at the end:

    tools/metadata_packs.py --config updateAll/updateAll.json --only NEOGEO

--check DIR compares the zips in DIR, such as the upload folder of the build
server, with the releases, and checks what updateAll asks of a pack: every file
under the folder of its entry, with a safe ASCII name. Nothing is written then.

GITHUB_TOKEN, when set, is sent with the requests to GitHub's API, which otherwise
allows 60 an hour.
"""
import argparse
import hashlib
import json
import os
import re
import sys
import urllib.request
import zipfile

OWNER = "PicoPlus-devel"
# The system, the emulator's repository, its zip, and the name in updateAll. The folder on
# the card is /Metadata/<system>, unless a fifth field names it: the zip of the Neo Geo
# fills two folders there, neogeo and neogeocd.
SYSTEMS = [
    ("GB", "pico-peanutGB", "GBMetadata.zip", "Game Boy metadata"),
    ("MD", "pico-genesisPlus", "GenesisPlusMetadata.zip", "Genesis metadata"),
    ("NES", "pico-infonesPlus", "PicoNesMetadata.zip", "NES metadata"),
    ("O2E", "pico-pacPlus", "O2EMetadata.zip", "Videopac metadata"),
    ("PCE", "pico-pcePlus", "PCEMetadata.zip", "PC Engine metadata"),
    ("SMS", "pico-smsplus", "SMSPlusMetadata.zip", "Master System metadata"),
    ("SNES", "pico-snesPlus", "SNESMetadata.zip", "SNES metadata"),
    ("NGP", "pico-ngpPlus", "NGPMetadata.zip", "Neo Geo Pocket metadata"),
    ("NEOGEO", "pico-neogeo", "NeoGeoMetadata.zip", "Neo Geo metadata", "/Metadata"),
]


def api(path):
    req = urllib.request.Request(f"https://api.github.com/{path}",
                                 headers={"User-Agent": "metadata_packs (pico-bootLoader)",
                                          "Accept": "application/vnd.github+json"})
    if os.environ.get("GITHUB_TOKEN"):
        req.add_header("Authorization", f"Bearer {os.environ['GITHUB_TOKEN']}")
    with urllib.request.urlopen(req, timeout=30) as r:
        return json.load(r)


def entry(system, repo, asset, name, folder=None):
    """The entry for the newest release of repo that holds asset."""
    for rel in api(f"repos/{OWNER}/{repo}/releases?per_page=30"):
        if rel.get("draft") or rel.get("prerelease"):
            continue
        for a in rel.get("assets", []):
            if a.get("name") != asset or a.get("state") != "uploaded":
                continue
            digest = a.get("digest") or ""
            if not re.fullmatch(r"sha256:[0-9a-f]{64}", digest):
                sys.exit(f"{repo} {rel['tag_name']}: GitHub gives no SHA-256 for {asset}")
            return {"id": f"metadata_{system.lower()}", "name": name,
                    "set": f"box art and game information, {repo} {rel['tag_name']}",
                    "url": a["browser_download_url"], "size": a["size"],
                    "sha256": digest[7:], "folder": folder or f"/Metadata/{system}"}
    sys.exit(f"{repo}: no release holds {asset}")


def bad_name(part):
    return not part or part in (".", "..") or any(c in part for c in '/\\:*?"<>|')


def check(folder, e):
    """What updateAll asks of the zip, and that it is the one in the release."""
    path = os.path.join(folder, e["url"].rsplit("/", 1)[1])
    if not os.path.isfile(path):
        return f"{path}: not there"
    if os.path.getsize(path) != e["size"]:
        return f"{path}: {os.path.getsize(path)} bytes, the release has {e['size']}"
    digest = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            digest.update(chunk)
    if digest.hexdigest() != e["sha256"]:
        return f"{path}: not the zip of the release (SHA-256)"
    prefix = [p.lower() for p in e["folder"].strip("/").split("/")]
    files = size = 0
    with zipfile.ZipFile(path) as z:
        for info in z.infolist():
            name = info.filename
            parts = name.rstrip("/").split("/")
            if any(ord(c) > 127 for c in name) or any(bad_name(p) for p in parts):
                return f"{path}: unsafe name {name!r}"
            inside = [p.lower() for p in parts[:len(prefix)]] == prefix
            if name.endswith("/"):
                if not inside and [p.lower() for p in parts] != prefix[:len(parts)]:
                    return f"{path}: folder {name} outside {e['folder']}"
                continue
            if not inside or len(parts) == len(prefix):
                return f"{path}: {name} outside {e['folder']}"
            files += 1
            size += info.file_size
    return f"{os.path.basename(path)}: the release's zip, {files} files, {size // 1048576} MB, all in {e['folder']}"


def write_packs(path, packs):
    """Replaces the "packs" list of updateAll.json, or adds it before "bios"."""
    with open(path, encoding="utf-8") as f:
        text = f.read()
    lines = ['  "packs": [']
    for i, p in enumerate(packs):
        keys = list(p)
        lines.append("    {")
        lines += [f"      {json.dumps(k)}: {json.dumps(p[k])}" + ("," if k != keys[-1] else "") for k in keys]
        lines.append("    }" + ("," if i < len(packs) - 1 else ""))
    lines.append("  ],")
    block = "\n".join(lines) + "\n"
    m = re.search(r'^  "packs": \[\n.*?^  \],\n', text, re.M | re.S)
    if m:
        text = text[:m.start()] + block + text[m.end():]
    elif '\n  "bios": [\n' in text:
        text = text.replace('\n  "bios": [\n', "\n" + block + '  "bios": [\n', 1)
    else:
        sys.exit(f"{path}: no \"bios\" list to put \"packs\" before")
    cfg = json.loads(text)
    if cfg.get("packs") != packs:
        sys.exit(f"{path}: the new list did not come out as made")
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--config", help="updateAll.json to write the list into")
    ap.add_argument("--check", metavar="DIR", help="compare the zips in DIR with the releases")
    ap.add_argument("--only", default="", help="these systems only, separated with commas")
    a = ap.parse_args()
    only = {s.strip().upper() for s in a.only.split(",") if s.strip()}
    unknown = only - {s[0] for s in SYSTEMS}
    if unknown:
        ap.error(f"unknown system: {', '.join(sorted(unknown))}")
    packs = [entry(*s) for s in SYSTEMS if not only or s[0] in only]
    if a.check:
        problems = 0
        for e in packs:
            msg = check(a.check, e)
            problems += "the release's zip" not in msg
            print(msg)
        sys.exit(1 if problems else 0)
    if a.config:
        made = packs
        if only:  # the other entries stay as they are
            with open(a.config, encoding="utf-8") as f:
                packs = json.load(f).get("packs", [])
            for e in made:
                at = next((i for i, p in enumerate(packs) if p["id"] == e["id"]), len(packs))
                packs[at:at + 1] = [e]
        write_packs(a.config, packs)
        for p in made:
            print(f"{p['id']:14} {p['url']}  {p['size']} bytes")
    else:
        print(json.dumps({"packs": packs}, indent=2))


if __name__ == "__main__":
    main()
