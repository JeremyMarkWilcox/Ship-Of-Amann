"""The release's art mod: the two art mods in build/dev44/mods as one, for the zip (tools/port/package.ps1).

  python3 -I tools/port/make_release_mod.py

Reads Lettering_mod.o2r, then Titles_test.o2r (the order the game loads them in: a picture in both is taken from the
later one) and writes out/release/00_Ship_Of_Amann_Art.o2r. The 00 loads it before a player's own mods, so theirs win.
Only pictures go in (borg/<n>.b8); anything else in a source stops it. The version is CMakeLists.txt's. No packages needed.

The font's capital A loses the empty pixel after it ("Alaron" read "A laron", as the original's font does: Q51, Jeremy
2026-12-22). Only here: with the mod out, the game's own spacing.
"""
import json
import os
import re
import struct
import sys
import zipfile

SOURCES = ["build/dev44/mods/Lettering_mod.o2r", "build/dev44/mods/Titles_test.o2r"]
OUT = "out/release/00_Ship_Of_Amann_Art.o2r"
OWN = {"manifest.json", "amann/mod.json"}
FONT, FONT_COLS, FONT_ROWS = "borg/28.b8", 3, 46
CAPITAL_A = 63   # its cell in the font sheet (down the columns; the ROM's character table)


def tighten(font, cell):
    """The font sheet with the letter in `cell` one game pixel narrower, if that pixel is empty. A letter is as wide as its
    last pixel that isn't all zero (src/ui/Font.cpp, PortMeasureHDSheet): the empty ones are marked white with no alpha,
    and the last game pixel's marks are cleared."""
    form, width, height, k, _, start = struct.unpack(">HHHHII", font[:16])
    if form != 3:   # (IA16: a byte of grey, a byte of alpha)
        sys.exit(f"{FONT} has format {form}, not 3: stopped")
    w, h = width // FONT_COLS * k, height // FONT_ROWS * k
    left, top = cell // FONT_ROWS * w, cell % FONT_ROWS * h
    rows = [start + ((top + y) * width * k + left) * 2 for y in range(h)]
    wide = max(x for r in rows for x in range(w) if font[r + x * 2:r + x * 2 + 2] != b"\0\0") // k * k
    if any(font[r + x * 2 + 1] for r in rows for x in range(wide, wide + k)):
        return font   # (ink there: nothing to take away)
    out = bytearray(font)
    for r in rows:
        out[r + wide * 2:r + (wide + k) * 2] = bytes(2 * k)
    return bytes(out)


def main():
    os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
    with open("CMakeLists.txt", encoding="utf-8") as f:
        version = re.search(r"project\(ship-of-amann VERSION ([0-9.]+)", f.read()).group(1)
    pictures, entries, head = {}, {}, None
    for path in SOURCES:
        with zipfile.ZipFile(path) as z:
            mod = json.loads(z.read("amann/mod.json"))
            if mod.get("made_for") != "ship-of-amann":
                sys.exit(f"{path} is made for {mod.get('made_for')}: stopped")
            head = head or mod
            listed = {f["path"]: f for f in mod["files"]}
            for name in z.namelist():
                if name in OWN:
                    continue
                if not re.fullmatch(r"borg/\d+\.b8", name) or name not in listed:
                    sys.exit(f"{path}: {name} is not a listed picture: stopped")
                pictures[name] = z.read(name)
                entries[name] = listed[name]
    if FONT in pictures:
        pictures[FONT] = tighten(pictures[FONT], CAPITAL_A)
    order = sorted(pictures, key=lambda n: int(n[5:-3]))
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with zipfile.ZipFile(OUT, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("manifest.json", json.dumps({
            "author": "Jeremy Wilcox",
            "description": "Redrawn and cleaned-up menu art, icons and lettering. Take this file out of the mods "
                           "folder to see the game's own.",
            "name": "Ship Of Amann Art", "version": version}, indent=2))
        z.writestr("amann/mod.json", json.dumps({
            "files": [entries[n] for n in order], "format": head["format"], "game": head["game"],
            "made_for": "ship-of-amann", "made_with": "tools/port/make_release_mod.py",
            "rom_sha1": head["rom_sha1"]}, indent=2))
        for name in order:
            z.writestr(name, pictures[name])
    print(f"{OUT}: {len(order)} pictures, version {version}, {os.path.getsize(OUT) / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
