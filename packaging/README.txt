DEAD TIDE: LIGHT LAB v0.6 (with stress test)
Lighting and art tech demo for the Raspberry Pi 5 (Batocera Ports)

INSTALL
Copy DeadTideLab.sh, DeadTideBenchmark.sh, DeadTideLabStress.sh, their
.keys files and the DeadTideLab folder into /userdata/roms/ports/ (replace the old version,
the new assets folder must come with it).
Then Start > Game Settings > Update Gamelists.

WHAT'S NEW IN v0.6
- The final step that adds bloom, vignette and grain now runs at the game's
  own resolution, then the picture is simply scaled up to the TV. Before,
  it ran on every one of the 2 million pixels at 1080p and used about 7 ms
  of the frame. (Options: "Fast final pass" to compare.)
- Blood/body layer pieces that haven't been used yet are skipped.
- The benchmark has a stage running the old final pass for comparison.

WHAT CAME IN v0.5
- The benchmark is now a frame-exact replay (see BENCHMARK below).
- Fixed a zombie that was on fire carrying its fire into the next stage.

WHAT CAME IN v0.4
- Blood, bodies and scorch marks now live in small chunks instead of one
  huge texture, so the GPU isn't copying ~40 MB of memory every frame.
- Character art is packed at the size it's actually drawn (half the memory).
- Flames use one quad each instead of two.
- Benchmark records CPU time per stage, and only pauses if the Pi has
  warmed up.

WHAT CAME IN v0.3
- Painted art: animated survivors (rifle and handgun: idle, move, shoot,
  reload, with walking feet underneath) and four kinds of zombie built
  from the same art, with shambling walk and lunge attacks.
- Scene drawn at 1280x720 for detail, lighting drawn separately at
  320x180 (lighting is soft, so it doesn't need to be sharp).
- Fire: red barrels explode when shot twice (chain reactions, burning
  fuel, scorch marks). Wooden crates catch fire, burn, spread and
  collapse into charred debris, and their shadows go with them.
  Zombies catch fire, panic, spread it to each other and burn out.
  Every fire is a real light that casts shadows.
- The CPU players shoot barrels when a crowd gathers round one.
- Weapons have magazines and reload.

CONTROLS (pad)
Left stick       move
Right stick      aim
RT               fire (with the knife out: swing it)
LB               melee (gun butt, or the knife)
X                reload
RB / D-pad L R   change weapon
A                use: doors, windows, swap a gun on the floor, hold to revive your partner
                 (or to get yourself up when you're down)
B                jump / vault a broken window
D-pad down       hold to use a medkit
Y                torch on/off
START            options panel
SELECT           stats overlay on/off
START+SELECT     hold 1 second to quit (hotkey+start also quits)
Keyboard: WASD, mouse aim, left click fire, right click or V melee, R reload, Q / mouse wheel / 1 2 3 change
weapon, E use, Space jump, H medkit, F torch, Tab options, F1 stats.

With no pads plugged in both players are CPU and it plays itself.
Two pads: pad 1 is Player 1, pad 2 is Player 2. Use the keyboard or mouse and you become Player 1,
and the first pad takes Player 2 (so one person can play on the keyboard and one on a pad).

ON SCREEN
Each player has a health bar floating above them, amber for P1 and blue
for P2, so you can tell who is who in a crowd. Each gun has a red laser
sight that stops on the first wall, barrel or zombie it touches.
(Health doesn't go down yet, that comes with the real game.)

OPTIONS PANEL
Scene res: 640x360 / 960x540 / 1280x720 (default 960x540, which the
benchmark showed is the right target for the Pi)
Laser sights and health bars: on/off
Light buffer: half res (320x180, default) or full res (640x360)
Plus shadows, line of sight, normal-lit sprites, bloom, grain, zombie count.

BENCHMARK
Run "DeadTideLabBenchmark" from Ports. About 6 to 8 minutes.

It's a replay, like an old-school timedemo. Every stage resets the world
and draws exactly the same 1,620 frames (27 seconds of game), one game step
per frame, so every stage shows the same picture in the same order no matter
how fast or slow the Pi is running. The players walk a fixed tour: tiled
room, storeroom (where the barrels go up), arcade, bar, and back. The first
2 seconds of each stage are a warm-up and aren't counted.

Stage A (the default 960x540 setting) runs first and again last. The
difference between the two is the Pi's own run-to-run noise, so anything
smaller than that in the other results isn't a real difference.

Each stage also records a fingerprint of the game world at the end. The
"run" column says "same as A" when that stage replayed the identical game.
"No fires" and "600 zombies" are meant to be different runs and say so.

After each stage it checks the chip temperature. If it's more than 3C above
where it started, the screen goes black until it's back (90 s max).
Otherwise it goes straight on.

bench.txt columns: fps, average frame time, 1% low, then where the time goes
(game logic, CPU time preparing the frame, time in the buffer swap), then
GPU time per pass (measured on 1 in 30 frames, which are left out of the fps
figures): light and line-of-sight buffers, main scene, bloom, final upscale.
Press START or B to stop early (results so far are still saved).

STRESS TEST
Run "DeadTideLabStress" from Ports. It runs flat out for 20 minutes in the
worst case: 1280x720, full-res lights, 600 zombies, every effect on, vsync
off, with the benchmark route replayed back to back so barrels keep going
off. That works the Pi harder than real play (which has vsync on).

A graph at the bottom shows temperature (red) and frame rate (green) as it
goes, with a line at 80C where the Pi 5 starts throttling. Every 10 seconds
it logs the chip temperature, CPU clock, GPU clock and the firmware's own
throttle flags (via vcgencmd, if Batocera has it). At the end it writes
stress.txt with a verdict:
  PASS  - stayed well below the throttle point, clocks and frame rate held
  CHECK - no throttling, but something worth a look (e.g. ran hot)
  FAIL  - the Pi throttled; it needs better cooling for long sessions
Press START or B to stop early; the results so far are still saved.
(Also in the START menu, and on the command line as --stress MINUTES.)

Command line: --bench --res 0|1|2 --zombies N --noshadows --nolos
--halflight --fulllight --nobloom --nograin --windowed W H

CREDITS
See assets/CREDITS.txt. Survivor art by Riley Gombart (CC-BY 3.0).
