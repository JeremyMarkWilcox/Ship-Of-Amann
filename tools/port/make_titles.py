"""Make the page titles in the style of Jeremy's redrawn font (a mod: Titles_test.o2r).

Every title is built from the letters of the redrawn 4x font (MainFont, Borg 28, in Lettering_mod.o2r): cut from it,
sized and set on the original title's baseline, then given the fill and the outline below. Nothing is drawn freehand.
The ROM supplies only each original title's size and picture format; none of its pictures are copied.

    python3 tools/port/make_titles.py <version> [--rom baserom.us.z64] [--font build/dev44/mods/Lettering_mod.o2r]
                                      [--out build/dev44/mods/Titles_test.o2r]

Run from the repo's root. A preview of every title is written to out/titles/sheet.png (the colours as the game shows
them), and each title at 4x to out/titles/. Needs Pillow, and numpy and OpenCV for the party page.
"""
import argparse
import json
import glob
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
# The calendar map's city names (CI8 originals: a small black word and the town's dot). The dot is kept as it is (where
# the town is), the word is set again in the redrawn letters: (name, Borg, text, the word's box x0, y0, x1, y1 in game
# pixels (inclusive), the dot's box, how tall the letters are)
MARKERS = [
    ("CityMarkerErromon", 14268, "ERROMON", (0, 4, 29, 8), (23, 0, 25, 2), 5),
    ("CityMarkerGwernia", 14269, "GWERNIA", (4, 0, 31, 4), (0, 6, 2, 8), 5),
    ("CityMarkerSaiid", 14270, "PORT SAIID", (0, 0, 32, 4), (26, 6, 28, 8), 5),
    ("CityMarkerTalewok", 14271, "TALEWOK", (0, 0, 28, 4), (23, 6, 25, 8), 5),
    ("CityMarkerTerminor", 14272, "TERMINOR", (0, 0, 33, 3), (41, 1, 43, 3), 4),
    ("CityMarkerUgairt", 14273, "UGARIT", (0, 0, 20, 4), (22, 6, 24, 8), 5),
]
MARKER_INK = (26, 20, 18)
# The party page's background (Borg 217, Jeremy's HD redraw in Lettering_mod.o2r): its painted words erased (each
# replaced with parchment copied from the nearest clean stretch of the same page, its edges feathered) and set again in
# the redrawn letters, parchment-title style. (text: capitals big, small letters as small capitals; the box in 4x pixels
# round the old word; "R" right-aligned / "L" left-aligned on edge x (game px); the baseline; big and small heights;
# how wide it may be, in game px: narrower to fit, so HitPoints stays clear of the portraits' boxes)
# The calendar page's background (Borg 218, the ROM's; no HD redraw yet): scaled up 4x, its day numbers and the
# compass's N taken out (filled in from round them: the moons' discs stay) and set again in the redrawn letters, each
# number centred where the old one was, so the day marker (Calendar.cpp: 14 px squares) still frames it
CAL_BG = 218
CAL_GRID = (162, 68, 14)        # the first square's left and top, the squares' size (7 a row; day 1 in the 4th)
CAL_NUMBER_H, CAL_N_H = 7.0, 8.5   # the digits' and the N's height (game px)
CAL_N_BOX = (24, 161, 38, 173)     # round the old N
CAL_TINT = (128, 80, 56)           # (the old numbers' brown)
# where Calendar.cpp puts the day's black square (17 px): x = column * 14 + xOff + 160, y = row * 14 + 65; xOff -1 on
# these squares (row * 7 + column), else -2. The new numbers are centred in it (Jeremy, 2026-12-12)
CAL_MARKER_XOFF1 = {4, 8, 9, 11, 12, 13, 14, 15, 16, 17, 18, 21, 23, 26, 28, 29}
# Jeremy's quest icons (his drawings, as they are: 72 x 72 PNGs, 9 game px at 8x), when the files are there:
# pictures only a mod has (port/mods.h: PORT_PICTURE_QUEST_MAIN, _SIDE)
QUEST_ICONS = [("out/icons/quest_main.png", 20009, "QuestMain"), ("out/icons/quest_side.png", 20010, "QuestSide"),
               ("out/icons/rope_hp.png", 20011, "RopeHP"), ("out/icons/rope_stam.png", 20012, "RopeStamina"),
               ("out/icons/rope_ring.png", 20013, "RopeRing"),
               ("out/icons/rope_ring_broken.png", 20014, "RopeRingBroken"),
               # (2026-12-14) the same two turned a quarter (lying across the battle's upright health bars)
               ("out/icons/rope_ring.png", 20015, "BattleRing", 90),
               ("out/icons/rope_ring_broken.png", 20016, "BattleRingBroken", 90)]
HD_PICTURES = [("out/title_hd/TitleCard_4x.png", 259, "TitleCard"),   # (cleaned-up copies of the originals,
               ("out/title_hd/TitleCardShadow_4x.png", 260, "TitleCardShadow")]   # 4x; packed if present)
PARTY_BG = 217
PARTY_BG_NEW = "out/pages/00217_PauseBGStats_NEW.jpg"   # (Jeremy, 2026-12-15) a whole new page: used when present (its
                                                         # own HitPoints, Level, Gold; Details set in the font)
PARTY_TINT = (0x82, 0x50, 0x50)   # (COLOR_RED1: the page's own text)
PARTY_WORDS = [
    ("HitPoints", (640, 122, 872, 174), "R", 216.0, 48.5, 6.8, 6.8, 56),   # (down to its numbers' line; 20% smaller: Jeremy)
    ("Level", (734, 207, 870, 258), "C", 0, 63.25, 6.8, 6.8, 40),   # ("C": centred on HitPoints' middle, Jeremy)
    ("Gold:", (740, 262, 868, 313), "C", 0, 77.0, 6.8, 6.8, 40),
    ("Details", (930, 838, 1106, 884), "L", 248.25, 214.25, 6.0, 6.0, 34),   # (as "Level": Jeremy, 2026-12-12; 6 right
    # and 4 up, on the shop hint's line: 2026-12-14, the key cap with it in BigAssMenu.cpp)
]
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

    def set_glyph(self, c):
        """The letter as it sits on the font's line: its own width, the cell's full height (digits that hang below the
        line keep hanging), and the line's place in the cell (the bottom of H)."""
        idx = self.table[ord(c) - 32]
        x0, y0 = (idx // FONT_ROWS) * self.cw, (idx % FONT_ROWS) * self.ch
        g = self.img.crop((x0, y0, x0 + self.cw, y0 + self.ch)).convert("RGBA")
        bb = g.getbbox()
        g = g.crop((bb[0], 0, bb[2], self.ch))
        if not hasattr(self, "line"):
            h = self.table[ord("H") - 32]
            hx, hy = (h // FONT_ROWS) * self.cw, (h % FONT_ROWS) * self.ch
            self.line = self.img.crop((hx, hy, hx + self.cw, hy + self.ch)).getbbox()[3]
        return g, self.line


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


def ci8_image(d):
    f, w, h, _, pal, off = struct.unpack(">HHHHII", d[:16])
    p = [struct.unpack(">H", d[pal + 2 * i:pal + 2 * i + 2])[0] for i in range(256)]
    c = [((v >> 11 & 31) * 255 // 31, (v >> 6 & 31) * 255 // 31, (v >> 1 & 31) * 255 // 31, 255 if v & 1 else 0) for v in p]
    im = Image.new("RGBA", (w, h))
    im.putdata([c[d[off + i]] for i in range(w * h)])
    return im


def marker(font, orig, text, box, dot, tall):
    """The town's dot from the original (4x, as it was), the name in the redrawn letters, all one height, left on the
    word's box and no wider than it."""
    W, H = orig.width * 4, orig.height * 4
    out = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = orig.crop((dot[0], dot[1], dot[2] + 1, dot[3] + 1)).resize(((dot[2] - dot[0] + 1) * 4, (dot[3] - dot[1] + 1) * 4), Image.NEAREST)
    out.alpha_composite(d, (dot[0] * 4, dot[1] * 4))
    parts = []
    for c in text:
        if c == " ":
            parts.append(Image.new("RGBA", (round(tall * 4 * 0.45), 1), (0, 0, 0, 0)))
            continue
        g = font.glyph(c)
        h = tall * 4
        parts.append(g.resize((max(1, round(g.width * h / g.height)), h), Image.LANCZOS))
    gap = 2
    total = sum(p.width for p in parts) + gap * (len(parts) - 1)
    room = (box[2] - box[0] + 1) * 4
    k = min(1.0, (room - 2) / total)   # (narrower to fit, the gaps too; 2 px spare for rounding)
    parts = [p.resize((max(1, int(p.width * k)), p.height), Image.LANCZOS) for p in parts]
    gap = gap * k
    word = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    x, base = float(box[0] * 4), (box[3] + 1) * 4
    for p in parts:
        word.alpha_composite(p, (int(x), base - p.height))
        x += p.width + gap
    a = word.getchannel("A").point(hard)
    ink = Image.new("RGBA", (W, H), MARKER_INK + (255,))
    ink.putalpha(a)
    out.alpha_composite(ink)
    return out


def erase_words(img):
    """The words in PARTY_WORDS' boxes gone: each filled from the clean stretch of the page that best matches the ring
    round it (no letters, lines or edges in it), brightness matched, the edges feathered."""
    import cv2
    import numpy as np
    im = np.array(img)
    rgb = im[:, :, :3].astype(np.float32)
    lum = rgb.mean(axis=2)
    H, W = lum.shape
    feature = cv2.dilate(((lum < 140) | (im[:, :, 3] < 250)).astype(np.uint8), np.ones((5, 5), np.uint8))
    out = rgb.copy()
    for _, (x0, y0, x1, y1), *_ in PARTY_WORDS:
        word = np.zeros((H, W), np.uint8)
        word[y0:y1, x0:x1] = lum[y0:y1, x0:x1] < 165
        word = cv2.dilate(word, np.ones((7, 7), np.uint8))
        ys, xs = np.nonzero(word)
        bx0, by0, bx1, by1 = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
        ring = (cv2.dilate(word, np.ones((15, 15), np.uint8)) - word).astype(bool)
        r = ring[by0 - 8:by1 + 8, bx0 - 8:bx1 + 8]
        a = rgb[by0 - 8:by1 + 8, bx0 - 8:bx1 + 8][r]
        best = None
        for dy in range(-120, 121, 4):
            for dx in range(-400, 401, 4):
                if abs(dx) < (bx1 - bx0) // 2 and abs(dy) < (by1 - by0):
                    continue
                sx0, sy0, sx1, sy1 = bx0 + dx - 8, by0 + dy - 8, bx1 + dx + 8, by1 + dy + 8
                if sx0 < 0 or sy0 < 0 or sx1 > W or sy1 > H or feature[sy0:sy1, sx0:sx1].any():
                    continue
                cost = float(((a - rgb[sy0:sy1, sx0:sx1][r]) ** 2).mean()) + 0.02 * dy * dy
                if best is None or cost < best[0]:
                    best = (cost, dx, dy)
        _, dx, dy = best
        m = np.clip(cv2.GaussianBlur(word.astype(np.float32), (0, 0), 3) * 1.6, 0, 1)[..., None]
        src = np.roll(np.roll(rgb, -dy, axis=0), -dx, axis=1)
        src = src + (rgb[ring].mean(axis=0) - src[ring].mean(axis=0))
        out = out * (1 - m) + src * m
    return Image.fromarray(np.dstack([np.clip(out, 0, 255).astype(np.uint8), im[:, :, 3]]))


def new_party_page(path):
    """Jeremy's new party page (any size, 4:3) at 4x, 1280 x 960: the black round the parchment see-through (the dark
    pixels joined to the picture's edge), its border softened a pixel."""
    import cv2
    import numpy as np
    rgb = np.asarray(Image.open(path).convert("RGB").resize((1280, 960), Image.LANCZOS))
    lum = rgb.astype(np.int32).sum(axis=2) // 3
    dark = np.pad((lum < 45).astype(np.uint8), 1, constant_values=1)   # (a dark frame: one fill reaches every edge)
    mask = np.zeros((dark.shape[0] + 2, dark.shape[1] + 2), np.uint8)
    cv2.floodFill(dark, mask, (0, 0), 2, flags=4)
    alpha = np.where(dark[1:-1, 1:-1] == 2, 0, 255).astype(np.uint8)
    alpha = cv2.GaussianBlur(alpha, (3, 3), 0.8)
    return Image.fromarray(np.dstack([rgb, alpha]).astype(np.uint8), "RGBA")


def party_word(font, size, text, align, edge, base, big, small, widest):
    # (Jeremy, 2026-12-12: "HitPoints", "Level", "Gold" are the font's own small letters after the capital, not small
    # capitals) every letter at the capitals' scale, so the small ones keep their own height; all-capital words
    # (DETAILS) at `small`
    caps = text.isupper()
    k = 4 * (small if caps else big) / font.glyph("H").height
    parts = []
    gap = GAP
    for c in text:
        g = font.glyph(c)
        parts.append(g.resize((max(1, round(g.width * k)), max(1, round(g.height * k))), Image.LANCZOS))
    total = sum(p.width for p in parts) + GAP * (len(parts) - 1)
    if total > widest * 4:
        k = widest * 4 / total
        parts = [p.resize((max(1, int(p.width * k)), p.height), Image.LANCZOS) for p in parts]
        total = sum(p.width for p in parts) + GAP * (len(parts) - 1)
    x = round(edge * 4) - total if align == "R" else round(edge * 4) - total // 2 if align == "C" else round(edge * 4)
    left = x / 4
    mid = (x + total / 2) / 4
    im = Image.new("RGBA", size, (0, 0, 0, 0))
    for p in parts:
        im.alpha_composite(p, (x, round(base * 4) - p.height))
        x += p.width + GAP
    return im, mid


def font_look(draft, tint):
    """As the game draws its font: the redrawn letters keep their own light middles and darker borders, coloured by
    `tint` (the page's text colour)."""
    r, g, b, a = draft.split()
    out = Image.merge("RGBA", (r.point(lambda v: v * tint[0] // 255), g.point(lambda v: v * tint[1] // 255),
                               b.point(lambda v: v * tint[2] // 255), a.point(hard)))
    return out


def calendar_page(font, rom):
    import cv2
    import numpy as np
    d = borg(rom, CAL_BG)
    f, w, h, _, pal, off = struct.unpack(">HHHHII", d[:16])
    small = ci8_image(d) if f == 4 else Image.frombytes("RGBA", (w, h), d[off:off + w * h * 4])
    a = np.array(small).astype(int)
    lum = a[:, :, :3].mean(axis=2)
    gx, gy, sq = CAL_GRID
    marks = np.zeros((h, w), np.uint8)
    cells = []   # (day, centre x, baseline) from the old numbers
    for day in range(1, 29):
        i = day + 2
        x0, y0 = gx + (i % 7) * sq, gy + (i // 7) * sq
        dark = (lum[y0:y0 + sq, x0:x0 + sq] < 165) & (a[y0:y0 + sq, x0:x0 + sq, 3] > 200)
        ys, xs = np.nonzero(dark)
        marks[y0:y0 + sq, x0:x0 + sq] |= dark.astype(np.uint8)
        cells.append((day, x0 + (xs.min() + xs.max() + 1) / 2, y0 + ys.max() + 1))
    nx0, ny0, nx1, ny1 = CAL_N_BOX
    ndark = (lum[ny0:ny1, nx0:nx1] < 165) & (a[ny0:ny1, nx0:nx1, 3] > 200)
    marks[ny0:ny1, nx0:nx1] |= ndark.astype(np.uint8)
    ys, xs = np.nonzero(ndark)
    n_cell = (nx0 + (xs.min() + xs.max() + 1) / 2, ny0 + ys.max() + 1)
    big = small.resize((w * 4, h * 4), Image.LANCZOS)
    b = np.array(big)
    mask = cv2.dilate(cv2.resize(marks * 255, (w * 4, h * 4), interpolation=cv2.INTER_NEAREST), np.ones((7, 7), np.uint8))
    rgb = cv2.inpaint(np.ascontiguousarray(b[:, :, :3]), mask, 7, cv2.INPAINT_TELEA)
    page = Image.fromarray(np.dstack([rgb, b[:, :, 3]]))
    page.save("out/titles/PauseBGMap_clean_4x.png")
    k = 4 * CAL_NUMBER_H / font.glyph("H").height
    layer = Image.new("RGBA", page.size, (0, 0, 0, 0))

    def put(text, cx, base, scale):
        # (on the font's own line: its old-style digits hang below it as drawn)
        parts = []
        for c in text:
            g, line = font.set_glyph(c)
            parts.append((g.resize((max(1, round(g.width * scale)), max(1, round(g.height * scale))), Image.LANCZOS),
                          round(line * scale)))
        gap = 1
        total = sum(p.width for p, _ in parts) + gap * (len(parts) - 1)
        x = round(cx * 4 - total / 2)
        for p, line in parts:
            layer.alpha_composite(p, (x, round(base * 4) - line))
            x += p.width + gap

    rows = {}
    for day, cx, base in cells:   # (one line a row: the old numbers' bottoms wander a pixel)
        r = (day + 2) // 7
        rows[r] = min(rows.get(r, 9999), base)
    for day, _, base in cells:
        i = day + 2
        cx = (i % 7) * 14 + (-1 if i in CAL_MARKER_XOFF1 else -2) + 160 + 17 / 2
        put(str(day), cx, rows[i // 7], k)
    put("N", n_cell[0], n_cell[1], 4 * CAL_N_H / font.glyph("N").height)
    page.alpha_composite(font_look(layer, CAL_TINT))
    return page, w, h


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
        letters = zipfile.ZipFile(args.font)
        if os.path.exists(PARTY_BG_NEW):   # (Jeremy, 2026-12-15: a new page; its words its own but Details)
            page = new_party_page(PARTY_BG_NEW)
            page.save("out/titles/PauseBGStats_new_4x.png")
            words = Image.new("RGBA", page.size, (0, 0, 0, 0))
            for text, _, align, edge, base, big, small, widest in PARTY_WORDS:
                if text == "Details":
                    im, _ = party_word(font, page.size, text, align, edge, base, big, small, widest)
                    words.alpha_composite(im)
            page.alpha_composite(font_look(words, PARTY_TINT))
            page.save("out/titles/PauseBGStats_4x.png")
            data = struct.pack(">HHHHII", 1, 320, 240, 4, 0, 16) + page.tobytes()
            z.writestr(f"borg/{PARTY_BG}.b8", data)
            files.append({"borg": PARTY_BG, "bytes": len(data), "name": "PauseBGStats, 4x (Jeremy's new page)",
                          "path": f"borg/{PARTY_BG}.b8", "type": 8})
        elif f"borg/{PARTY_BG}.b8" in letters.namelist():   # (Jeremy's HD page, its words set again)
            b8 = letters.read(f"borg/{PARTY_BG}.b8")
            _, w, h, k, _, off = struct.unpack(">HHHHII", b8[:16])
            page = Image.frombytes("RGBA", (w * k, h * k), b8[off:off + w * k * h * k * 4])
            clean = erase_words(page)
            clean.save("out/titles/PauseBGStats_clean_4x.png")
            words = Image.new("RGBA", page.size, (0, 0, 0, 0))
            first_mid = None
            for text, _, align, edge, base, big, small, widest in PARTY_WORDS:
                if align == "C":
                    edge = first_mid
                im, mid = party_word(font, page.size, text, align, edge, base, big, small, widest)
                if first_mid is None:
                    first_mid = mid
                words.alpha_composite(im)
            clean.alpha_composite(font_look(words, PARTY_TINT))   # (the font's own border: Jeremy, 2026-12-12)
            clean.save("out/titles/PauseBGStats_4x.png")
            data = struct.pack(">HHHHII", 1, w, h, k, 0, 16) + clean.tobytes()
            z.writestr(f"borg/{PARTY_BG}.b8", data)
            files.append({"borg": PARTY_BG, "bytes": len(data), "name": "PauseBGStats, 4x (Jeremy's, its words set again)",
                          "path": f"borg/{PARTY_BG}.b8", "type": 8})
        for path, b, name, *turn in QUEST_ICONS:
            if not os.path.exists(path):
                continue
            icon = Image.open(path).convert("RGBA")
            if turn:
                icon = icon.rotate(turn[0], expand=True)
            k = 8   # (any size and shape: centred on a canvas of whole game px at 8x)
            gw, gh = -(-icon.width // k), -(-icon.height // k)
            canvas = Image.new("RGBA", (gw * k, gh * k), (0, 0, 0, 0))
            canvas.alpha_composite(icon, ((gw * k - icon.width) // 2, (gh * k - icon.height) // 2))
            icon = canvas
            data = struct.pack(">HHHHII", 1, gw, gh, k, 0, 16) + icon.tobytes()
            z.writestr(f"borg/{b}.b8", data)
            files.append({"borg": b, "bytes": len(data), "name": name + f" (Jeremy's, {k}x)", "path": f"borg/{b}.b8", "type": 8})
        # Jeremy's redrawn pictures in place of the game's (out/icons/items/<borg>_<name>.png): any whole multiple of
        # the original's size (64x64 for a 16x16 icon: 4x)
        for path in sorted(glob.glob("out/icons/items/*.png")):
            stem = os.path.basename(path)[:-4]
            b, _, name = stem.partition("_")
            if not b.isdigit():
                continue
            b = int(b)
            _, ow, oh = struct.unpack(">HHH", borg(rom, b)[:6])
            pic = Image.open(path).convert("RGBA")
            k = pic.width // ow
            if k < 1 or pic.size != (ow * k, oh * k) or k > 8:
                print(f"{path}: {pic.size} is not a whole multiple (1-8) of {ow}x{oh}: skipped")
                continue
            data = struct.pack(">HHHHII", 1, ow, oh, k, 0, 16) + pic.tobytes()
            z.writestr(f"borg/{b}.b8", data)
            files.append({"borg": b, "bytes": len(data), "name": (name or str(b)) + f" (Jeremy's, {k}x)",
                          "path": f"borg/{b}.b8", "type": 8})
        for path, b, name in HD_PICTURES:
            if not os.path.exists(path):
                continue
            pic = Image.open(path).convert("RGBA")
            k = 4
            data = struct.pack(">HHHHII", 1, pic.width // k, pic.height // k, k, 0, 16) + pic.tobytes()
            z.writestr(f"borg/{b}.b8", data)
            files.append({"borg": b, "bytes": len(data), "name": name + f" ({k}x)", "path": f"borg/{b}.b8", "type": 8})
        cal, cw, ch = calendar_page(font, rom)
        cal.save("out/titles/PauseBGMap_4x.png")
        data = struct.pack(">HHHHII", 1, cw, ch, 4, 0, 16) + cal.tobytes()
        z.writestr(f"borg/{CAL_BG}.b8", data)
        files.append({"borg": CAL_BG, "bytes": len(data), "name": "PauseBGMap, 4x (its numbers set again)",
                      "path": f"borg/{CAL_BG}.b8", "type": 8})
        msheet = Image.new("RGBA", (400, 50 * len(MARKERS)), (214, 196, 168, 255))   # (the original, the new: on parchment)
        for n, (name, b, text, box, dot, tall) in enumerate(MARKERS):
            orig = ci8_image(borg(rom, b))
            look = marker(font, orig, text, box, dot, tall)
            data = struct.pack(">HHHHII", 1, orig.width, orig.height, 4, 0, 16) + look.tobytes()
            look.save(f"out/titles/{name}_4x.png")
            z.writestr(f"borg/{b}.b8", data)
            files.append({"borg": b, "bytes": len(data), "name": name + ", 4x", "path": f"borg/{b}.b8", "type": 8})
            msheet.alpha_composite(orig.resize((orig.width * 4, orig.height * 4), Image.NEAREST), (4, n * 50 + 6))
            msheet.alpha_composite(look, (200, n * 50 + 6))
        msheet = msheet.resize((msheet.width * 2, msheet.height * 2), Image.NEAREST)
        msheet.convert("RGB").save("out/titles/markers.png")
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
