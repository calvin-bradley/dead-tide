// DEAD TIDE: map (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ map
enum { T_FLOOR=0, T_WALL, T_CAB, T_CRATE, T_COUNTER, T_TABLE, T_BARREL, T_XBARREL };
enum { F_CARPET=0, F_TILE, F_WOOD, F_CONCRETE };
static unsigned char tmap[MH][MW], ftype[MH][MW], fvar[MH][MW], tmap0[MH][MW], deco[MH][MW], xhits[MH][MW]; static bool mapDirty=false;
typedef struct { int x,y,w,h,kind; } Room;
static Room rooms[160]; static int nrooms;

static int tileAt(int x,int y){ if(x<0||y<0||x>=MW||y>=MH) return T_WALL; return tmap[y][x]; }
static bool occl(int t){ return t==T_WALL||t==T_CAB||t==T_CRATE||t==T_COUNTER; }
static bool solidPx(float x,float y){ return tileAt((int)floorf(x/TS),(int)floorf(y/TS))!=T_FLOOR; }
static bool occlPx(float x,float y){ return occl(tileAt((int)floorf(x/TS),(int)floorf(y/TS))); }
