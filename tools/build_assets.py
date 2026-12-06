# Builds the DEAD TIDE art into ../assets from the source art in ../art-src
# Scale: 2 px per world unit (tiles are 16 units = 32 px).
import math, random, glob, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy import ndimage
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import zombie as Z

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'assets') + '/'
os.makedirs(OUT, exist_ok=True)
S = os.path.join(ROOT, 'art-src', 'Top_Down_Survivor') + '/'
SCALE = 0.196   # 0.28 x 0.7: packed at the size it is drawn at 1280x720
index = []

# ------------------------------------------------------------ normal maps
def normal_map(im, dome=5.0, detail=0.35):
    a = np.array(im).astype(np.float32)
    al = a[..., 3] / 255.0
    inside = al > 0.5
    d = ndimage.distance_transform_edt(inside)
    h = np.sqrt(np.clip(d / dome, 0, 1)) * 1.0
    lum = (a[..., :3] @ np.array([0.3, 0.59, 0.11])) / 255.0
    lum = ndimage.gaussian_filter(lum, 0.8)
    h = h + lum * detail
    h = ndimage.gaussian_filter(h, 0.7)
    gy, gx = np.gradient(h)
    nx, ny, nz = -gx * 3.0, -gy * 3.0, np.ones_like(h)
    l = np.sqrt(nx * nx + ny * ny + nz * nz)
    n = np.stack([nx / l, ny / l, nz / l], -1)
    out = np.zeros_like(a)
    out[..., :3] = n * 127.5 + 127.5
    out[..., 3] = a[..., 3]
    out[~inside, :3] = (128, 128, 255)
    return Image.fromarray(np.clip(out, 0, 255).astype(np.uint8))

# ------------------------------------------------------------ atlas packing
def pack(name, frames, pivots, maxw=2048):
    """frames: list of RGBA images (already scaled), pivots: list of (px,py) in each frame."""
    left = max(p[0] for p in pivots); top = max(p[1] for p in pivots)
    right = max(f.width - p[0] for f, p in zip(frames, pivots)); bot = max(f.height - p[1] for f, p in zip(frames, pivots))
    cw, ch = int(math.ceil(left + right)) + 2, int(math.ceil(top + bot)) + 2
    cols = max(1, min(len(frames), maxw // cw)); rows = (len(frames) + cols - 1) // cols
    A = Image.new('RGBA', (cols * cw, rows * ch), (0, 0, 0, 0)); N = Image.new('RGBA', A.size, (128, 128, 255, 0))
    for i, (f, p) in enumerate(zip(frames, pivots)):
        x = (i % cols) * cw + int(round(left - p[0])) + 1; y = (i // cols) * ch + int(round(top - p[1])) + 1
        A.alpha_composite(f, (x, y)); N.alpha_composite(normal_map(f), (x, y))
    A.save(OUT + name + '.png'); N.save(OUT + name + '_n.png')
    index.append(f'{name} {len(frames)} {cols} {cw} {ch} {left+1:.1f} {top+1:.1f}')
    print(name, len(frames), A.size, (cw, ch))

def load_anim(path):
    fs = sorted(glob.glob(S + path + '/*.png'), key=lambda s: int(s.split('_')[-1].split('.')[0]))
    return [Image.open(f).convert('RGBA') for f in fs]

def head_pivot(im):
    a = np.array(im).astype(int); d = np.abs(a[..., :3] - np.array([62, 50, 47])).sum(-1)
    m = (d < 40) & (a[..., 3] > 200); ys, xs = np.nonzero(m)
    return (xs.mean(), ys.mean()) if len(xs) > 50 else (im.width / 2, im.height / 2)

def scaled(im, s=SCALE):
    return im.resize((max(1, int(round(im.width * s))), max(1, int(round(im.height * s)))), Image.LANCZOS)

def hue_shift_green(im, target_rgb):
    a = np.array(im).astype(np.float32); rgb = a[..., :3]
    mx = rgb.max(-1); mn = rgb.min(-1); sat = (mx - mn) / np.maximum(mx, 1)
    greenish = (rgb[..., 1] >= rgb[..., 0]) & (rgb[..., 1] >= rgb[..., 2] - 5) & (sat > 0.12) & (a[..., 3] > 0)
    lum = rgb @ np.array([0.3, 0.59, 0.11])
    t = np.array(target_rgb, np.float32)
    rgb[greenish] = (lum[greenish][:, None] / 90.0) * t
    a[..., :3] = np.clip(rgb, 0, 255)
    return Image.fromarray(a.astype(np.uint8))

# ------------------------------------------------------------ survivors
def survivor(prefix, recolor=None):
    for weapon in ['rifle', 'handgun', 'shotgun', 'knife']:
        for anim in ['idle', 'move', 'shoot', 'reload', 'meleeattack']:
            if not os.path.isdir(S + f'{weapon}/{anim}'): continue   # the knife has no shoot or reload
            fr = load_anim(f'{weapon}/{anim}')
            piv = head_pivot(fr[0])
            if anim in ('idle', 'move', 'reload'): fr = fr[::2] if len(fr) >= 20 else fr  # 10 frames is plenty at this size
            if anim == 'meleeattack': fr = fr[::2]   # 8 frames
            out = []; pv = []
            for f in fr:
                if recolor: f = recolor(f)
                out.append(scaled(f)); pv.append((piv[0] * SCALE, piv[1] * SCALE))
            pack(f'{prefix}_{weapon}_{"melee" if anim == "meleeattack" else anim}', out, pv)

survivor('p1')
survivor('p2', lambda im: hue_shift_green(im, (60, 92, 150)))
for anim in ['walk', 'idle']:
    fr = load_anim(f'feet/{anim}')
    piv = head_pivot(fr[0]) if anim == 'walk' else (62, 75)
    fr = fr[::2] if len(fr) >= 20 else fr
    pack(f'feet_{anim}', [scaled(f) for f in fr], [(piv[0] * SCALE, piv[1] * SCALE)] * len(fr))

# ------------------------------------------------------------ zombies
for v in range(4):
    parts = Z.make_parts(v)
    frames = [Z.render(parts, i / 12) for i in range(12)] + [Z.render(parts, 0.25, attack=math.sin(i / 7 * math.pi)) for i in range(8)]
    pack(f'zombie{v}', [scaled(f) for f in frames], [(170 * SCALE, 170 * SCALE)] * len(frames))
cor = []
for v in range(4):
    cor.append(scaled(Z.corpse(Z.make_parts(v), v + 9)))
pack('corpse', cor, [(170 * SCALE, 170 * SCALE)] * 4)

# ------------------------------------------------------------ painted tiles and props (32 px per tile)
rng = np.random.default_rng(7)
def vnoise(w, h, scale, seed, octaves=3):
    r = np.random.default_rng(seed); out = np.zeros((h, w)); amp = 1; tot = 0
    for o in range(octaves):
        g = r.random((h // scale + 2, w // scale + 2))
        up = np.array(Image.fromarray((g * 255).astype(np.uint8)).resize(((w // scale + 2) * scale, (h // scale + 2) * scale), Image.BICUBIC)).astype(float) / 255
        out += up[:h, :w] * amp; tot += amp; amp *= 0.5; scale = max(1, scale // 2)
    return out / tot

def tex(base, w=32, h=32, var=0.18, scale=8, seed=0):
    n = vnoise(w, h, scale, seed)
    c = np.array(base, float)[None, None, :] * (1 - var + 2 * var * n[..., None])
    return c

def to_img(c, alpha=None):
    a = np.zeros(c.shape[:2] + (4,), np.uint8); a[..., :3] = np.clip(c, 0, 255); a[..., 3] = 255 if alpha is None else alpha
    return Image.fromarray(a)

def outline(im, width=2, col=(14, 12, 14, 255)):
    al = im.split()[3]
    big = al.filter(ImageFilter.MaxFilter(width * 2 + 1))
    base = Image.new('RGBA', im.size, (0, 0, 0, 0)); base.paste(Image.new('RGBA', im.size, col), (0, 0), big)
    base.alpha_composite(im); return base

def ss_shape(draw_fn, w=32, h=32, ss=4):
    big = Image.new('RGBA', (w * ss, h * ss), (0, 0, 0, 0)); d = ImageDraw.Draw(big); draw_fn(d, ss)
    return big.resize((w, h), Image.LANCZOS)

T = Image.new('RGBA', (512, 64), (0, 0, 0, 0))
def put(im, x, y): T.alpha_composite(im, (x, y))

# carpet x4
for v in range(4):
    c = tex((40, 20, 58), var=0.22, scale=4, seed=v)
    r = np.random.default_rng(100 + v)
    img = to_img(c); d = ImageDraw.Draw(img)
    pal = [(34, 105, 120), (120, 44, 84), (126, 106, 44), (78, 50, 120)]
    for k in range(3):
        x, y = r.integers(0, 32, 2); col = pal[r.integers(0, 4)]; s = r.integers(2, 4)
        shape = r.integers(0, 3)
        if shape == 0: d.ellipse([x, y, x + s, y + s], fill=col)
        elif shape == 1: d.line([x, y, x + s + 2, y + s], fill=col, width=1)
        else: d.polygon([(x, y), (x + s + 1, y), (x, y + s + 1)], fill=col)
    put(img, v * 32, 0)
# tiles x2
for v in range(2):
    c = tex((176, 182, 172), var=0.08, scale=8, seed=10 + v)
    yy, xx = np.mgrid[0:32, 0:32]; chk = (((xx // 16) + (yy // 16) + v) % 2) == 0
    c[chk] *= 0.86; grout = (xx % 16 == 0) | (yy % 16 == 0); c[grout] = (96, 100, 96)
    c *= (0.85 + 0.15 * vnoise(32, 32, 16, 20 + v))[..., None]
    put(to_img(c), 128 + v * 32, 0)
# wood x2
for v in range(2):
    c = np.zeros((32, 32, 3))
    for p in range(4):
        base = np.array((118, 80, 48)) * (0.8 + 0.35 * np.random.default_rng(p + v * 9).random())
        band = tex(tuple(base), h=8, var=0.15, scale=2, seed=30 + p + v * 5)
        grain = vnoise(32, 8, 8, 40 + p)[..., None]
        c[p * 8:(p + 1) * 8] = band * (0.85 + 0.3 * grain)
        c[p * 8 + 7] = (54, 36, 22); j = (p * 11 + v * 7) % 32; c[p * 8:(p + 1) * 8, j] = (60, 40, 24)
    put(to_img(c), 192 + v * 32, 0)
# concrete x2
for v in range(2):
    c = tex((96, 96, 100), var=0.16, scale=8, seed=50 + v)
    st = vnoise(32, 32, 16, 60 + v); c *= (0.8 + 0.25 * st)[..., None]
    put(to_img(c), 256 + v * 32, 0)
# wall top (row 0) and wall with front face (row 1)
c = tex((78, 80, 94), var=0.1, scale=8, seed=70); put(to_img(c), 320, 0)
c = tex((78, 80, 94), var=0.1, scale=8, seed=71)
face = tex((110, 82, 74), h=12, var=0.12, scale=3, seed=72)
for row in range(3):
    face[row * 4 + 3] *= 0.6
    off = (row % 2) * 6
    for x in range(off, 32, 12): face[row * 4:(row + 1) * 4, x % 32] *= 0.6
c[20:32] = face; c[19] = (24, 24, 30); put(to_img(c), 320, 32)
# arcade cabinet
def cab(d, s):
    d.rounded_rectangle([1 * s, 1 * s, 31 * s, 31 * s], 3 * s, fill=(30, 26, 42))
    d.rectangle([4 * s, 4 * s, 28 * s, 18 * s], fill=(44, 38, 60))
    d.rectangle([4 * s, 22 * s, 28 * s, 29 * s], fill=(56, 50, 70))
    for i, col in enumerate([(220, 60, 60), (60, 120, 230), (230, 200, 60)]): d.ellipse([(7 + i * 7) * s, 24 * s, (11 + i * 7) * s, 28 * s], fill=col)
put(outline(ss_shape(cab), 1), 352, 0)
# crate and burnt crate
def crate(d, s, burnt=False):
    wood = (54, 40, 30) if burnt else (150, 106, 60); dark = (24, 18, 14) if burnt else (96, 64, 34)
    d.rectangle([2 * s, 2 * s, 30 * s, 30 * s], fill=wood)
    for k in range(1, 4): d.line([2 * s, (2 + k * 7) * s, 30 * s, (2 + k * 7) * s], fill=dark, width=s)
    d.rectangle([2 * s, 2 * s, 30 * s, 30 * s], outline=dark, width=3 * s)
    d.line([4 * s, 4 * s, 28 * s, 28 * s], fill=dark, width=3 * s)
crate_img = outline(ss_shape(crate), 1)
a = np.array(crate_img).astype(float); a[..., :3] *= (0.85 + 0.3 * vnoise(32, 32, 4, 80))[..., None]; crate_img = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8))
put(crate_img, 384, 0)
def burnt(d, s):  # collapsed charred planks
    r = random.Random(3)
    for k in range(7):
        x, y = r.uniform(4, 24), r.uniform(4, 26); ang = r.uniform(0, math.pi)
        dx, dy = math.cos(ang) * 10, math.sin(ang) * 10
        d.line([(x) * s, y * s, (x + dx) * s, (y + dy) * s], fill=(30 + k * 3, 22, 18), width=3 * s)
        if k % 2: d.ellipse([(x + 2) * s, (y + 2) * s, (x + 4) * s, (y + 4) * s], fill=(200, 90, 30))
put(outline(ss_shape(burnt), 1), 384, 32)
# counter
c = tex((150, 156, 164), var=0.06, scale=8, seed=90); img = to_img(c); d = ImageDraw.Draw(img); d.rectangle([0, 0, 31, 31], outline=(86, 90, 98), width=2); d.rectangle([8, 8, 23, 23], outline=(120, 126, 134))
put(img, 416, 0)
# table
def table(d, s):
    d.rounded_rectangle([1 * s, 5 * s, 31 * s, 27 * s], 3 * s, fill=(104, 66, 40))
    d.rounded_rectangle([4 * s, 8 * s, 28 * s, 24 * s], 2 * s, fill=(122, 80, 48))
put(outline(ss_shape(table), 1), 448, 0)
# oil drum with fire (row 0) and explosive red barrel (row 1 x480) and scorch remains (row1 x448)
def drum(d, s):
    d.ellipse([2 * s, 2 * s, 30 * s, 30 * s], fill=(96, 56, 34)); d.ellipse([5 * s, 5 * s, 27 * s, 27 * s], fill=(22, 14, 12))
    d.arc([2 * s, 2 * s, 30 * s, 30 * s], 200, 330, fill=(140, 84, 48), width=2 * s)
put(outline(ss_shape(drum), 1), 480, 0)
def xbarrel(d, s):
    d.ellipse([2 * s, 2 * s, 30 * s, 30 * s], fill=(176, 34, 30)); d.ellipse([6 * s, 6 * s, 26 * s, 26 * s], outline=(120, 20, 20), width=2 * s)
    d.ellipse([11 * s, 9 * s, 21 * s, 15 * s], fill=(120, 20, 18)); d.arc([2 * s, 2 * s, 30 * s, 30 * s], 200, 320, fill=(230, 90, 80), width=2 * s)
    d.polygon([(16 * s, 17 * s), (22 * s, 26 * s), (10 * s, 26 * s)], fill=(240, 200, 40)); d.line([16 * s, 20 * s, 16 * s, 23 * s], fill=(20, 20, 20), width=s)
put(outline(ss_shape(xbarrel), 1), 480, 32)
T.save(os.path.join(ROOT, 'art-src', 'props32.png'))   # props and the old floors; tools/tile_forge.py builds assets/tiles.png from this

# ------------------------------------------------------------ effects atlas (256x128)
FX = Image.new('RGBA', (256, 128), (0, 0, 0, 0))
yy, xx = np.mgrid[0:32, 0:32]; r = np.sqrt((xx - 15.5) ** 2 + (yy - 15.5) ** 2) / 16
blob = np.clip(1 - r, 0, 1) ** 1.8
a = np.zeros((32, 32, 4), np.uint8); a[..., :3] = 255; a[..., 3] = (blob * 255).astype(np.uint8); FX.alpha_composite(Image.fromarray(a), (0, 0))  # soft blob (0,0,32,32)
# flame tongue 32x48 at (32,0)
yy, xx = np.mgrid[0:48, 0:32]
v = (yy / 47.0); wid = 0.5 * np.sin(np.clip(v, 0, 1) * math.pi * 0.95 + 0.1) * (0.35 + 0.65 * v)
fl = np.clip(1 - np.abs(xx - 15.5) / (16 * np.maximum(wid, 0.02)), 0, 1) ** 1.2 * np.clip(v * 1.3, 0, 1)
fl = ndimage.gaussian_filter(fl, 1.0)
a = np.zeros((48, 32, 4), np.uint8); a[..., :3] = 255; a[..., 3] = (np.clip(fl, 0, 1) * 255).astype(np.uint8); FX.alpha_composite(Image.fromarray(a), (32, 0))
# smoke puff 64x64 at (64,0)
yy, xx = np.mgrid[0:64, 0:64]; r = np.sqrt((xx - 31.5) ** 2 + (yy - 31.5) ** 2) / 32
n = vnoise(64, 64, 16, 200); sm = np.clip(1 - r, 0, 1) ** 1.3 * (0.5 + 0.8 * n); sm = np.clip(sm, 0, 1)
a = np.zeros((64, 64, 4), np.uint8); a[..., :3] = 255; a[..., 3] = (sm * 255).astype(np.uint8); FX.alpha_composite(Image.fromarray(a), (64, 0))
# scorch 64x64 at (128,0)
n = vnoise(64, 64, 8, 300); r2 = np.sqrt((xx - 31.5) ** 2 + (yy - 31.5) ** 2) / 32
sc = np.clip((1 - r2) * 1.6 + (n - 0.5) * 0.9, 0, 1) ** 1.2
a = np.zeros((64, 64, 4), np.uint8); a[..., 0] = 16; a[..., 1] = 12; a[..., 2] = 10; a[..., 3] = (sc * 235).astype(np.uint8); FX.alpha_composite(Image.fromarray(a), (128, 0))
# blood splats 4 x 32x32 at (0,64)...
for k in range(4):
    rr = random.Random(500 + k); img = Image.new('RGBA', (128, 128), (0, 0, 0, 0)); d = ImageDraw.Draw(img)
    for i in range(14):
        x, y = rr.gauss(64, 18), rr.gauss(64, 18); s = rr.uniform(4, 20) * (1.4 if i < 3 else 1)
        col = (rr.randint(70, 105), rr.randint(6, 14), rr.randint(8, 16), 255); d.ellipse([x - s, y - s, x + s, y + s], fill=col)
    for i in range(10):
        ang = rr.uniform(0, 6.28); l = rr.uniform(30, 60); x, y = 64 + math.cos(ang) * l, 64 + math.sin(ang) * l; s = rr.uniform(2, 5)
        d.ellipse([x - s, y - s, x + s, y + s], fill=(80, 10, 12, 255))
    img = img.filter(ImageFilter.GaussianBlur(1.2)).resize((32, 32), Image.LANCZOS)
    FX.alpha_composite(img, (k * 32, 64))
# muzzle flash 64x64 at (192,0): convert black bg to alpha
mf = Image.open(os.path.join(ROOT, 'art-src', 'Survivor_Spine', 'images', 'muzzle_flash_01.png')).convert('RGB').resize((64, 64), Image.LANCZOS)
m = np.array(mf).astype(float); al = np.clip(m.max(-1) * 1.2, 0, 255)
a = np.zeros((64, 64, 4), np.uint8); a[..., :3] = np.clip(m / np.maximum(al[..., None] / 255, 0.05), 0, 255); a[..., 3] = al.astype(np.uint8)
FX.alpha_composite(Image.fromarray(a), (192, 0))
FX.save(OUT + 'fx.png')

open(OUT + 'sprites.txt', 'w').write('\n'.join(index) + '\n')
open(OUT + 'CREDITS.txt', 'w').write(
    'Survivor character art and body parts: "Animated Top Down Survivor Player" by Riley Gombart\n'
    'https://opengameart.org/content/animated-top-down-survivor-player  Licence: CC-BY 3.0\n'
    'Zombies are built from those body parts (recoloured and re-posed), so the same credit applies.\n'
    'All other art is generated in code.\n')
print('done')

# ------------------------------------------------------------ merge all sheets into one atlas (one texture = one draw call)
lines = [l.split() for l in open(OUT + 'sprites.txt').read().strip().split('\n')]
sheets = [(l[0], Image.open(OUT + l[0] + '.png'), Image.open(OUT + l[0] + '_n.png'), l) for l in lines]
order = sorted(sheets, key=lambda s: -s[1].height)
W = 2048; x = y = rowh = 0; place = {}
for name, im, nm, l in order:
    if x + im.width > W: x = 0; y += rowh + 1; rowh = 0
    place[name] = (x, y); x += im.width + 1; rowh = max(rowh, im.height)
H = 1
while H < y + rowh: H *= 2
A = Image.new('RGBA', (W, H), (0, 0, 0, 0)); N = Image.new('RGBA', (W, H), (128, 128, 255, 0))
out = []
for name, im, nm, l in sheets:
    px, py = place[name]; A.paste(im, (px, py)); N.paste(nm, (px, py))
    out.append(' '.join(l + [str(px), str(py)]))
    os.remove(OUT + name + '.png'); os.remove(OUT + name + '_n.png')
A.save(OUT + 'sprites.png'); N.save(OUT + 'sprites_n.png')
open(OUT + 'sprites.txt', 'w').write('\n'.join(out) + '\n')
print('atlas', A.size)
