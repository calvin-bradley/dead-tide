# DEAD TIDE

Top-down zombie game for the Raspberry Pi 5 (Batocera, via Ports), written in C with raylib 5.5 on SDL2 / OpenGL ES 2.
Story-driven co-op, painted art, dynamic 2D lighting with real shadows, fire, line of sight.

Current state: **Light Lab v0.6**, the tech demo that set the render budget (960x540 scene, 320x180 lighting,
92 fps average / 70 fps 1% low on a Pi 5, no throttling over a 20 minute worst-case soak). The game itself is next.

## Layout
- `src/main.c`  pulls in every section, in order
- `levels/`     level maps drawn in Tiled (see levels/README.md); `--level NAME` to play one
- `src/game/`   one file per section: map, lights, fire, render, bench, stress, menu, loop...
  `tune.c` holds the live-tunable numbers
- `assets/`     built game art (sprite + normal atlases, tiles, effects). Generated, but committed so a build doesn't need Python.
- `art-src/`    source art: Riley Gombart's Top Down Survivor (CC-BY 3.0, see assets/CREDITS.txt)
- `tools/`      Python art pipeline (`build_assets.py`, `zombie.py`): needs numpy, scipy, pillow
- `packaging/`  Batocera Ports launchers, .keys files and the player README

## Controls
Pad: left stick move, right stick aim, right trigger fire, A use (doors, smash a window), B jump (vaults a smashed window when you are next to one), Y torch.
Keyboard + mouse: WASD move, mouse aim, left click fire, E use, Space jump / vault, F torch.
Jump hops over low things (tables, counters, crates, barrels), never through walls.

## Sound
Every sound is a file in `assets/sounds/`, listed in `assets/sounds/sounds.txt` (event, file(s), volume,
pitch wobble, voices, range). Save `sounds.txt` while the game runs and it reloads. The current files are
placeholders made by `tools/sound_forge.py` (`./build.sh sounds`); replace any of them with real recordings
(wav, ogg or mp3) by editing `sounds.txt`. Good free sources: Kenney's audio packs, the Sonniss GDC bundles,
Freesound (filter for CC0). Volume is in the START menu. If there's no sound under WSL, try
`sudo apt install libpulse0`.

## Playtesting on the PC
`./build/deadtide-pc --level houses --windowed 2560 1440` (Calvin's playtest size).

## Building (Linux x86_64)
```
./setup_deps.sh        # once: zig, raylib 5.5, SDL2 2.30.9 into ./deps
./build.sh pc          # PC build for quick tests: build/deadtide-pc
./build.sh package     # Pi 5 build + Ports zip: build/DeadTideLab.zip
./build.sh art         # rebuild assets/ from art-src/
```
PC test runs: `build/deadtide-pc --windowed 1280 720` (add `--test 300 shot.png` for a headless screenshot under xvfb-run).

## Live tuning
On first run the game writes `tune.txt` next to the program (on the Pi that's
`\\BATOCERA\share\roms\ports\DeadTideLab\tune.txt`). Edit and save it while the game is
running and the changes apply within half a second. Delete it to get the defaults back.
The benchmark and stress test always use the defaults.

## Installing on the Pi
Unzip `build/DeadTideLab.zip` into `/userdata/roms/ports/` (over the network: `\\BATOCERA\share\roms\ports`), then
Start > Game Settings > Update Gamelists. Output goes to `DeadTideLab/log.txt`.

## Credits
Survivor art and body parts: "Animated Top Down Survivor Player" by Riley Gombart, CC-BY 3.0.
