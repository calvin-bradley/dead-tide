#!/usr/bin/env python3
"""Convert Tiled maps (levels/*.tmj) into the game's level files (assets/levels/*.lvl).

Run by build.sh, or by hand: python3 tools/level.py
Tiled setup (see levels/README.md): 32x32 tiles, fixed size map (not infinite), JSON format (.tmj),
tileset levels/dead-tide.tsx (the game's own assets/tiles.png). Object classes: player1, player2,
light, zombies, exit.
"""
import json, os, sys, glob

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'levels')
OUT = os.path.join(ROOT, 'assets', 'levels')
MAXW, MAXH = 96, 56          # must match MW / MH in src/main.c
PX = 2.0                     # Tiled pixels per game unit (Tiled tiles are 32px, game tiles are 16 units)

# Tile id in assets/tiles.png (made by tools/tile_forge.py) -> what it means in the game.
# Ids 0-191 are floors: type id//8, variant id%8. Solids from 192: tile character written to the .lvl.
NFLOOR = 56
SOLIDS = {448: '#', 449: '#', 450: 'A', 451: 'C', 452: 'N', 453: 'T', 454: 'B', 455: 'X', 457: 'W'}
MARK0 = 504


def turn_of(gid):
    """Tiled's flip bits (horizontal, vertical, diagonal) -> quarter turns clockwise + 4 if mirrored."""
    h, v, d = bool(gid & 0x80000000), bool(gid & 0x40000000), bool(gid & 0x20000000)
    mat = lambda a, b, c, e: (a, b, c, e)
    mul = lambda p, q: (p[0]*q[0]+p[1]*q[2], p[0]*q[1]+p[1]*q[3], p[2]*q[0]+p[3]*q[2], p[2]*q[1]+p[3]*q[3])
    I, H, V, D = mat(1, 0, 0, 1), mat(-1, 0, 0, 1), mat(1, 0, 0, -1), mat(0, 1, 1, 0)
    want = I
    if d: want = mul(D, want)
    if h: want = mul(H, want)
    if v: want = mul(V, want)
    rot = mat(0, -1, 1, 0)          # a quarter turn clockwise on screen (y down)
    for m in (0, 1):
        r = I
        for k in range(4):
            if mul(r, H if m else I) == want:
                return k + 4 * m
            r = mul(rot, r)
    return 0
FLICKER = {'none': 0, 'bulb': 1, 'neon': 2, 'fire': 3, 'screen': 4}
DEFAULTS = {   # must match levels/dead-tide.tiled-project, because Tiled leaves out values equal to the default
    'light': {'radius': 280.0, 'color': '#ffffd9a0', 'intensity': 1.0, 'flicker': 'none'},
    'zombies': {'count': 10},
    'door': {'kind': 'swing', 'locked': False, 'key': '', 'opens': 'both'},
    'window': {},
    'garage': {'kind': 'roller', 'locked': False, 'key': ''},
    'pickup': {'item': 'crowbar'},
    'route': {'order': 0},
}
DOOR_KIND = {'swing': 0, 'use': 1, 'slide': 5, 'sliding': 5, 'auto': 6, 'automatic': 6}
GARAGE_KIND = {'roller': 3, 'upandover': 4, 'up-and-over': 4}


def props(o, kind):
    p = dict(DEFAULTS.get(kind, {}))
    for q in o.get('properties', []):
        p[q['name']] = q['value']
    return p


def colour(s):
    s = str(s).lstrip('#')
    if len(s) == 8:
        s = s[2:]                # Tiled writes #AARRGGBB
    return tuple(int(s[i:i + 2], 16) / 255.0 for i in (0, 2, 4))


def convert(path):
    name = os.path.splitext(os.path.basename(path))[0]
    m = json.load(open(path))
    fail = lambda msg: sys.exit('%s: %s' % (os.path.basename(path), msg))
    if m.get('infinite'):
        fail('map is set to Infinite. In Tiled: Map > Map Properties, untick Infinite.')
    W, H = m['width'], m['height']
    if W > MAXW or H > MAXH:
        fail('map is %dx%d tiles, the most the game takes for now is %dx%d' % (W, H, MAXW, MAXH))
    if m['tilewidth'] != 32 or m['tileheight'] != 32:
        fail('tiles must be 32x32')
    firstgid = m['tilesets'][0]['firstgid'] if m.get('tilesets') else 1

    marks = []
    routes = []
    solid = [['.'] * W for _ in range(H)]
    floor = [[None] * W for _ in range(H)]
    objs, seen = [], {}
    for L in m['layers']:
        if not L.get('visible', True):
            continue
        if L['type'] == 'tilelayer':
            data = L['data']
            if isinstance(data, str):
                fail('layer "%s" is compressed. In Tiled: Map > Map Properties, set Tile Layer Format to CSV.' % L['name'])
            for i, g in enumerate(data):
                turn = turn_of(g)
                g &= 0x0FFFFFFF        # strip flip flags
                if not g:
                    continue
                t, x, y = g - firstgid, i % W, i // W
                if t >= MARK0:
                    marks.append('mark %d %d %d %d' % (x, y, t, turn))
                elif t < NFLOOR * 8:
                    floor[y][x] = (t // 8, t % 8)
                elif t in SOLIDS:
                    solid[y][x] = SOLIDS[t]
        elif L['type'] == 'objectgroup':
            for o in L['objects']:
                kind = (o.get('type') or o.get('class') or o.get('name') or '').strip().lower()
                x, y = o['x'] / PX, o['y'] / PX
                w, h = o.get('width', 0) / PX, o.get('height', 0) / PX
                cx, cy = x + w / 2, y + h / 2
                p = props(o, kind)
                seen[kind] = seen.get(kind, 0) + 1
                if kind in ('player1', 'player2'):
                    objs.append('player %s %.1f %.1f' % (kind[-1], cx, cy))
                elif kind == 'light':
                    r, g, b = colour(p['color'])
                    fl = FLICKER.get(str(p['flicker']).lower(), 0)
                    objs.append('light %.1f %.1f %.1f %.3f %.3f %.3f %.3f %d' % (cx, cy, float(p['radius']) / PX, r, g, b, float(p['intensity']), fl))
                elif kind == 'zombies':
                    if w < 1 or h < 1:
                        fail('zombies object at %.0f,%.0f needs to be a rectangle' % (o['x'], o['y']))
                    objs.append('zombies %.1f %.1f %.1f %.1f %d' % (x, y, w, h, int(p['count'])))
                elif kind in ('door', 'window', 'garage'):
                    tx0, ty0 = int(o['x'] // 32 + 0.02), int(o['y'] // 32 + 0.02)
                    tw = max(1, int(round(o.get('width', 32) / 32))); th = max(1, int(round(o.get('height', 32) / 32)))
                    if tw > th: axis = 1
                    elif th > tw: axis = 2
                    else:   # one tile: the door runs along the wall it sits in
                        left = solid[ty0][tx0 - 1] if tx0 > 0 else '#'
                        right = solid[ty0][tx0 + 1] if tx0 + 1 < W else '#'
                        axis = 1 if (left != '.' or right != '.') else 2
                    ln = tw if axis == 1 else th
                    k = 2 if kind == 'window' else (DOOR_KIND if kind == 'door' else GARAGE_KIND).get(str(p.get('kind', '')).lower(), 0 if kind == 'door' else 3)
                    key = str(p.get('key', '') or '-').replace(' ', '_')
                    ow = {'down': 1, 'right': 1, 'up': -1, 'left': -1}.get(str(p.get('opens', 'both')).lower(), 0)
                    if ow and ((axis == 1) != (str(p.get('opens')).lower() in ('up', 'down'))):
                        print('  %s: door at %d,%d opens %s, but it sits in a wall running the other way; ignoring' % (name, tx0, ty0, p.get('opens'))); ow = 0
                    objs.append('door %d %d %d %d %d %d %s %d' % (k, tx0, ty0, ln, axis, 1 if p.get('locked') else 0, key, ow))
                    for i2 in range(ln):   # the door replaces any wall painted under it
                        cx, cy = tx0 + (i2 if axis == 1 else 0), ty0 + (i2 if axis == 2 else 0)
                        if 0 <= cx < W and 0 <= cy < H: solid[cy][cx] = '.'
                elif kind == 'route':
                    routes.append((int(p.get('order', 0)), cx, cy))
                elif kind == 'pickup':
                    objs.append('pickup %.1f %.1f %s' % (cx, cy, str(p['item']).strip().replace(' ', '_') or 'crowbar'))
                elif kind == 'exit':
                    if w < 1 or h < 1:
                        fail('exit object needs to be a rectangle')
                    objs.append('exit %.1f %.1f %.1f %.1f' % (x, y, w, h))
                else:
                    print('  %s: ignoring object "%s" (class "%s")' % (name, o.get('name', ''), kind))
    if not seen.get('player1'):
        fail('no player1 object. Add a point object with class player1 where the players start.')

    lines = ['DTLEVEL 2', 'name %s' % (m.get('class') or name), 'size %d %d' % (W, H)]
    for y in range(H):
        row = []
        for x in range(W):
            s, f = solid[y][x], floor[y][x]
            if s == '.' and f is None:
                s = '#'                # nothing painted: outside the level, treat as solid
            ft, fv = f if f else (3, 0)          # concrete
            row.append('%s%02x%d' % (s, ft, fv))
        lines.append(' '.join(row))
    lines += marks + objs + ['route %d %.1f %.1f' % r for r in sorted(routes)]
    os.makedirs(OUT, exist_ok=True)
    out = os.path.join(OUT, name + '.lvl')
    open(out, 'w').write('\n'.join(lines) + '\n')
    nz = sum(int(l.split()[5]) for l in objs if l.startswith('zombies'))
    print('level %-12s %dx%d tiles, %d lights, %d zombies, exit: %s' % (name, W, H, seen.get('light', 0), nz, 'yes' if seen.get('exit') else 'NO'))


if __name__ == '__main__':
    files = sys.argv[1:] or sorted(glob.glob(os.path.join(SRC, '*.tmj')))
    for f in files:
        convert(f)
