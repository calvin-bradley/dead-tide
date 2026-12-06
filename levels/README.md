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
- **Floors:** 24 types, each a row of 8 variants. Mix the variants so floors don't look repeated
  (in Tiled, select a strip of variants and paint, or use the Random mode, the dice button).
  Indoors: wood, dark wood, carpet red/blue, kitchen, lino, bathroom, grey tiles, concrete, stained concrete.
  Outdoors: asphalt, road dashes (across/down), road edges with double yellow lines, pavement, kerbs, grass.
- **Kerbs and road edges** come in four directions; the name says where the road (or kerb) is.
- **Solid:** wall, arcade cabinet, crate (burns), counter, table, barrel, explosive barrel.
- Anywhere with nothing painted counts as outside the level (solid).
- Brick wall fronts and the soft shadows along walls are added by the game. Just paint plain wall.

To change how a floor looks, edit its colours in `tools/tile_forge.py` and run `./build.sh tiles`.

Use two tile layers, **floor** and **walls**, so props can sit on top of a floor. The names don't
matter to the game. Hidden layers are skipped.

## Objects (object layer called objects)
Place with the point tool (I) or rectangle tool (R), then set **Class** in the Properties panel.

| Class | Shape | Settings |
|---|---|---|
| `player1`, `player2` | point | where the players start (player1 is required) |
| `light` | point | radius (Tiled pixels), color, intensity, flicker: none / bulb / neon / fire / screen |
| `zombies` | rectangle | count: how many start in this area |
| `exit` | rectangle | reaching it ends the level |

Zombies in a level stay dead (no respawning). The benchmark and stress test always use the
Light Lab map, not a level.

If the build says something's wrong (map set to Infinite, wrong tile size, no player1...), the message
tells you which Tiled setting to change.
