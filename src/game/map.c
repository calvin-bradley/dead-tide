// DEAD TIDE: map (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ map
enum { T_FLOOR=0, T_WALL, T_CAB, T_CRATE, T_COUNTER, T_TABLE, T_BARREL, T_XBARREL, T_TWALL, T_DOOR, T_GLASS, T_GARAGE };
// T_TWALL: thin wall, joins up with its neighbours. T_DOOR / T_GLASS / T_GARAGE: a closed door, window or garage door
// (src/game/doors.c); a thin strip through the tile along doorAxis. Open doors are T_FLOOR until they close again.
enum { F_CARPET=0, F_TILE, F_WOOD, F_CONCRETE };   // Light Lab floors; levels use all NFLOOR types (tools/tile_forge.py FLOORS)
#define NFLOOR 56       /* room in the atlas; tools/tile_forge.py FLOORS says how many are painted */
#define CELL_WALL 448   /* tiles.png: 28 cells per row, 32 px + 2 px gutter; floor f variant v = f*8+v */
#define CELL_FACE 449
#define CELL_PROP 450   /* T_CAB..T_BARREL */
#define CELL_XBARREL 455
#define CELL_RUBBLE 456
#define CELL_TWALL 457
#define CELL_DOOR 458      /* door leaf, glass, smashed glass, roller shutter, up-and-over panel, crowbar, key */
#define CELL_GLASS 459
#define CELL_GLASSB 460
#define CELL_ROLLER 461
#define CELL_UPOVER 462
#define CELL_CROWBAR 463
#define CELL_KEY 464
#define CELL_FRAME 465     /* white window / shop door frame */
#define CELL_OUTLINE 466   /* wall outline (dark) and rim (faint light edge) */
#define CELL_RIM 467
#define CELL_GEAR 468     /* medkit, pistol ammo, shells, rifle ammo, pistol, shotgun, rifle, knife, vest, riot armour */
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
static unsigned char doorAxis[MH][MW]; // 1: door runs left-right (in a wall going across), 2: runs up-down
static unsigned char doorIdx[MH][MW];  // door number + 1, 0 = none (stays set while the door is open: it's the frame)
static bool doorSoft[MH][MW], doorClear[MH][MW];   // swing door (pushed, not a wall) / see-through (glass shop doors)
static unsigned short ovl0[2][MH][MW]; static unsigned char ovlT0[2][MH][MW];   // markings as the level started
static bool leafAt(float x,float y);   // a rigid door leaf here? (src/game/doors.c)
static bool isStrip(int t){ return t==T_TWALL||t==T_DOOR||t==T_GLASS||t==T_GARAGE; }
static bool joinsWall(int x,int y){ int t=tileAt(x,y); return t==T_WALL||t==T_TWALL||(x>=0&&y>=0&&x<MW&&y<MH&&doorIdx[y][x]); }
static void buildThinMask(void){
    for(int y=0;y<MH;y++) for(int x=0;x<MW;x++){ int m=0; if(tmap[y][x]==T_TWALL){
        if(joinsWall(x,y-1)) m|=1; if(joinsWall(x+1,y)) m|=2; if(joinsWall(x,y+1)) m|=4; if(joinsWall(x-1,y)) m|=8; }
        twMask[y][x]=(unsigned char)m; }
}
// Shape of tile (tx,ty) as a 3x3 grid of blocks: is block (i,j) solid to walk into? i,j in 0..2.
static bool blockShape(int tx,int ty,int i,int j){
    int t=tileAt(tx,ty);
    if(t==T_DOOR||t==T_GLASS||t==T_GARAGE) return doorAxis[ty][tx]==1 ? j==1 : i==1;
    if(t!=T_TWALL) return occl(t);
    int m=twMask[ty][tx];
    if(i==1&&j==1) return true; if(i==1&&j==0) return m&1; if(i==1&&j==2) return m&4; if(j==1&&i==0) return m&8; if(j==1&&i==2) return m&2;
    return false;
}
// Same, for blocking sight and light (glass lets light through).
static bool blockSolid(int tx,int ty,int i,int j){ int t=tileAt(tx,ty);
    if(t==T_GLASS||(t==T_DOOR&&doorClear[ty][tx])) return false; return blockShape(tx,ty,i,j); }
static int subIdx(float f){ return f<TW0?0: f<TW1?1: 2; }
static bool solidPx(float x,float y){ int tx=(int)floorf(x/TS), ty=(int)floorf(y/TS), t=tileAt(tx,ty);
    if(t==T_FLOOR) return leafAt(x,y);
    if(t==T_DOOR&&doorSoft[ty][tx]) return false;                 // swing doors get pushed, not walked into
    if(isStrip(t)) return blockShape(tx,ty,subIdx(x-tx*TS),subIdx(y-ty*TS)); return true; }
static bool occlPx(float x,float y){ int tx=(int)floorf(x/TS), ty=(int)floorf(y/TS), t=tileAt(tx,ty);
    if(isStrip(t)) return blockSolid(tx,ty,subIdx(x-tx*TS),subIdx(y-ty*TS)); return occl(t); }
// Can something walk through this tile for pathfinding? Zombies push through doors and climb windows;
// players path through doors (swing doors open, use doors open for the CPU player) but not windows.
static bool walkable(int t,bool zombie){ (void)zombie; return t==T_FLOOR || t==T_DOOR || t==T_GLASS; }   // the CPU player vaults windows too
// Low things you can jump over.
static bool isLow(int t){ return t==T_TABLE||t==T_COUNTER||t==T_CRATE||t==T_BARREL||t==T_XBARREL; }
// Walking from a towards b, where's the first spot that blocks sight/bullets? (a gun barrel poking through a thin wall)
static bool firstBlock(Vector2 a,Vector2 b,Vector2 *hit){
    float dx=b.x-a.x, dy=b.y-a.y, l=sqrtf(dx*dx+dy*dy); int n=(int)(l/1.5f)+1;
    for(int i=0;i<=n;i++){ float t=(float)i/n; float x=a.x+dx*t, y=a.y+dy*t; if(occlPx(x,y)){ *hit=v2(x,y); return true; } }
    return false; }
// A box of half-size r is clear: corners, edge middles and centre, so thin walls can't slip between the corners.
static bool boxFree(float x,float y,float r);
// Somehow inside something solid (a door shut on you, a shove into a corner)? Hop out to the nearest clear spot.
static void unstick(Vector2 *p,float r){
    if(boxFree(p->x,p->y,r)) return;
    for(float d=1;d<=12;d+=1) for(int k=0;k<16;k++){ float a=k*PI/8; float x=p->x+cosf(a)*d, y=p->y+sinf(a)*d;
        if(boxFree(x,y,r)){ p->x=x; p->y=y; return; } }
}
static bool boxFree(float x,float y,float r){
    for(int j=-1;j<=1;j++) for(int i=-1;i<=1;i++) if(solidPx(x+i*r,y+j*r)) return false; return true; }
