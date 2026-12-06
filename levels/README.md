# Making levels in Tiled

Levels are drawn in **Tiled** (free, mapeditor.org) and saved here as `.tmj` files.
`./build.sh pc` (and `pi`, `deploy`) turns each one into `assets/levels/NAME.lvl` for the game.

## Opening the files from Windows
The repo lives inside Ubuntu, so in Tiled use this path (paste it into the file dialog):

    \\wsl.localhost\Ubuntu\home\calvin\dead-tide\levels

1. **File > Open File or Project**, pick `dead-tide.tiled-project`. This teaches Tiled the object
   classes (player1, light, zombies...) and their settings.
2. Then open `street.tmj` from the Project panel on the left.

## Try a change
1. Paint something, move a light, drag a zombie area. Save (Ctrl+S).
2. In Ubuntu: `./build.sh pc && ./build/deadtide-pc --level street --windowed 1280 720`
3. On the Pi: `./build.sh deploy`, then run **Dead Tide Street** from Ports.

Add `--auto` to watch the CPU players run the level to the exit.

## A new level
**File > New > New Map**:
- Orientation **Orthogonal**, Tile layer format **CSV**, Render order **Right Down**
- Map size **Fixed**, up to **96 x 56** tiles for now
- Tile size **32 x 32**

Then **Map > Add External Tileset** and pick `dead-tide.tsx`. Save it in this folder as
`NAME.tmj` (choose "JSON map files" as the type). Run it with `--level NAME`.

## The tiles
The tileset is the game's own tile sheet (painted by `tools/tile_forge.py`), so what you paint is what you get.
Hover a tile in Tiled to see its name.
- **Floors:** 34 types, each a row of 8 variants. Mix the variants so floors don't look repeated
  (select a strip of variants and paint, or turn on Random mode, the dice button).
  Indoors: wood, dark wood, parquet, carpets, office carpet, kitchen, lino, bathroom, terracotta, grey tiles,
  shop vinyl, mall marble, metal plate, concrete. Outdoors: asphalt (plain, patched, cracked), pavement,
  kerbs (four directions, the name says where the road is), cobbles, block paving, gravel, grass, dead grass,
  mud, sand, dirt path, car park.
- **Solid:** wall, thin wall, arcade cabinet, crate (burns), counter, table, barrel, explosive barrel.
- **Thin wall** (a third of a tile): just paint it where the wall goes. The game joins each one up with the
  walls next to it, so straights, corners and T-junctions sort themselves out. Use thick walls for the
  outside of buildings and thin walls for rooms inside.
- Anywhere with nothing painted counts as outside the level (solid).
- Brick wall fronts and the soft shadows along walls are added by the game. Just paint plain wall.

## Markings and clutter
The bottom rows of the tileset are see-through tiles that sit on top of the floor: road lines, double
yellows, zebra stripes, zigzags, give way, stop lines, arrows, hatching, box junctions, parking bays,
plus manholes, drains, puddles, oil, cracks, tyre marks, litter, leaves, broken glass, blood and rubble.
- Paint them on their own layer above the floor (the street uses one called **markings**).
  Up to two can stack on the same square.
- They're drawn for a road running left to right. **Z** rotates the tile under your cursor, **X** and
  **Y** flip it, so one tile covers every direction.
- UK centre line: put `centre line dash` on every square along the middle of the road.

To change how a floor or marking looks, edit `tools/tile_forge.py` and run `./build.sh tiles`.

## Objects (object layer called objects)
Place with the point tool (I) or rectangle tool (R), then set **Class** in the Properties panel.

| Class | Shape | Settings |
|---|---|---|
| `player1`, `player2` | point | where the players start (player1 is required) |
| `light` | point | radius (Tiled pixels), color, intensity, flicker: none / bulb / neon / fire / screen |
| `zombies` | rectangle | count: how many start in this area |
| `exit` | rectangle | reaching it ends the level |
| `door` | rectangle over the doorway | kind: `swing` (a real leaf: walk into it and it swings away from you, barging it staggers zombies, it drifts shut and pushes whoever's in the way), `use` (A / E opens it away from you and shuts it; zombies bash it down), `slide` (A / E slides it into the wall) or `auto` (glass shop doors that part when anyone comes near, zombies too; shoot them out). locked + key: needs that key, or a crowbar held a few seconds. opens: `both`, or `up` / `down` / `left` / `right` for a one-way door (swing and use doors): from the other side it stays shut like a wall |
| `window` | rectangle over the gap | white frame and sill, glass: light and sight pass, people don't. A / E smashes it (so do bullets, zombies, explosions), then the jump button (B / Space) vaults through. Zombies climb in on their own |
| `garage` | rectangle over the doorway | kind: `roller` or `upandover`; A / E opens it slowly and noisily; locked + key work like doors |
| `route` | point | order: 1, 2, 3... The benchmark's path: in a benchmark run the CPU players visit these in order (through whatever doors and windows lie between), then loop. Normal play ignores them |
| `pickup` | point | item: `crowbar`, `medkit`, `ammo_pistol`, `shells`, `ammo_rifle`, `pistol`, `shotgun`, `rifle`, `knife`, `vest`, `riot_armour`, or anything else is a key name (e.g. `red` opens anything with key `red`) |

Doors, windows and garages can go straight on top of wall tiles: the game cuts the gap for you. Draw them
along the wall (two tiles wide across a 2-wide doorway). A crowbar forces any locked door or garage, but it
takes a few seconds of holding A / E and the noise brings zombies.

Test maps: `--level walltest` (every thin wall shape), `--level doortest` (one of everything),
`--level jumptest` (a row of tables to jump), `--level houses` (a full street: four buildings each side, every door type, windows into rooms, zombies in some).

See a whole map at once: `python3 tools/level_preview.py houses` writes `build/houses_preview.png`
(floors, walls, doors, windows, zombie areas, lights and pickups marked).

Zombies in a level stay dead (no respawning). The benchmark and stress test always use the
Light Lab map, not a level.

If the build says something's wrong (map set to Infinite, wrong tile size, no player1...), the message
tells you which Tiled setting to change.
