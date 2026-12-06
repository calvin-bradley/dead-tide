// DEAD TIDE: map (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ map
enum { T_FLOOR=0, T_WALL, T_CAB, T_CRATE, T_COUNTER, T_TABLE, T_BARREL, T_XBARREL, T_TWALL };   // T_TWALL: thin wall, joins up with its neighbours
enum { F_CARPET=0, F_TILE, F_WOOD, F_CONCRETE };   // Light Lab floors; levels use all NFLOOR types (tools/tile_forge.py FLOORS)
#define NFLOOR 56       /* room in the atlas; tools/tile_forge.py FLOORS says how many are painted */
#define CELL_WALL 448   /* tiles.png: 28 cells per row, 32 px + 2 px gutter; floor f variant v = f*8+v */
#define CELL_FACE 449
#define CELL_PROP 450   /* T_CAB..T_BARREL */
#define CELL_XBARREL 455
#define CELL_RUBBLE 456
#define CELL_TWALL 457
#define CELL_MARK 504   /* markings and clutter, drawn over the floor */
// Up to two marking tiles per cell: atlas cell (0 = none) and turn (bits 0-1: quarter turns clockwise, bit 2: mirrored)
static unsigned short ovl[2][MH][MW]; static unsigned char ovlT[2][MH][MW];
static unsigned char tmap[MH][MW], ftype[MH][MW], fvar[MH][MW], tmap0[MH][MW], deco[MH][MW], xhits[MH][MW]; static bool mapDirty=false, aoDirty=true;
typedef struct { int x,y,w,h,kind; } Room;
static Room rooms[160]; static int nrooms;

static int tileAt(int x,int y){ if(x<0||y<0||x>=MW||y>=MH) return T_WALL; return tmap[y][x]; }
static bool occl(int t){ return t==T_WALL||t==T_CAB||t==T_CRATE||t==T_COUNTER; }
// Thin walls: a 6-unit strip through the middle of the tile (from TW0 to TW1), with arms reaching out to
// any wall next to it. Inside a tile it's a 3x3 grid of blocks split at 0, TW0, TW1, 16.
#define TW0 5.0f
#define TW1 11.0f
static unsigned char twMask[MH][MW];   // arms: 1 up, 2 right, 4 down, 8 left
static bool joinsWall(int t){ return t==T_WALL||t==T_TWALL; }
static void buildThinMask(void){
    for(int y=0;y<MH;y++) for(int x=0;x<MW;x++){ int m=0; if(tmap[y][x]==T_TWALL){
        if(joinsWall(tileAt(x,y-1))) m|=1; if(joinsWall(tileAt(x+1,y))) m|=2; if(joinsWall(tileAt(x,y+1))) m|=4; if(joinsWall(tileAt(x-1,y))) m|=8; }
        twMask[y][x]=(unsigned char)m; }
}
// Is block (i,j) of tile (tx,ty) solid? i,j in 0..2 (left/middle/right, top/middle/bottom).
static bool blockSolid(int tx,int ty,int i,int j){
    int t=tileAt(tx,ty);
    if(t!=T_TWALL) return occl(t);
    int m=twMask[ty][tx];
    if(i==1&&j==1) return true; if(i==1&&j==0) return m&1; if(i==1&&j==2) return m&4; if(j==1&&i==0) return m&8; if(j==1&&i==2) return m&2;
    return false;
}
static int subIdx(float f){ return f<TW0?0: f<TW1?1: 2; }
static bool solidPx(float x,float y){ int tx=(int)floorf(x/TS), ty=(int)floorf(y/TS), t=tileAt(tx,ty);
    if(t==T_TWALL) return blockSolid(tx,ty,subIdx(x-tx*TS),subIdx(y-ty*TS)); return t!=T_FLOOR; }
static bool occlPx(float x,float y){ int tx=(int)floorf(x/TS), ty=(int)floorf(y/TS), t=tileAt(tx,ty);
    if(t==T_TWALL) return blockSolid(tx,ty,subIdx(x-tx*TS),subIdx(y-ty*TS)); return occl(t); }
// A box of half-size r is clear: corners, edge middles and centre, so thin walls can't slip between the corners.
static bool boxFree(float x,float y,float r){
    for(int j=-1;j<=1;j++) for(int i=-1;i<=1;i++) if(solidPx(x+i*r,y+j*r)) return false; return true; }
