"""Make the page titles in the style of Jeremy's redrawn font (a mod: Titles_test.o2r).

Every title is built from the letters of the redrawn 4x font (MainFont, Borg 28, in Lettering_mod.o2r): cut from it,
sized and set on the original title's baseline, then given the fill and the outline below. Nothing is drawn freehand.
The ROM supplies only each original title's size and picture format; none of its pictures are copied.

    python3 tools/port/make_titles.py <version> [--rom baserom.us.z64] [--font build/dev44/mods/Lettering_mod.o2r]
                                      [--out build/dev44/mods/Titles_test.o2r]

Run from the repo's root. A preview of every title is written to out/titles/sheet.png (the colours as the game shows
them), and each title at 4x to out/titles/. Needs Pillow.
"""
import argparse
import json
import os
import struct
import zipfile

from PIL import Image, ImageChops, ImageFilter

ROM_SHA1 = "f80e135e7e962308f51bb9f7600b25213549c688"
BORG_LISTING, BORG_FILES = 0x1F89C50, 0xE7260   # (the ROM's Borg table and its files' start)
CHAR_TABLE = 0x800E4AE0 - 0x7FFFF400 + 32       # (struct_unk_.textIndexies: a character's cell in MainFont)
FONT_ROWS, FONT_COLS = 46, 3

# ── The titles ──────────────────────────────────────────────────────────────────────────────────────────────────
# (name, Borg, text). The parchment titles are drawn in colour (CI8 originals become RGBA32); CAMP, JOURNAL and HUNT
# are white with a grey outline (IA8), coloured by the game like the originals.
TITLES = [
    ("TitleBuy", 231, "BUY"), ("TitleInventory", 233, "INVENTORY"), ("TitleSell", 235, "SELL"),
    ("TitleSkills", 236, "SKILLS"), ("TitleSpells", 237, "SPELLS"), ("TitleStats", 238, "STATS"),
    ("TitleTrain", 239, "TRAIN"), ("TitleTreasure", 240, "TREASURE"),
    ("TitleCamp", 221, "CAMP"), ("TitleJournal", 230, "JOURNAL"),
    ("TitleHunt", 20000, "HUNT"),   # (a picture only a mod has: port/mods.h, PORT_PICTURE_HUNT; port/hunt.cpp)
]
# The gold menu titles (RGBA32 originals with a copper fill and a purple glow): (name, Borg, text)
GOLD_TITLES = [
    ("TitleMenui", 242, "MENU"),   # (PAUSE, 254, and OPTIONS, 253, are never shown)
    ("LoadGameTitle", 241, "LOAD GAME"),
    ("TitleEnterName", 249, "ENTER NAME"),
    ("SaveGameTitle", 255, "SAVE GAME"),
    ("TitleTheater", 256, "THEATER"),
]
# The option pages' headings, pictures only a mod has (port/mods.h: PORT_PICTURE_HEADINGS on, in this order); each
# as wide as its word, GOLD_HEADING_H tall
GOLD_HEADINGS = ["AUDIO", "GRAPHICS", "CONTROLS", "BATTLE", "RULES", "HELPERS", "GAME", "AUTOSAVES"]
GOLD_HEADINGS_FIRST = 20001
GOLD_HEADING_H, GOLD_HEADING_BASE = 22, 19
GOLD_FIRST, GOLD_REST, GOLD_BASE = 17, 12.5, 20   # (the originals' first letter is 19 px, the rest 14, on row 21)
GOLD_STOPS = [(0.0, (190, 120, 84)), (0.5, (150, 90, 62)), (0.8, (98, 59, 42)), (1.0, (54, 32, 24))]   # top to bottom
GOLD_LIGHT = (232, 176, 128)   # the highlight on each stroke's top-left edge
GOLD_LIGHT_DEPTH = 6           # (how far into the stroke, in 4x pixels)
GOLD_RIM, GOLD_GLOW = (60, 36, 52), (128, 80, 176)
FIRST, REST = 11, 8.5        # letter heights in game pixels: the first letter, the rest
BASE = {221: 14, 230: 14, 20000: 14, 237: 14.8, 238: 14.8}   # the baseline (game pixels from the top); else 15
SCALE = {237: 0.72, 238: 0.72}   # (STATS, SPELLS: as small as SKILLS and INVENTORY, which the port draws at 72%)
SIZE = {20000: (5, 36, 17)}      # format, width, height where there is no original (HUNT)
FILL, RIM = (134, 78, 66), (98, 52, 44)   # the parchment titles' letters and their outline (a little darker)
GAP = 4                      # between letters, in 4x pixels


# ── The ROM ─────────────────────────────────────────────────────────────────────────────────────────────────────
def nrv2b(src, outsize):
    out = bytearray()
    st = {"pos": 0, "bits": 0, "left": 0}

    def bit():
        if st["left"] == 0:
            st["bits"] = src[st["pos"]]
            st["pos"] += 1
            st["left"] = 8
        b = (st["bits"] >> 7) & 1
        st["bits"] = (st["bits"] << 1) & 0xFF
        st["left"] -= 1
        return b

    def num():
        v = 1
        while True:
            v = v * 2 + bit()
            if bit():
                return v

    last = 1
    while True:
        while bit():
            out.append(src[st["pos"]])
            st["pos"] += 1
        d = num()
        if d == 2:
            d = last
        else:
            d = ((d - 3) << 8) | src[st["pos"]]
            st["pos"] += 1
            if d == 0xFFFFFFFF or d >= 0xFFFFFF00:
                break
            d += 1
            last = d
        c = bit() * 2 + bit()
        if c == 0:
            c = num() + 2
        c += 2 if d > 0xD00 else 1
        for _ in range(c):
            out.append(out[-d])
        if len(out) >= outsize:
            break
    return bytes(out[:outsize])


def borg(rom, i):
    t, comp, cs, us, off = struct.unpack(">hhIII", rom[BORG_LISTING + 8 + i * 16:BORG_LISTING + 24 + i * 16])
    d = rom[BORG_FILES + off:BORG_FILES + off + cs]
    return nrv2b(d, us) if comp == 2 else d


# ── The font ────────────────────────────────────────────────────────────────────────────────────────────────────
class Font:
    def __init__(self, b8, table):
        f, w, h, k, _, off = struct.unpack(">HHHHII", b8[:16])
        self.W, self.H, self.k = w * k, h * k, k
        px = b8[off:off + self.W * self.H * 2]
        self.raw = [(px[2 * i], px[2 * i + 1]) for i in range(self.W * self.H)]
        self.img = Image.new("LA", (self.W, self.H))
        self.img.putdata(self.raw)
        self.cw, self.ch = self.W // FONT_COLS, self.H // FONT_ROWS
        self.table = table

    def glyph(self, c):
        idx = self.table[ord(c) - 32]
        if idx == 0x2B:
            return None
        x0, y0 = (idx // FONT_ROWS) * self.cw, (idx % FONT_ROWS) * self.ch
        width = 0
        for x in range(self.cw):
            if any(self.raw[(y0 + y) * self.W + x0 + x] != (0, 0) for y in range(self.ch)):
                width = x + 1
        width = -(-width // self.k) * self.k
        g = self.img.crop((x0, y0, x0 + max(width, self.k), y0 + self.ch)).convert("RGBA")
        bb = g.getbbox()
        return g.crop(bb) if bb else g


def styled(font, text, W, H, first, rest, base):
    parts = []
    big = True   # (each word's first letter: the big one)
    for c in text:
        if c == " ":   # (a space: half a small letter's height)
            parts.append(Image.new("RGBA", (round(4 * rest * 0.5), 1), (0, 0, 0, 0)))
            big = True
            continue
        g = font.glyph(c)
        h = 4 * (first if big else rest)
        big = False
        parts.append(g.resize((max(1, round(g.width * h / g.height)), round(h)), Image.LANCZOS))
    gap = GAP
    total = sum(p.width for p in parts) + gap * (len(parts) - 1)
    if total > W * 0.96:   # (too long for its picture: narrower)
        s = W * 0.96 / total
        parts = [p.resize((max(1, round(p.width * s)), p.height), Image.LANCZOS) for p in parts]
        gap = round(gap * s)
        total = sum(p.width for p in parts) + gap * (len(parts) - 1)
    im = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    x, y = (W - total) // 2, round(base * 4)
    for p in parts:
        im.alpha_composite(p, (x, y - p.height))
        x += p.width + gap
    return im


def hard(v):   # (crisp edges)
    return 0 if v < 70 else (255 if v > 150 else int((v - 70) * 255 / 80))


def layers(draft, erode):
    a0 = draft.getchannel("A").point(hard)
    a = a0.filter(ImageFilter.MinFilter(erode)).filter(ImageFilter.GaussianBlur(0.6)).point(hard)   # (thinner)
    ring = a0.filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.GaussianBlur(0.8)).point(lambda v: int(v * 0.85))
    return a, ring


def coloured(draft, erode, fill=FILL, rim=RIM):
    a, ring = layers(draft, erode)
    out = Image.new("RGBA", a.size, (0, 0, 0, 0))
    o = Image.new("RGBA", a.size, rim + (255,))
    o.putalpha(ring)
    out.alpha_composite(o)
    f = Image.new("RGBA", a.size, fill + (255,))
    f.putalpha(a)
    out.alpha_composite(f)
    return out


def gold(draft, erode, top, bottom):
    """The copper fill, top to bottom of the small letters (the first letter's top: the lightest), a thin dark rim
    and the purple glow round it."""
    a, ring = layers(draft, erode)
    W, H = a.size
    glow = a.filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(3)).point(lambda v: min(255, int(v * 1.1)))
    out = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    g = Image.new("RGBA", (W, H), GOLD_GLOW + (255,))
    g.putalpha(glow)
    out.alpha_composite(g)
    r = Image.new("RGBA", (W, H), GOLD_RIM + (255,))
    r.putalpha(ring)
    out.alpha_composite(r)
    fill = Image.new("RGBA", (W, H))
    rows = []
    for y in range(H):
        t = min(1.0, max(0.0, (y - top) / max(1, bottom - top)))
        for (t0, c0), (t1, c1) in zip(GOLD_STOPS, GOLD_STOPS[1:]):
            if t <= t1:
                u = (t - t0) / (t1 - t0)
                rows.append(tuple(round(c0[i] + (c1[i] - c0[i]) * u) for i in range(3)) + (255,))
                break
    fill.putdata([rows[y] for y in range(H) for _ in range(W)])
    fill.putalpha(a)
    out.alpha_composite(fill)
    d = GOLD_LIGHT_DEPTH   # (lit from the top left: where the letter's edge faces up and left)
    edge = ImageChops.subtract(a, ImageChops.offset(a, d, d)).filter(ImageFilter.GaussianBlur(1.5))
    edge = ImageChops.multiply(edge, a).point(lambda v: int(v * 0.75))
    hl = Image.new("RGBA", (W, H), GOLD_LIGHT + (255,))
    hl.putalpha(edge)
    out.alpha_composite(hl)
    return out


def ia8(draft, erode):   # white letters, a grey outline: darker than the letters once the game colours them
    a, ring = layers(draft, erode)
    W, H = a.size
    A, R = a.load(), ring.load()
    px = bytearray()
    for y in range(H):
        for x in range(W):
            if A[x, y] > 0:
                i, al = 255, max(A[x, y], R[x, y])
            else:
                i, al = 150, R[x, y]
            px.append((i & 0xF0) | (al >> 4))
    return bytes(px)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("version")
    ap.add_argument("--rom", default="baserom.us.z64")
    ap.add_argument("--font", default="build/dev44/mods/Lettering_mod.o2r")
    ap.add_argument("--out", default="build/dev44/mods/Titles_test.o2r")
    args = ap.parse_args()
    rom = open(args.rom, "rb").read()
    font = Font(zipfile.ZipFile(args.font).read("borg/28.b8"), rom[CHAR_TABLE:CHAR_TABLE + 108])
    os.makedirs("out/titles", exist_ok=True)
    files = []
    sheet = Image.new("RGBA", (720, 80 * ((len(TITLES) + 1) // 2)), (205, 180, 140, 255))
    gsheet = Image.new("RGBA", (960, 110 * len(GOLD_TITLES)), (40, 32, 48, 255))   # (the original, then the new)
    hsheet = Image.new("RGBA", (960, 100 * ((len(GOLD_HEADINGS) + 1) // 2)), (40, 32, 48, 255))
    with zipfile.ZipFile(args.out, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("manifest.json", json.dumps({"author": "Jeremy Wilcox",
                                                "description": "Page titles in the redrawn font's style.",
                                                "name": "Titles", "version": args.version}, indent=2))
        for n, (name, b, text) in enumerate(TITLES):
            f0, w, h = SIZE.get(b) or struct.unpack(">HHH", borg(rom, b)[:6])
            W, H = w * 4, h * 4
            s = SCALE.get(b, 1)
            erode = 3 if b in SCALE else 5   # (smaller letters: thinned less)
            draft = styled(font, text, W, H, FIRST * s, REST * s, BASE.get(b, 15))
            look = coloured(draft, erode)
            if f0 == 4:
                data = struct.pack(">HHHHII", 1, w, h, 4, 0, 16) + look.tobytes()
            else:
                data = struct.pack(">HHHHII", 5, w, h, 4, 0, 16) + ia8(draft, erode)
            look.save(f"out/titles/{name}_4x.png")
            z.writestr(f"borg/{b}.b8", data)
            files.append({"borg": b, "bytes": len(data), "name": name + ", 4x", "path": f"borg/{b}.b8", "type": 8})
            sheet.alpha_composite(look, ((n % 2) * 360, (n // 2) * 80 + 4))
        for n, (name, b, text) in enumerate(GOLD_TITLES):
            orig = borg(rom, b)
            f0, w, h, _, _, off = struct.unpack(">HHHHII", orig[:16])
            W, H = w * 4, h * 4
            draft = styled(font, text, W, H, GOLD_FIRST, GOLD_REST, GOLD_BASE)
            look = gold(draft, 5, (GOLD_BASE - GOLD_REST) * 4, GOLD_BASE * 4)
            data = struct.pack(">HHHHII", 1, w, h, 4, 0, 16) + look.tobytes()
            look.save(f"out/titles/{name}_4x.png")
            z.writestr(f"borg/{b}.b8", data)
            files.append({"borg": b, "bytes": len(data), "name": name + ", 4x", "path": f"borg/{b}.b8", "type": 8})
            was = Image.frombytes("RGBA", (w, h), orig[off:off + w * h * 4]).resize((W, H), Image.NEAREST)
            gsheet.alpha_composite(was, (8, n * 110 + 6))
            gsheet.alpha_composite(look, (480, n * 110 + 6))
        for n, text in enumerate(GOLD_HEADINGS):
            b = GOLD_HEADINGS_FIRST + n
            H = GOLD_HEADING_H * 4
            wide = styled(font, text, 4 * 400, H, GOLD_FIRST, GOLD_REST, GOLD_HEADING_BASE)
            x0, _, x1, _ = wide.getbbox()
            w = -(-(x1 - x0) // 4) + 6   # (3 game px each side for the glow)
            W = w * 4
            draft = styled(font, text, W, H, GOLD_FIRST, GOLD_REST, GOLD_HEADING_BASE)
            look = gold(draft, 5, (GOLD_HEADING_BASE - GOLD_REST) * 4, GOLD_HEADING_BASE * 4)
            data = struct.pack(">HHHHII", 1, w, GOLD_HEADING_H, 4, 0, 16) + look.tobytes()
            name = "Heading" + text.capitalize()
            look.save(f"out/titles/{name}_4x.png")
            z.writestr(f"borg/{b}.b8", data)
            files.append({"borg": b, "bytes": len(data), "name": name + ", 4x", "path": f"borg/{b}.b8", "type": 8})
            hsheet.alpha_composite(look, ((n % 2) * 480 + 8, (n // 2) * 100 + 6))
        z.writestr("amann/mod.json", json.dumps({"files": files, "format": 1,
                                                 "game": "Aidyn Chronicles: The First Mage (US Rev 1)",
                                                 "made_for": "ship-of-amann", "made_with": "tools/port/make_titles.py",
                                                 "rom_sha1": ROM_SHA1}, indent=2))
    sheet.convert("RGB").save("out/titles/sheet.png")
    gsheet.convert("RGB").save("out/titles/gold.png")
    hsheet.convert("RGB").save("out/titles/headings.png")
    print(f"{args.out}: {len(files)} titles")


if __name__ == "__main__":
    main()
