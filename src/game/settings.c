// DEAD TIDE: settings (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ settings
typedef struct { bool shadows, los, normals, bloom, grain; int lightsMode, resIdx; bool stats, vsync, halfLight, batch, lasers, hpBars, fastFinal, ao; } Settings;
static Settings S = { true, true, true, true, true, 0, 1, true, true, true, true, true, true, true, true };
static const int RESW[3]={640,960,1280}, RESH[3]={360,540,720};
#define VW 640
#define VH 360
static const char *LMODE[3]={"All","Half","Torches only"};
static int IW=640, IH=360;
