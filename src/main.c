// DEAD TIDE: Light Lab v0.6 (art test: painted sprites, split scene/light resolution, fire)
// Tech demo for the Raspberry Pi 5 (Batocera Ports).
// 2D shadow-casting lights, line of sight, normal-lit sprites, hordes.
// C + raylib 5.5 (SDL2 backend, OpenGL ES 2.0).

#include "raylib.h"
#include "rlgl.h"
#include "SDL.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#ifndef GIT_REV
#define GIT_REV "dev"
#endif

#define TS 16
#define MW 96
#define MH 56
#define WORLD_W (MW*TS)
#define WORLD_H (MH*TS)
#define SG 64
#define GW ((WORLD_W+SG-1)/SG)
#define GH ((WORLD_H+SG-1)/SG)
#define MAXSEG 8192
#define MAXL 512
#define MAXZ 1200
#define MAXP 3000
#define MAXSTAMP 1024
#define MAXTR 64
#define MAXFL 32
#define FLPOLY 700
#define STEP (1.0f/60.0f)


// Every section lives in src/game/ and is pulled in here, in this order.
// One compile unit keeps it simple: edit one small file, rebuild in seconds.
#include "game/rng.c"
#include "game/tune.c"
#include "game/map.c"
#include "game/lights.c"
#include "game/level.c"
#include "game/flowfield.c"
#include "game/entities.c"
#include "game/settings.c"
#include "game/textures.c"
#include "game/ao.c"
#include "game/shaders.c"
#include "game/input.c"
#include "game/state.c"
#include "game/sound.c"
#include "game/weapons.c"
#include "game/art.c"
#include "game/decals.c"
#include "game/particles.c"
#include "game/combat.c"
#include "game/fire.c"
#include "game/doors.c"
#include "game/render.c"
#include "game/bench.c"
#include "game/stress.c"
#include "game/menu.c"
#include "game/levelplay.c"
#include "game/loop.c"
