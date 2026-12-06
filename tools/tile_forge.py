#!/usr/bin/env python3
"""Tile forge: paints the floor and wall tiles and builds assets/tiles.png (plus the Tiled tileset).

Every look is set by the numbers in the FLOORS list and the painter functions below: change a colour,
run  ./build.sh art  (or  python3 tools/tile_forge.py), and the game and Tiled both pick it up.

Atlas: 1024x512, 28 cells per row, each cell 32x32 with a 2 px gutter (36 px stride), so the game can
draw tiles smoothed without neighbouring cells bleeding in. Cell index = row*28 + column, which is also
the tile id in Tiled. Floor type f, variant v (0-7) is cell f*8+v. Solid tiles start at cell 192.
Keep the FLOORS order in step with the F_ list in src/game/map.c and tools/level.py.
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

# name shown in Tiled, painter. Order = floor type number.
FLOORS = [
    ('arcade carpet', arcade), ('grey tiles', grey_tiles), ('wood', wood), ('concrete', concrete),
    ('kitchen', kitchen), ('carpet red', lambda v: carpet(v, (98, 44, 48))), ('carpet blue', lambda v: carpet(v, (50, 62, 94))),
    ('dark wood', lambda v: wood(v, (86, 60, 42))), ('lino', lino), ('bathroom', bathroom),
    ('asphalt', asphalt), ('road dash across', road_dash), ('road dash down', lambda v: road_dash(v, True)),
    ('road edge, kerb above', lambda v: road_edge(v, 0)), ('road edge, kerb below', lambda v: road_edge(v, 2)),
    ('road edge, kerb left', lambda v: road_edge(v, 1)), ('road edge, kerb right', lambda v: road_edge(v, 3)),
    ('pavement', pavement),
    ('kerb, road below', lambda v: kerb(v, 0)), ('kerb, road above', lambda v: kerb(v, 2)),
    ('kerb, road left', lambda v: kerb(v, 3)), ('kerb, road right', lambda v: kerb(v, 1)),
    ('grass', grass), ('concrete, stained', lambda v: concrete(v, True)),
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

SOLIDS = [  # cell 192 onwards: (name, image RGBA 32x32)
    ('wall', wall_top), ('wall face (automatic)', brick_face),
    ('arcade cabinet', (11, 0)), ('crate (burns)', (12, 0)), ('counter', (13, 0)), ('table', (14, 0)),
    ('barrel', (15, 0)), ('explosive barrel', (15, 1)), ('rubble (automatic)', (12, 1)),
]

def main():
    atlas = np.zeros((512, 1024, 4), np.float32)
    names = {}
    def put(i, t, wrap):
        if t.shape[2] == 3: t = np.concatenate([t, np.ones((TP, TP, 1), np.float32)], 2)
        p = np.pad(np.clip(t, 0, 1), ((G, G), (G, G), (0, 0)), mode='wrap' if wrap else 'edge')
        x, y = (i % COLS) * STRIDE, (i // COLS) * STRIDE
        atlas[y:y + STRIDE, x:x + STRIDE] = p
    for f, (n, fn) in enumerate(FLOORS):
        for v in range(8):
            put(f * 8 + v, tint(fn(v), v) if f else fn(v), True); names[f * 8 + v] = 'floor: ' + n
    for k, (n, src) in enumerate(SOLIDS):
        i = 192 + k
        t = src(0) if callable(src) else oldcell(*src)
        put(i, t, callable(src)); names[i] = n
    Image.fromarray((atlas * 255).astype(np.uint8)).save(os.path.join(ROOT, 'assets', 'tiles.png'))
    # Tiled tileset to match (margin/spacing skip the gutters)
    tiles = '\n'.join(' <tile id="%d" type="%s"/>' % (i, n) for i, n in sorted(names.items()))
    open(os.path.join(ROOT, 'levels', 'dead-tide.tsx'), 'w').write(
        '<?xml version="1.0" encoding="UTF-8"?>\n'
        '<tileset version="1.10" tiledversion="1.11.0" name="dead-tide" tilewidth="32" tileheight="32" spacing="4" margin="2" tilecount="392" columns="28">\n'
        ' <image source="../assets/tiles.png" width="1024" height="512"/>\n' + tiles + '\n</tileset>\n')
    print('tiles: %d floor types x 8 variants, %d solids -> assets/tiles.png, levels/dead-tide.tsx' % (len(FLOORS), len(SOLIDS)))

if __name__ == '__main__':
    main()
