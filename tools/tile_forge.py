#!/usr/bin/env python3
"""Tile forge: paints the floor and wall tiles and builds assets/tiles.png (plus the Tiled tileset).

Every look is set by the numbers in the FLOORS list and the painter functions below: change a colour,
run  ./build.sh art  (or  python3 tools/tile_forge.py), and the game and Tiled both pick it up.

Atlas: 1024x1024, 28 cells per row, each cell 32x32 with a 2 px gutter (36 px stride), so the game can
draw tiles smoothed without neighbouring cells bleeding in. Cell index = row*28 + column, which is also
the tile id in Tiled.
  cells   0-447  floors: type f, variant v (0-7) is cell f*8+v   (room for 56 types)
  cells 448-503  solids (walls, props)
  cells 504-783  markings and clutter: see-through tiles drawn over the floor (road lines, drains, glass...)
Only ever add to the end of FLOORS / SOLIDS / MARKINGS, or saved levels will change.
"""
import os, numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TP, G, COLS = 32, 2, 28
STRIDE = TP + 2 * G
R = np.random.default_rng(2026)


def pnoise(sigma, n=TP):
    """Smooth noise that wraps at the tile edges (so tiles join without seams), 0..1."""
    f = np.fft.fft2(R.standard_normal((n, n)))
    k = np.fft.fftfreq(n)
    g = np.exp(-(k[None, :] ** 2 + k[:, None] ** 2) * (2 * np.pi * sigma) ** 2 / 2)
    o = np.real(np.fft.ifft2(f * g)); o -= o.min(); return o / max(o.max(), 1e-6)


def base(col, grain=0.12, blot=0.15, bs=4):
    c = np.array(col, np.float32) / 255
    return c * (1 - grain / 2 - blot / 2 + grain * R.random((TP, TP))[..., None] + blot * pnoise(bs)[..., None])


def grime(t, amt=0.12, s=2.0):
    m = np.clip((pnoise(s) - 0.6) * 2.5, 0, 1) * amt
    return t * (1 - m[..., None]) + np.array([0.15, 0.13, 0.1]) * m[..., None]


def tint(t, v):  # small brightness shift per variant breaks up repeats
    return t * (0.95 + 0.1 * ((v * 37) % 8) / 7)


YELLOW, WHITE = np.array([0.78, 0.64, 0.2]), np.array([0.8, 0.78, 0.7])
def mix(a, b, k): return a * (1 - k) + b * k

# ------------------------------------------------------------------ painters (each returns a 32x32x3 tile)
old = np.asarray(Image.open(os.path.join(ROOT, 'art-src', 'props32.png')).convert('RGBA'), np.float32) / 255
def oldcell(cx, cy): return old[cy * 32:cy * 32 + 32, cx * 32:cx * 32 + 32]

def arcade(v):   # the Light Lab carpet, from the original art
    t = oldcell(v % 4, 0)[..., :3]
    return np.flipud(t) if v >= 4 else t

def grey_tiles(v):
    t = base((176, 178, 172), 0.05, 0.08, 6)
    for y in (0, 16):
        for x in (0, 16): t[y:y + 16, x:x + 16] *= 0.94 + 0.1 * R.random()
    t[0] *= 0.7; t[16] *= 0.7; t[:, 0] *= 0.7; t[:, 16] *= 0.7
    return grime(t, 0.08)

def wood(v, col=(126, 88, 56)):
    t = base(col, 0.05, 0.05, 6)
    for py in range(0, TP, 8):
        t[py:py + 8] *= 0.86 + 0.24 * R.random()
        x = np.arange(TP); t[py:py + 8] *= (0.95 + 0.06 * np.sin(x * (0.25 + 0.2 * R.random()) + R.random() * 6))[None, :, None]
        t[py] *= 0.55
        t[py:py + 8, int(R.integers(0, TP))] *= 0.6          # plank end
    return grime(t, 0.06)

def concrete(v, stained=False):
    t = base((104, 104, 100), 0.28, 0.22, 4)
    if v == 3: t[:, 15:17] *= 0.65                         # expansion joint
    if stained and v % 2 == 0:
        m = pnoise(3); t *= (1 - 0.4 * np.clip((m - 0.62) * 4, 0, 1))[..., None]
    return grime(t, 0.15)

def kitchen(v):
    t = base((200, 200, 192), 0.04, 0.05, 6)
    for y in (0, 16):
        for x in (0, 16):
            if ((x + y) // 16) % 2: t[y:y + 16, x:x + 16] = mix(t[y:y + 16, x:x + 16], np.array([0.1, 0.1, 0.12]), 0.68)
    t[0] *= 0.75; t[16] *= 0.75; t[:, 0] *= 0.75; t[:, 16] *= 0.75
    return grime(t, 0.1)

def carpet(v, col):  return grime(base(col, 0.5, 0.2, 2), 0.08)
def lino(v):
    t = base((150, 140, 112), 0.08, 0.15, 4)
    for _ in range(18): y, x = R.integers(0, TP, 2); t[y, x] *= 0.7
    return grime(t, 0.12)

def bathroom(v):
    t = base((172, 200, 208), 0.05, 0.05, 6); t[::8] *= 0.72; t[:, ::8] *= 0.72; return grime(t, 0.06)

def asphalt(v):
    t = base((58, 60, 64), 0.35, 0.16, 3)
    t[R.random((TP, TP)) > 0.985] *= 1.6
    return grime(t, 0.15)

def road_dash(v, vertical=False):
    t = asphalt(v); t[14:18, 4:28] = mix(t[14:18, 4:28], WHITE, 0.75)
    return np.rot90(t) if vertical else t

def road_edge(v, rot):   # double yellow lines along the top edge, rotated for other sides
    t = asphalt(v); t[3:5] = mix(t[3:5], YELLOW, 0.7); t[7:9] = mix(t[7:9], YELLOW, 0.7)
    return np.rot90(t, rot)

def pavement(v):
    t = base((128, 126, 120), 0.1, 0.1, 5)
    for y in (0, 16):
        for x in (0, 16):
            t[y:y + 16, x:x + 16] *= 0.9 + 0.16 * R.random()
            if R.random() < 0.15: t[y + int(R.integers(3, 12)), x + 2:x + 14] *= 0.75   # crack
    t[0] *= 0.62; t[16] *= 0.7; t[:, 0] *= 0.62; t[:, 16] *= 0.7
    return grime(t, 0.12)

def kerb(v, rot):        # pavement with kerb stones on the bottom edge (road below), rotated for other sides
    t = pavement(v); k = base((168, 165, 158), 0.08, 0.1)[:7]
    k[0] *= 1.12; k[-1] *= 0.5
    for x in range(0, TP, 16): k[:, x] *= 0.7
    t[25:32] = k
    return np.rot90(t, rot)

def grass(v):
    t = base((52, 82, 40), 0.45, 0.3, 2.5)
    for _ in range(80): y, x = R.integers(0, TP, 2); t[y, x] *= 1.35
    return t

def cobbles(v):
    t = base((92, 90, 88), 0.1, 0.1, 5)
    for row in range(4):
        off = 4 if row % 2 else 0
        for c in range(-1, 4):
            x0, y0 = c * 8 + off, row * 8
            k = 0.8 + 0.35 * R.random()
            for y in range(y0, y0 + 8):
                for x in range(x0, x0 + 8):
                    if 0 <= x < TP:
                        e = min(x - x0, x0 + 7 - x, y - y0, y0 + 7 - y)
                        t[y, x] *= k * (0.55 if e == 0 else 0.85 if e == 1 else 1.0)
    return grime(t, 0.18)

def block_paving(v):
    t = base((150, 96, 76), 0.1, 0.1, 5)
    for by in range(0, TP, 8):
        for bx in range(0, TP, 16):
            o = 8 if (by // 8) % 2 else 0
            for x in (bx + o, bx + o + 15):
                t[by:by + 8, x % TP] *= 0.6
            t[by:by + 8, (bx + o) % TP:(bx + o) % TP + 16] *= 0.9 + 0.2 * R.random()
        t[by] *= 0.6
    return grime(t, 0.15)

def gravel(v):
    t = base((130, 122, 108), 0.6, 0.15, 2)
    for _ in range(70):
        y, x = R.integers(0, TP, 2); t[y, x] *= 0.55; t[(y + 1) % TP, x] *= 1.25
    return t

def mud(v):   return grime(base((76, 58, 40), 0.25, 0.35, 3), 0.25, 2.5)
def sand(v):  return base((196, 176, 132), 0.2, 0.15, 4)
def dead_grass(v): return base((110, 104, 58), 0.45, 0.3, 2.5)
def dirt_path(v):  return grime(base((116, 92, 66), 0.3, 0.25, 3), 0.15)

def asphalt_patched(v):
    t = asphalt(v); m = pnoise(5); patch = m > 0.55
    t[patch] = t[patch] * 0.75 + np.array([0.04, 0.04, 0.05])
    return t

def asphalt_cracked(v):
    t = asphalt(v); y = int(R.integers(6, 26)); x = 0
    while x < TP:
        t[y % TP, x] *= 0.35; t[(y + 1) % TP, x] *= 0.7
        x += 1; y += int(R.integers(-1, 2))
    return t

def parquet(v):
    t = base((150, 104, 62), 0.05, 0.05, 6)
    for by in range(0, TP, 8):
        for bx in range(0, TP, 8):
            blk = t[by:by + 8, bx:bx + 8]; blk *= 0.88 + 0.22 * R.random()
            if ((bx + by) // 8) % 2: blk[:, ::2] *= 0.94
            else: blk[::2] *= 0.94
            blk[0] *= 0.7; blk[:, 0] *= 0.7
    return grime(t, 0.06)

def office_carpet(v):
    t = base((92, 94, 98), 0.35, 0.1, 2)
    if v % 4 == 0: t[:, :] *= 0.97
    return grime(t, 0.08)

def terracotta(v):
    t = base((168, 92, 62), 0.08, 0.1, 5)
    for y in (0, 16):
        for x in (0, 16): t[y:y + 16, x:x + 16] *= 0.9 + 0.16 * R.random()
    t[0] = mix(t[0], np.array([0.55, 0.5, 0.45]), 0.6); t[16] = mix(t[16], np.array([0.55, 0.5, 0.45]), 0.6)
    t[:, 0] = mix(t[:, 0], np.array([0.55, 0.5, 0.45]), 0.6); t[:, 16] = mix(t[:, 16], np.array([0.55, 0.5, 0.45]), 0.6)
    return grime(t, 0.1)

def metal_plate(v):
    t = base((110, 114, 118), 0.08, 0.15, 5)
    for y in range(2, TP, 6):
        for x in range(2 + (y // 6 % 2) * 3, TP, 6):
            t[y, x] *= 1.35; t[y, (x + 1) % TP] *= 1.35; t[(y + 1) % TP, x] *= 0.7
    t[0] *= 0.55; t[:, 0] *= 0.55
    return grime(t, 0.12)

def marble(v):
    t = base((214, 206, 190), 0.03, 0.12, 5)
    vein = pnoise(1.5); t *= (1 - 0.18 * np.clip((np.abs(vein - 0.5) < 0.03) * 1.0, 0, 1))[..., None]
    t[0] *= 0.8; t[:, 0] *= 0.8
    return grime(t, 0.04)

def shop_vinyl(v):
    t = base((222, 222, 216), 0.03, 0.05, 6); t[0] *= 0.85; t[:, 0] *= 0.85; return grime(t, 0.1)

def car_park(v):
    t = base((106, 122, 112), 0.25, 0.2, 4); return grime(t, 0.2)

# name shown in Tiled, painter. Order = floor type number.
FLOORS = [
    ('arcade carpet', arcade), ('grey tiles', grey_tiles), ('wood', wood), ('concrete', concrete),
    ('kitchen', kitchen), ('carpet red', lambda v: carpet(v, (98, 44, 48))), ('carpet blue', lambda v: carpet(v, (50, 62, 94))),
    ('dark wood', lambda v: wood(v, (86, 60, 42))), ('lino', lino), ('bathroom', bathroom),
    ('asphalt', asphalt), ('asphalt, patched', asphalt_patched), ('asphalt, cracked', asphalt_cracked),
    ('pavement', pavement),
    ('kerb, road below', lambda v: kerb(v, 0)), ('kerb, road above', lambda v: kerb(v, 2)),
    ('kerb, road left', lambda v: kerb(v, 3)), ('kerb, road right', lambda v: kerb(v, 1)),
    ('grass', grass), ('concrete, stained', lambda v: concrete(v, True)),
    ('cobbles', cobbles), ('block paving', block_paving), ('gravel', gravel), ('mud', mud), ('sand', sand),
    ('parquet', parquet), ('office carpet', office_carpet), ('terracotta', terracotta), ('metal plate', metal_plate),
    ('mall marble', marble), ('shop vinyl', shop_vinyl), ('car park', car_park), ('dirt path', dirt_path), ('dead grass', dead_grass),
]

def wall_top(v):
    t = base((38, 38, 44), 0.12, 0.12, 4); return t

def brick_face(v):     # drawn on a wall tile when the tile below is floor
    t = base((118, 66, 48), 0.2, 0.12, 3); mortar = np.array([0.5, 0.48, 0.44])
    for y in range(0, TP, 8):
        t[y] = mix(t[y], mortar, 0.6); off = 0 if (y // 8) % 2 else 8
        for x in range(off, TP, 16): t[y:y + 8, x] = mix(t[y:y + 8, x], mortar, 0.6)
        t[y + 1:y + 8] *= 0.9 + 0.2 * R.random()
    t[:5] *= np.linspace(0.45, 1, 5)[:, None, None]      # shadow under the wall cap
    return t

def thin_icon():   # what Tiled shows: a post with faint arms (the game joins it to neighbouring walls)
    t = np.zeros((TP, TP, 4), np.float32); top = np.concatenate([wall_top(0), np.ones((TP, TP, 1))], 2)
    t[10:22, :] = top[10:22, :] * [1, 1, 1, 0.45]; t[:, 10:22] = top[:, 10:22] * [1, 1, 1, 0.45]; t[10:22, 10:22] = top[10:22, 10:22]
    return t

# ------------------------------------------------------------------ markings and clutter (see-through, drawn over floors)
# Drawn for a road running left to right; rotate and flip them in Tiled (Z, X, Y keys) for other directions.
from PIL import ImageDraw, ImageFilter
SS = 4                                   # supersample for smooth edges
PW, PY = (222, 222, 210), (222, 178, 52) # paint white, paint yellow

def canvas(): im = Image.new('RGBA', (TP * SS, TP * SS)); return im, ImageDraw.Draw(im)
def S(*v): return [int(round(a * SS)) for a in v]

def finish(im, wear=0.25, blur=0.0):
    im = im.resize((TP, TP), Image.LANCZOS)
    if blur: im = im.filter(ImageFilter.GaussianBlur(blur))
    a = np.asarray(im, np.float32) / 255
    if wear:
        n = R.random((TP, TP)) * 0.5 + pnoise(1.5) * 0.5
        a[..., 3] *= np.clip(1 - wear + wear * 1.6 * n, 0, 1)
    return a

def rgba(t, a=1.0): return np.concatenate([t, np.full((TP, TP, 1), a, np.float32)], 2)
def door_leaf():      # drawn stretched along the door: planks run along it
    t = base((128, 90, 56), 0.05, 0.06, 6)
    for y in range(0, TP, 8): t[y] *= 0.7
    t[:2] *= 0.6; t[-2:] *= 0.6
    return rgba(t)
def glass(broken):
    t = np.zeros((TP, TP, 4), np.float32); t[..., :3] = np.array([0.72, 0.88, 0.98]); t[..., 3] = 0.8
    t[:, :, :3] *= (0.92 + 0.16 * pnoise(3))[..., None]
    for k in (4, 14, 23):                                                           # shine streaks
        for x in range(TP):
            y = (x + k) % TP
            t[y, x, :3] = 1.0; t[y, x, 3] = 0.95
    if broken:
        for x in range(TP):
            h = int(abs(np.sin(x * 1.7) * 6) + R.integers(0, 4))
            t[3 + h:TP - 3 - int(R.integers(0, 6)), x, 3] = 0                          # jagged gap in the middle
    return t
def shutter():
    t = base((140, 146, 150), 0.05, 0.08, 6)
    for x in range(0, TP, 3): t[:, x] *= 0.72
    return rgba(t)
def upover():
    t = base((176, 176, 168), 0.04, 0.08, 6)
    for x in range(0, TP, 8): t[:, x] *= 0.8
    return rgba(t)
def crowbar():
    im, d = canvas(); d.line(S(4, 26, 26, 6), fill=(190, 40, 30, 255), width=3 * SS); d.arc(S(20, 2, 30, 12), 270, 90, fill=(190, 40, 30, 255), width=3 * SS)
    return finish(im, 0)
def key_icon():
    im, d = canvas(); g = (230, 190, 60, 255)
    d.ellipse(S(4, 10, 16, 22), outline=g, width=3 * SS); d.line(S(15, 16, 29, 16), fill=g, width=3 * SS)
    d.line(S(24, 16, 24, 21), fill=g, width=2 * SS); d.line(S(28, 16, 28, 21), fill=g, width=2 * SS)
    return finish(im, 0)


# ---- pickup icons (drawn small, so bold shapes and a dark edge)
def _edge(im, d): return im
def medkit():
    im, d = canvas(); d.rounded_rectangle(S(4, 8, 28, 26), 3 * SS, fill=(235, 235, 230, 255), outline=(30, 30, 30, 255), width=2 * SS)
    d.rectangle(S(14, 11, 18, 23), fill=(210, 30, 30, 255)); d.rectangle(S(10, 15, 22, 19), fill=(210, 30, 30, 255))
    d.rectangle(S(12, 5, 20, 8), outline=(30, 30, 30, 255), width=2 * SS)
    return finish(im, 0)
def ammo_box(col, tips):
    im, d = canvas(); d.rectangle(S(5, 12, 27, 27), fill=col + (255,), outline=(20, 20, 20, 255), width=2 * SS)
    for i in range(tips): x = 8 + i * (16 // max(1, tips - 1) if tips > 1 else 0); d.rectangle(S(x, 5, x + 3, 12), fill=(212, 170, 70, 255), outline=(40, 30, 10, 255), width=SS)
    return finish(im, 0)
def gun(kind):
    im, d = canvas(); k = (34, 34, 38, 255); w = (110, 72, 40, 255)
    if kind == 'pistol':
        d.rectangle(S(6, 11, 26, 16), fill=k); d.polygon([tuple(S(8, 16)), tuple(S(14, 16)), tuple(S(12, 26)), tuple(S(6, 26))], fill=k)
    elif kind == 'shotgun':
        d.rectangle(S(1, 13, 31, 16), fill=k); d.rectangle(S(12, 16, 20, 19), fill=w); d.polygon([tuple(S(1, 13)), tuple(S(9, 13)), tuple(S(8, 21)), tuple(S(1, 22))], fill=w)
    else:
        d.rectangle(S(1, 12, 31, 15), fill=k); d.rectangle(S(14, 15, 17, 23), fill=k); d.polygon([tuple(S(1, 12)), tuple(S(8, 12)), tuple(S(8, 19)), tuple(S(1, 20))], fill=k)
    im2 = Image.new('RGBA', im.size); im2.paste((240, 240, 240, 255), (0, 0), im.split()[3].filter(ImageFilter.MaxFilter(2 * SS + 1))); im2.alpha_composite(im)
    return finish(im2, 0)
def knife_icon():
    im, d = canvas(); d.polygon([tuple(S(4, 24)), tuple(S(22, 6)), tuple(S(25, 9)), tuple(S(9, 27))], fill=(210, 214, 220, 255), outline=(30, 30, 30, 255))
    d.line(S(21, 12, 28, 19), fill=(40, 30, 24, 255), width=4 * SS)
    return finish(im, 0)
def vest(col):
    im, d = canvas(); d.polygon([tuple(S(8, 4)), tuple(S(13, 4)), tuple(S(16, 9)), tuple(S(19, 4)), tuple(S(24, 4)), tuple(S(28, 10)), tuple(S(27, 28)), tuple(S(5, 28)), tuple(S(4, 10))], fill=col + (255,), outline=(20, 20, 20, 255))
    d.line(S(5, 18, 27, 18), fill=(20, 20, 20, 200), width=SS)
    return finish(im, 0.1)

SOLIDS = [  # cell 448 onwards: (name, painter or (column, row) in art-src/props32.png)
    ('wall', wall_top), ('wall face (automatic)', brick_face),
    ('arcade cabinet', (11, 0)), ('crate (burns)', (12, 0)), ('counter', (13, 0)), ('table', (14, 0)),
    ('barrel', (15, 0)), ('explosive barrel', (15, 1)), ('rubble (automatic)', (12, 1)),
    ('thin wall (joins up by itself)', lambda v: thin_icon()),
    ('(object art) door leaf', lambda v: door_leaf()), ('(object art) glass', lambda v: glass(False)),
    ('(object art) smashed glass', lambda v: glass(True)), ('(object art) roller shutter', lambda v: shutter()),
    ('(object art) up-and-over door', lambda v: upover()), ('(object art) crowbar', lambda v: crowbar()),
    ('(object art) key', lambda v: key_icon()),
    ('(object art) window frame', lambda v: rgba(base((228, 228, 222), 0.03, 0.05, 6))),
    ('(engine) wall outline', lambda v: np.concatenate([np.full((TP, TP, 3), 0.03, np.float32), np.full((TP, TP, 1), 0.9, np.float32)], 2)),
    ('(engine) wall rim', lambda v: np.concatenate([np.full((TP, TP, 3), 0.6, np.float32), np.full((TP, TP, 1), 0.25, np.float32)], 2)),
    ('(object art) medkit', lambda v: medkit()), ('(object art) pistol ammo', lambda v: ammo_box((150, 120, 60), 3)),
    ('(object art) shotgun shells', lambda v: ammo_box((170, 40, 36), 4)), ('(object art) rifle ammo', lambda v: ammo_box((80, 96, 60), 3)),
    ('(object art) pistol', lambda v: gun('pistol')), ('(object art) shotgun', lambda v: gun('shotgun')), ('(object art) rifle', lambda v: gun('rifle')),
    ('(object art) knife', lambda v: knife_icon()), ('(object art) light vest', lambda v: vest((70, 84, 110))), ('(object art) riot armour', lambda v: vest((40, 40, 46))),
]



def paint(col, shapes, wear=0.25):
    im, d = canvas()
    for kind, box in shapes:
        (d.rectangle if kind == 'r' else d.polygon if kind == 'p' else d.ellipse)(S(*box) if kind != 'p' else [tuple(S(*q)) for q in box], fill=col + (235,))
    return finish(im, wear)

def zigzag(col):
    im, d = canvas(); pts = [(x, 4 if (x // 8) % 2 == 0 else 10) for x in range(0, TP + 1, 8)]
    d.line([tuple(S(*q)) for q in pts], fill=col + (235,), width=2 * SS); return finish(im)

def hatching(col):
    im, d = canvas()
    for k in range(-TP, TP * 2, 11): d.line(S(k, TP, k + TP, 0), fill=col + (230,), width=3 * SS)
    return finish(im)

def box_junction():
    im, d = canvas()
    for k in range(-TP, TP * 2, 16):
        d.line(S(k, 0, k + TP, TP), fill=PY + (230,), width=2 * SS); d.line(S(k, TP, k + TP, 0), fill=PY + (230,), width=2 * SS)
    return finish(im)

def arrow(turn=0):
    im, d = canvas(); c = PW + (235,)
    if turn == 0:
        d.rectangle(S(2, 14, 20, 18), fill=c); d.polygon([tuple(S(*q)) for q in ((20, 8), (30, 16), (20, 24))], fill=c)
    else:   # turn left (up)
        d.rectangle(S(2, 18, 16, 22), fill=c); d.rectangle(S(12, 10, 16, 22), fill=c)
        d.polygon([tuple(S(*q)) for q in ((7, 10), (14, 1), (21, 10))], fill=c)
    return finish(im)

def manhole():
    im, d = canvas(); d.ellipse(S(5, 5, 27, 27), fill=(52, 50, 48, 255), outline=(30, 30, 30, 255), width=SS)
    for k in range(8, 26, 3): d.line(S(8, k, 24, k), fill=(70, 68, 64, 255), width=SS)
    return finish(im, 0, 0.3)

def drain():
    im, d = canvas(); d.rectangle(S(6, 22, 26, 31), fill=(34, 34, 34, 255), outline=(80, 78, 74, 255), width=SS)
    for k in range(9, 25, 3): d.line(S(k, 23, k, 30), fill=(70, 68, 64, 255), width=SS)
    return finish(im, 0, 0.3)

def blob(col, alpha, size, n, blur, seed_spread=1.0):
    im, d = canvas()
    for _ in range(n):
        r = size * (0.4 + 0.6 * R.random()); x, y = 16 + R.normal(0, 4 * seed_spread), 16 + R.normal(0, 4 * seed_spread)
        d.ellipse(S(x - r, y - r, x + r, y + r), fill=col + (alpha,))
    return finish(im, 0, blur)

def puddle():
    a = blob((60, 74, 90), 150, 7, 7, 1.2); a[..., :3] += 0.05 * R.random((TP, TP))[..., None]; return a
def bits(cols, n, sz):
    im, d = canvas()
    for _ in range(n):
        x, y = R.uniform(2, 30, 2); w, h = R.uniform(1, sz, 2); col = cols[int(R.integers(0, len(cols)))]
        d.rectangle(S(x, y, x + w, y + h), fill=col + (int(R.integers(150, 240)),))
    return finish(im, 0, 0.2)

def tyre_marks():
    im, d = canvas()
    for y in (9, 21):
        for k in range(6): d.line(S(0, y + k * 0.4, TP, y + 1 + k * 0.5), fill=(20, 20, 20, 50), width=SS)
    return finish(im, 0, 0.6)

def crack():
    im, d = canvas(); x, y, pts = 0, 16, []
    while x <= TP: pts.append((x, y)); x += 3; y += R.uniform(-2.5, 2.5)
    d.line([tuple(S(*q)) for q in pts], fill=(18, 18, 18, 200), width=SS); return finish(im, 0, 0.2)

def smear():
    im, d = canvas()
    for k in range(5): d.line(S(2, 14 + k, 30, 12 + k * 1.6), fill=(110, 10, 10, 170), width=2 * SS)
    return finish(im, 0.3, 0.6)

MARKINGS = [
    ('centre line dash', lambda: paint(PW, [('r', (10, 15, 22, 17))])),
    ('lane line dash', lambda: paint(PW, [('r', (4, 15, 28, 17))])),
    ('solid line, middle', lambda: paint(PW, [('r', (0, 15, 32, 17))])),
    ('edge line, top', lambda: paint(PW, [('r', (0, 3, 32, 5))])),
    ('double white, middle', lambda: paint(PW, [('r', (0, 12, 32, 14)), ('r', (0, 18, 32, 20))])),
    ('double yellow, top', lambda: paint(PY, [('r', (0, 3, 32, 5)), ('r', (0, 7, 32, 9))])),
    ('single yellow, top', lambda: paint(PY, [('r', (0, 3, 32, 5))])),
    ('give way line (across road)', lambda: paint(PW, [('r', (13, 2, 19, 12)), ('r', (13, 20, 19, 30))])),
    ('stop line (across road)', lambda: paint(PW, [('r', (12, 0, 20, 32))])),
    ('give way triangle', lambda: paint(PW, [('p', ((4, 6), (4, 26), (28, 16)))])),
    ('zebra stripe', lambda: paint(PW, [('r', (0, 8, 32, 24))], 0.2)),
    ('zigzag, white', lambda: zigzag(PW)),
    ('zigzag, yellow', lambda: zigzag(PY)),
    ('hatching', lambda: hatching(PW)),
    ('yellow box junction', box_junction),
    ('arrow ahead', lambda: arrow(0)),
    ('arrow turn', lambda: arrow(1)),
    ('parking bay line', lambda: paint(PW, [('r', (15, 0, 17, 32))])),
    ('bus lane line, top', lambda: paint(PW, [('r', (0, 2, 32, 7))])),
    ('short dashes, middle', lambda: paint(PW, [('r', (2, 15, 10, 17)), ('r', (18, 15, 26, 17))])),
    ('manhole cover', manhole),
    ('drain grate, bottom edge', drain),
    ('puddle', puddle),
    ('oil stain', lambda: blob((14, 12, 10), 140, 6, 6, 1.5)),
    ('crack', crack),
    ('tyre marks', tyre_marks),
    ('litter', lambda: bits([(220, 220, 210), (200, 60, 50), (60, 90, 170), (230, 200, 60)], 9, 4)),
    ('leaves', lambda: bits([(120, 90, 30), (150, 110, 40), (90, 70, 30)], 22, 2.5)),
    ('broken glass', lambda: bits([(225, 245, 255), (190, 225, 240), (255, 255, 255)], 34, 2.6)),
    ('blood pool', lambda: blob((90, 6, 6), 210, 7, 6, 0.8)),
    ('blood smear', smear),
    ('rubble', lambda: bits([(120, 70, 50), (100, 96, 90), (140, 130, 120)], 18, 4)),
]

def main():
    atlas = np.zeros((1024, 1024, 4), np.float32)
    names = {}
    def put(i, t, wrap):
        if t.shape[2] == 3: t = np.concatenate([t, np.ones((TP, TP, 1), np.float32)], 2)
        p = np.pad(np.clip(t, 0, 1), ((G, G), (G, G), (0, 0)), mode='wrap' if wrap else 'edge')
        x, y = (i % COLS) * STRIDE, (i // COLS) * STRIDE
        atlas[y:y + STRIDE, x:x + STRIDE] = p
    assert len(FLOORS) <= 56 and len(SOLIDS) <= 56 and len(MARKINGS) <= 280
    for f, (n, fn) in enumerate(FLOORS):
        for v in range(8):
            put(f * 8 + v, tint(fn(v), v) if f else fn(v), True); names[f * 8 + v] = 'floor: ' + n
    for k, (n, src) in enumerate(SOLIDS):
        i = 448 + k
        t = src(0) if callable(src) else oldcell(*src)
        put(i, t, callable(src)); names[i] = n
    for k, (n, fn) in enumerate(MARKINGS):
        a = fn(); a[..., 3] = np.clip(a[..., 3], 0, 1)
        # gutter must stay see-through at the edges a marking doesn't reach, so pad with zeros except where it touches
        p = np.pad(a, ((G, G), (G, G), (0, 0)), mode='edge')
        i = 504 + k; x, y = (i % COLS) * STRIDE, (i // COLS) * STRIDE
        atlas[y:y + STRIDE, x:x + STRIDE] = p; names[i] = 'mark: ' + n
    Image.fromarray((np.clip(atlas, 0, 1) * 255).astype(np.uint8)).save(os.path.join(ROOT, 'assets', 'tiles.png'))
    tiles = '\n'.join(' <tile id="%d" type="%s"/>' % (i, n) for i, n in sorted(names.items()))
    open(os.path.join(ROOT, 'levels', 'dead-tide.tsx'), 'w').write(
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        '<tileset version="1.10" tiledversion="1.11.0" name="dead-tide" tilewidth="32" tileheight="32" spacing="4" margin="2" tilecount="784" columns="28">\n'
        ' <transformations hflip="1" vflip="1" rotate="1" preferuntransformed="1"/>\n'
        ' <image source="../assets/tiles.png" width="1024" height="1024"/>\n' + tiles + '\n</tileset>\n')
    print('tiles: %d floor types x 8, %d solids, %d markings -> assets/tiles.png, levels/dead-tide.tsx' % (len(FLOORS), len(SOLIDS), len(MARKINGS)))

if __name__ == '__main__':
    main()
