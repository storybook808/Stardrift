"""Generate 4bpp tiles, palettes, fonts and tables for Stardrift as gfx.h.
The pixel art comes from the web version (art.json, extracted from its index.html)."""
import sys, math, json, os

ART = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "art.json")))

def rgb15(h):
    h = h.lstrip("#")
    if len(h) == 3: h = "".join(c * 2 for c in h)
    r, g, b = int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16)
    return (r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10)

def pad16(p): return (list(p) + ["000000"] * 16)[:16]

# ---------------------------------------------------------------- BG palettes
# Index 4 is the text colour of each bank; 7/8 panel and border; 9/10 bars.
BG0 = ["05030f", "3a4a7a", "ffffff", "6fe3ff", "ffd84a", "ff8a3a", "8090c0",
       "141c3c", "5a6ab0", "56e0ff", "1c2850", "24306a", "3a2a10", "2a1a3a"]
def bgv(c, **kw):
    b = list(BG0); b[4] = c
    for k, v in kw.items(): b[int(k[1:])] = v
    return b
BGP = [bgv("ffd84a"), bgv("aab4d0"), bgv("ff3b3b", i9="ff3b3b", i10="2a0a14"), bgv("6fe3ff"),
       bgv("ff7090", i9="ff7090"), bgv("ffe066", i9="ffe066"), bgv("f4f6ff"), bgv("7d88b8"),
       bgv("c070ff", i9="c070ff"), bgv("ff8a2a", i9="ff8a2a", i10="2a0a14"), bgv("c0ff70", i9="c0ff70", i10="2a0a14"),
       bgv("3a4a7a")]

# ---------------------------------------------------------------- OBJ palettes
P0 = ['#000', '#4a4f63', '#9aa3b8', '#f4f6ff', '#56d8ff', '#ff8a2a', '#ffe066', '#ff3b3b', '#5a3a22', '#8a5a36',
      '#b88658', '#2a8cff', '#a01830', '#ff7090']
def var(base, **kw):
    p = list(base)
    for k, v in kw.items(): p[int(k[1:])] = v
    return p
P1 = var(P0, i8='#2a3040', i9='#4a5670', i10='#7a8aa8')
PW = ['#000'] + ['#ffffff'] * 15
PG = var(P0, i4='#ffe066', i11='#ff8a2a')
PE = var(P0, i7='#ffe066', i12='#ff8a2a', i13='#fff2a0')
PSp = var(P0, i8='#3a2050', i9='#6a3a8a', i10='#a070c0')
PSh = var(P0, i7='#56d8ff', i12='#2a5aa0', i13='#bff6ff')
PH = var(P0, i7='#c0ff70', i6='#ffffff', i12='#3a8a30', i13='#6ad04a', i8='#2a1238', i9='#5a2470', i10='#8a3aa0')
PD = var(P0, i1='#2a2e3a', i2='#6a7080', i3='#ffb070', i4='#ff3b3b', i7='#ff8a2a', i12='#a01830')
RELIC_COL = ['#ff3b3b', '#bff6ff', '#ff8a2a', '#a070c0', '#2a8cff', '#ffe066', '#b88658', '#6ad04a', '#ffffff', '#56d8ff']
POWER_COL = ['#ff8a2a', '#2a8cff', '#a070c0', '#ff3b3b']
P9 = ['#000'] + RELIC_COL + POWER_COL + ['#ffffff']                     # relics and power-ups
P10 = ['#000', '#4a4f63', '#6a3a8a', '#f0d0ff', '#c070ff', '#8a5aaa', '#ffffff', '#e0a0ff']   # relic cache
PICE = ['#000'] + ['#7ab8d8', '#9ad0e8', '#d8f4ff', '#bff6ff', '#c8e8f8', '#e8fcff', '#ffffff', '#8ab0c8',
                   '#a8c8e0', '#c0e0f0', '#9ad8f8', '#6a98c0', '#e0f8ff', '#ffffff', '#ffffff']   # frozen
# effects: affix colours 1-5, white 6, vortex 7-9, disc 10-12, cryo 13-14
PFX = ['#000', '#ffe066', '#9aa3b8', '#ff3b3b', '#c070ff', '#56d8ff', '#ffffff', '#a050ff', '#e0b0ff', '#100e1c',
       '#c8d0e0', '#7a8399', '#3a3e4a', '#56d8ff', '#bff6ff', '#2a8cff']

# Icons for the new upgrades (12x12 in a 16x16 cell), two shared banks
ICONS = ART["ICONS"]
icon_banks = [["#000"], ["#000"]]
icon_bank_of = {"wake": 0, "cryo": 0, "vortex": 0, "razor": 1, "amp": 1, "fuel": 1}
def icon_index(bank, col):
    b = icon_banks[bank]
    if col not in b: b.append(col)
    assert len(b) <= 16, b
    return b.index(col)
icon_grids = {}
for k, v in ICONS.items():
    bank = icon_bank_of[k]
    g = [[0] * 16 for _ in range(16)]
    for y, r in enumerate(v["rows"]):
        for x, ch in enumerate(r):
            if ch != ".": g[y + 2][x + 2] = icon_index(bank, v["pal"][int(ch) - 1])
    icon_grids[k] = g

# ---------------------------------------------------------------- tiles
def grid_rows(rows, size, remap=None):
    g = [[0] * size for _ in range(size)]
    for y, r in enumerate(rows[:size]):
        for x, c in enumerate(r[:size]):
            if c == ".": continue
            v = int(c, 16)
            if remap: v = remap.get(v, v)
            g[y][x] = v
    return g

def mirror(half, size, yoff=0):
    rows = ["." * size] * yoff + [h + h[::-1] for h in half]
    rows += ["." * size] * (size - len(rows))
    return rows[:size]

def flip_v(g): return g[::-1]

def split_tiles(g):
    n = len(g) // 8
    return [[g[ty*8+y][tx*8:tx*8+8] for y in range(8)] for ty in range(n) for tx in range(n)]

def words(t):
    out = []
    for row in t:
        w = 0
        for x, px in enumerate(row): w |= (px & 15) << (4 * x)
        out.append(w)
    return out

def blank(c=0): return [[c]*8 for _ in range(8)]

obj = []
T = {}
def add(name, g):
    T[name] = len(obj); obj.extend(split_tiles(g))
def addart(name, key, size, remap=None): add(name, grid_rows(ART[key], size, remap))

addart("SHIP", "ship", 16); addart("ROCK", "rock", 16); addart("DRONE", "drone", 16)
addart("BOOM", "boom", 16); addart("BULLET", "bullet", 8); addart("MISSILE", "missile", 8)
addart("ORB", "orb", 8); addart("GEM", "gem", 8); addart("SPARK", "spark", 8)
add("BOSS", grid_rows(mirror(ART["BOSS_HALF"], 32, 3), 32))
add("HIVE", grid_rows(mirror(ART["HIVE_HALF"], 32, 3), 32))
add("DREAD", grid_rows(mirror(ART["DREAD_HALF"], 32, 2), 32))
addart("CRATE", "crate", 16); addart("SCRAP", "scrap", 8)
addart("EBULLET", "ebullet", 8); addart("LASER", "laser", 8)
addart("SHARD", "shard", 8); addart("WING", "wing", 8); addart("ZAP", "zap", 8)
addart("MINE", "mine", 8)
addart("MINE_RED", "mine", 8, {7: 12, 3: 7})          # armed blink (P0 dark red / red)
add("BULLET_DOWN", flip_v(grid_rows(ART["bullet"], 8)))
add("DART", grid_rows(mirror(ART["DART_HALF"], 16), 16))
add("TURRET", grid_rows(mirror(ART["TURRET_HALF"], 16), 16))
add("CACHE", grid_rows(ART["crate"], 16))                                   # bank 10
add("CACHE_B", grid_rows(ART["crate"], 16, {2: 5, 3: 6, 4: 7}))
T["RELIC"] = len(obj)
for k in range(10): obj.extend(split_tiles(grid_rows(ART["relic"], 8, {4: 1 + k, 3: 15})))
T["POWER"] = len(obj)
for k in range(4): obj.extend(split_tiles(grid_rows(ART["orb"], 8, {3: 11 + k, 4: 15})))

def fill(size, fn):
    return [[fn(x, y) for x in range(size)] for y in range(size)]
# dashed ring (radius 11) in a 32x32 box, one per colour of the effects bank
T["RING"] = len(obj)
for col in range(1, 7):
    def ring(x, y, col=col):
        dx, dy = x - 15.5, y - 15.5
        d = math.hypot(dx, dy)
        if abs(d - 11) > 0.6: return 0
        a = math.atan2(dy, dx)
        return col if int((a + math.pi) / (2 * math.pi) * 14) % 2 == 0 else 0
    obj.extend(split_tiles(fill(32, ring)))
# Bulwark shield ring (radius 30) as a 64x64 sprite drawn with affine double size off: use 4 32x32 quarters
def big_ring(x, y):
    d = math.hypot(x - 31.5, y - 31.5)
    return 6 if abs(d - 29.5) < 1.0 else 5 if abs(d - 28) < 0.7 else 0
add("BIGRING", fill(64, big_ring))
# small effect dots (8x8), P0 colours unless noted
def dot(cols):
    def f(x, y):
        d = math.hypot(x - 3.5, y - 3.5)
        for r, c in cols:
            if d <= r: return c
        return 0
    return fill(8, f)
add("FIRE0", dot([(1.2, 3), (2.4, 6), (3.6, 5)]))      # hottest, biggest
add("FIRE1", dot([(1.2, 6), (2.6, 5)]))
add("FIRE2", dot([(1.0, 5), (2.0, 12)]))
add("FIRE3", dot([(1.2, 12)]))
add("BEAMDOT", dot([(0.8, 3), (1.8, 4)]))
add("BOLTDOT", dot([(0.8, 3), (1.8, 11)]))
add("LANEDOT", dot([(1.0, 7)]))
add("MOTE", dot([(1.0, 8)]))                           # FX bank
add("MOTE2", dot([(1.0, 9)]))
add("VCORE", dot([(2.5, 9), (3.6, 7)]))
def disc(spin):
    def f(x, y):
        dx, dy = x - 3.5, y - 3.5; d = math.hypot(dx, dy)
        if d <= 1.0: return 12
        if d <= 2.8: return 10
        a = (math.atan2(dy, dx) + spin) % (math.pi / 2)
        if d <= 4.0 and a < math.pi / 4: return 11
        return 0
    return fill(8, f)
add("DISC0", disc(0)); add("DISC1", disc(math.pi / 4))
add("SPARKW", dot([(1.5, 3), (2.5, 6)]))
# ultimate charge pip for the HUD is BG; skins:
T["SKIN"] = len(obj)
skin_pals = []
classic_pal = list(P0) + ['#ffffff']
obj.extend(split_tiles(grid_rows(ART["ship"], 16)))
skin_pals.append(classic_pal)
for s in ART["SKINS"]:
    g = [[0] * 16 for _ in range(16)]
    for y, r in enumerate(s["rows"]):
        for x, ch in enumerate(r):
            if ch != ".": g[y][x] = int(ch, 36)
    obj.extend(split_tiles(g))
    skin_pals.append(["#000"] + s["pal"])
T["ICON"] = len(obj)
for k in ["wake", "cryo", "vortex", "razor", "amp", "fuel"]: obj.extend(split_tiles(icon_grids[k]))
assert len(obj) <= 1024, len(obj)

OBJ_PALS = [P0, P1, PW, PG, PE, PSp, PSh, PH, PD, P9, P10, P0, PICE, PFX, icon_banks[0], icon_banks[1]]

# ---------------------------------------------------------------- BG tiles and fonts
FONT = {
 'A':["01110","10001","10001","11111","10001","10001","10001"], 'B':["11110","10001","10001","11110","10001","10001","11110"],
 'C':["01110","10001","10000","10000","10000","10001","01110"], 'D':["11110","10001","10001","10001","10001","10001","11110"],
 'E':["11111","10000","10000","11110","10000","10000","11111"], 'F':["11111","10000","10000","11110","10000","10000","10000"],
 'G':["01110","10001","10000","10111","10001","10001","01111"], 'H':["10001","10001","10001","11111","10001","10001","10001"],
 'I':["01110","00100","00100","00100","00100","00100","01110"], 'J':["00111","00010","00010","00010","00010","10010","01100"],
 'K':["10001","10010","10100","11000","10100","10010","10001"], 'L':["10000","10000","10000","10000","10000","10000","11111"],
 'M':["10001","11011","10101","10101","10001","10001","10001"], 'N':["10001","11001","10101","10011","10001","10001","10001"],
 'O':["01110","10001","10001","10001","10001","10001","01110"], 'P':["11110","10001","10001","11110","10000","10000","10000"],
 'Q':["01110","10001","10001","10001","10101","10010","01101"], 'R':["11110","10001","10001","11110","10100","10010","10001"],
 'S':["01111","10000","10000","01110","00001","00001","11110"], 'T':["11111","00100","00100","00100","00100","00100","00100"],
 'U':["10001","10001","10001","10001","10001","10001","01110"], 'V':["10001","10001","10001","10001","10001","01010","00100"],
 'W':["10001","10001","10001","10101","10101","11011","10001"], 'X':["10001","10001","01010","00100","01010","10001","10001"],
 'Y':["10001","10001","01010","00100","00100","00100","00100"], 'Z':["11111","00001","00010","00100","01000","10000","11111"],
 '0':["01110","10001","10011","10101","11001","10001","01110"], '1':["00100","01100","00100","00100","00100","00100","01110"],
 '2':["01110","10001","00001","00010","00100","01000","11111"], '3':["11110","00001","00001","01110","00001","00001","11110"],
 '4':["00010","00110","01010","10010","11111","00010","00010"], '5':["11111","10000","11110","00001","00001","10001","01110"],
 '6':["00110","01000","10000","11110","10001","10001","01110"], '7':["11111","00001","00010","00100","01000","01000","01000"],
 '8':["01110","10001","10001","01110","10001","10001","01110"], '9':["01110","10001","10001","01111","00001","00010","01100"],
 ':':["00000","01100","01100","00000","01100","01100","00000"], '-':["00000","00000","00000","11111","00000","00000","00000"],
 '!':["00100","00100","00100","00100","00100","00000","00100"], '>':["01000","00100","00010","00001","00010","00100","01000"],
 '<':["00010","00100","01000","10000","01000","00100","00010"],
 '+':["00000","00100","00100","11111","00100","00100","00000"], '%':["11001","11010","00010","00100","01000","01011","10011"],
 '/':["00001","00010","00010","00100","01000","01000","10000"], '.':["00000","00000","00000","00000","00000","01100","01100"],
 '?':["01110","10001","00001","00010","00100","00000","00100"], "'":["00100","00100","01000","00000","00000","00000","00000"],
 '*':["00100","10101","01110","11111","01110","10101","00100"],     # star (mastery)
 '#':["11111","11111","11111","11111","11111","11111","11111"],     # solid block
 '=':["00000","11111","00000","00000","11111","00000","00000"],
}
for ch, bits in {'(':'00010001000100001000010000010000010', ')':'01000001000001000010000100010001000',
                 ',':'00000000000000000000011000010001000'}.items():
    FONT[ch] = [bits[i*5:i*5+5] for i in range(7)]
CHARS = " " + "".join(FONT)

def star(pts):
    t = blank()
    for x, y, c in pts: t[y][x] = c
    return t
def glyph(rows, fg, bg):
    t = blank(bg)
    for y, r in enumerate(rows):
        for x, ch in enumerate(r):
            if ch == "1": t[y][x+1] = fg
    return t

bg = [blank(),
      star([(3,4,1)]), star([(5,2,6)]), star([(2,5,2)]),
      star([(4,2,3),(3,3,3),(4,3,2),(5,3,3),(4,4,3)]), star([(1,1,1),(6,6,6)])]
PANEL = len(bg); bg.append(blank(7))
BORDER_H = len(bg); t = blank(7); t[0] = [8]*8; bg.append(t)
BORDER_B = len(bg); t = blank(7); t[7] = [8]*8; bg.append(t)
FONT_BASE = len(bg)
for ch in CHARS: bg.append(glyph(FONT.get(ch, ["00000"]*7), 4, 0))
FONT_PANEL = len(bg)
for ch in CHARS: bg.append(glyph(FONT.get(ch, ["00000"]*7), 4, 7))
FONT_SEL = len(bg)          # highlighted row background
for ch in CHARS: bg.append(glyph(FONT.get(ch, ["00000"]*7), 4, 11))
XPBAR = len(bg)
for k in range(9):
    t = blank()
    for y in range(2, 6):
        for x in range(8): t[y][x] = 9 if x < k else 10
    bg.append(t)
PBAR = len(bg)               # the same bar drawn on the panel colour
for k in range(9):
    t = blank(7)
    for y in range(2, 6):
        for x in range(8): t[y][x] = 9 if x < k else 10
    bg.append(t)
PIP = len(bg)
for c in (9, 1):     # rank pips: filled, empty (on panel colour)
    t = blank(7)
    for y in range(2, 6):
        for x in range(2, 6): t[y][x] = c
    bg.append(t)
# Big font: 5x7 glyphs at 2x, each character 2x2 tiles (transparent background)
BIG = len(bg)
BIGCHARS = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!:"
for ch in BIGCHARS:
    rows = FONT.get(ch, ["00000"] * 7)
    g = [[0] * 16 for _ in range(16)]
    for y, r in enumerate(rows):
        for x, c in enumerate(r):
            if c == "1":
                for dy in range(2):
                    for dx in range(2): g[1 + y * 2 + dy][2 + x * 2 + dx] = 4
    bg.extend(split_tiles(g))
assert len(bg) <= 512, len(bg)

lut = [0] * 128
for i, ch in enumerate(CHARS): lut[ord(ch)] = i
biglut = [0] * 128
for i, ch in enumerate(BIGCHARS): biglut[ord(ch)] = i
atan = [int(round(math.atan(i / 32) * 128 / math.pi)) for i in range(33)]
sine = [int(round(math.sin(2 * math.pi * i / 256) * 256)) for i in range(256)]

def arr(name, vals, ctype, fmt):
    return f"static const {ctype} {name}[{len(vals)}] = {{{','.join(fmt % v for v in vals)}}};\n"

o = ['#pragma once\n#include "types.h"\n']
o.append(arr("bg_pal", [rgb15(c) for b in BGP for c in pad16(b)], "u16", "0x%04X"))
o.append(arr("obj_pal", [rgb15(c) for b in OBJ_PALS for c in pad16(b)], "u16", "0x%04X"))
o.append(arr("skin_pal", [rgb15(c) for b in skin_pals for c in pad16(b)], "u16", "0x%04X"))
o.append(arr("bg_tiles", [w for t in bg for w in words(t)], "u32", "0x%08X"))
o.append(arr("obj_tiles", [w for t in obj for w in words(t)], "u32", "0x%08X"))
o.append(arr("char_lut", lut, "u8", "%d"))
o.append(arr("big_lut", biglut, "u8", "%d"))
o.append(arr("sin_tab", sine, "s16", "%d"))
o.append(arr("atan_tab", atan, "u8", "%d"))
o.append(f"#define BG_BANKS {len(BGP)}\n#define SKIN_N {len(skin_pals)}\n")
for k, v in dict(PANEL=PANEL, BORDER_H=BORDER_H, BORDER_B=BORDER_B, FONT_BASE=FONT_BASE, FONT_PANEL=FONT_PANEL,
                 FONT_SEL=FONT_SEL, XPBAR=XPBAR, PBAR=PBAR, PIP=PIP, BIG=BIG).items():
    o.append(f"#define T_{k} {v}\n")
for k, v in T.items(): o.append(f"#define S_{k} {v}\n")
o.append("static const char *const skin_names[SKIN_N] = {\"CLASSIC\"," + ",".join('"%s"' % s["name"] for s in ART["SKINS"]) + "};\n")
open(sys.argv[1], "w").write("".join(o))
print("obj tiles", len(obj), "bg tiles", len(bg), "icon banks", [len(b) for b in icon_banks])
