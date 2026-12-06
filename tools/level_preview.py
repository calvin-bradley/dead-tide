#!/usr/bin/env python3
"""Draw a whole Tiled level (levels/NAME.tmj) as one picture, with doors, windows, zombies and lights marked.

    python3 tools/level_preview.py street            -> build/street_preview.png
    python3 tools/level_preview.py houses 16         -> 16 px per tile (default 16)
"""
import json, os, sys
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
name = sys.argv[1] if len(sys.argv) > 1 else 'street'
PX = int(sys.argv[2]) if len(sys.argv) > 2 else 16
m = json.load(open(os.path.join(ROOT, 'levels', name + '.tmj')))
W, H = m['width'], m['height']
atlas = Image.open(os.path.join(ROOT, 'assets', 'tiles.png')).convert('RGBA')
cells = {}
def cell(i):
    if i not in cells:
        x, y = (i % 28) * 36 + 2, (i // 28) * 36 + 2
        cells[i] = atlas.crop((x, y, x + 32, y + 32)).resize((PX, PX), Image.LANCZOS)
    return cells[i]
def turned(im, g):
    h, v, d = g & 0x80000000, g & 0x40000000, g & 0x20000000
    if d: im = im.transpose(Image.TRANSPOSE)
    if h: im = im.transpose(Image.FLIP_LEFT_RIGHT)
    if v: im = im.transpose(Image.FLIP_TOP_BOTTOM)
    return im

out = Image.new('RGBA', (W * PX, H * PX), (14, 14, 16, 255))
fg = m['tilesets'][0]['firstgid']
for L in m['layers']:
    if L['type'] != 'tilelayer' or not L.get('visible', True): continue
    for i, g in enumerate(L['data']):
        t = (g & 0x0FFFFFFF) - fg
        if t < 0: continue
        if t == 457: t = 448                       # thin walls drawn as wall in the preview
        out.alpha_composite(turned(cell(t), g), ((i % W) * PX, (i // W) * PX))
d = ImageDraw.Draw(out)
try: font = ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', max(9, PX - 4))
except OSError: font = ImageFont.load_default()
COL = {'door': (230, 150, 60), 'window': (120, 200, 255), 'garage': (170, 170, 180), 'zombies': (220, 60, 60),
       'exit': (80, 230, 110), 'player1': (224, 180, 35), 'player2': (47, 163, 160), 'pickup': (255, 220, 60), 'light': (255, 240, 180)}
for L in m['layers']:
    if L['type'] != 'objectgroup': continue
    for o in L['objects']:
        k = (o.get('type') or o.get('class') or '').lower(); c = COL.get(k, (255, 255, 255))
        x, y, w, h = [v * PX / 32 for v in (o['x'], o['y'], o.get('width', 0), o.get('height', 0))]
        props = {p['name']: p['value'] for p in o.get('properties', [])}
        if w and h:
            d.rectangle([x, y, x + w - 1, y + h - 1], outline=c + (255,), width=2 if k in ('door', 'window', 'garage') else 1)
            label = {'door': props.get('kind', 'swing'), 'garage': props.get('kind', 'roller'), 'window': 'win',
                     'zombies': 'Z%d' % props.get('count', 10), 'exit': 'EXIT'}.get(k, k)
            if props.get('locked'): label += ' (locked%s)' % (' ' + props['key'] if props.get('key') else '')
            d.text((x + 2, y + 1), label, font=font, fill=c + (255,))
        elif k == 'light':
            d.ellipse([x - 2, y - 2, x + 2, y + 2], fill=c + (255,))
        else:
            d.ellipse([x - PX * 0.4, y - PX * 0.4, x + PX * 0.4, y + PX * 0.4], fill=c + (255,))
            d.text((x + PX * 0.5, y - PX * 0.5), {'player1': 'P1', 'player2': 'P2'}.get(k, str(props.get('item', k))), font=font, fill=c + (255,))
os.makedirs(os.path.join(ROOT, 'build'), exist_ok=True)
path = os.path.join(ROOT, 'build', name + '_preview.png')
out.convert('RGB').save(path)
print(path)
