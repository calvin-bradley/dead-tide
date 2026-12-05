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

// ------------------------------------------------------------------ rng
static unsigned int rs = 0x9E3779B9u;
static unsigned int rnd(void){ rs ^= rs<<13; rs ^= rs>>17; rs ^= rs<<5; return rs; }
static float frnd(void){ return (rnd()&0xFFFFFF)/16777216.0f; }
static float frange(float a,float b){ return a+(b-a)*frnd(); }
static unsigned int ms = 1234567u;
static unsigned int mrnd(void){ ms ^= ms<<13; ms ^= ms>>17; ms ^= ms<<5; return ms; }
static float hn(int x,int y,int s){
    unsigned int h = (unsigned)x*374761393u + (unsigned)y*668265263u + (unsigned)s*2246822519u;
    h = (h^(h>>13))*1274126177u; return ((h^(h>>16))&0xffff)/65535.0f;
}
static float clampf(float v,float a,float b){ return v<a?a:(v>b?b:v); }
static float lenv(Vector2 v){ return sqrtf(v.x*v.x+v.y*v.y); }
static Vector2 v2(float x,float y){ Vector2 r={x,y}; return r; }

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

// ------------------------------------------------------------------ lights
enum { LK_LAMP, LK_NEON, LK_SCREEN, LK_FIRE, LK_TORCH, LK_FLASH };
enum { FL_NONE, FL_BULB, FL_NEON, FL_FIRE, FL_SCREEN };
typedef struct {
    Vector2 p; float r; Vector3 col; float inten; int kind, flick; float phase, timer; bool on;
    Vector2 dir; float cosO, cosI;
    Vector2 *poly; int npoly; float cur;
} Light;
static Light lights[MAXL]; static int nStatic, nLights;

typedef struct { Vector2 a,b; float nx,ny; } Seg;
static Seg segs[MAXSEG]; static int nsegs;
static int cellStart[GW*GH+1]; static int cellList[MAXSEG*8]; static int segStamp[MAXSEG], stampCur;

static void addLight(Vector2 p,float r,Vector3 col,float inten,int kind,int flick){
    if(nStatic>=MAXL-16) return;
    Light *L=&lights[nStatic++]; memset(L,0,sizeof(*L));
    L->p=p; L->r=r; L->col=col; L->inten=inten; L->kind=kind; L->flick=flick;
    L->phase=frange(0,100); L->on=true; L->cosO=-2; L->cosI=-1.5f; L->cur=inten;
}

static void bsp(int x,int y,int w,int h,int depth);
static void doorV(int sx,int y,int h){
    int dw = (mrnd()%4==0)?5:3; if(dw>h-2) dw=h-2;
    for(int t=0;t<80;t++){
        int d=y+(int)(mrnd()%(unsigned)(h-dw+1)); bool ok=true;
        for(int i=0;i<dw;i++) if(tmap[d+i][sx-1]!=T_FLOOR||tmap[d+i][sx+1]!=T_FLOOR) ok=false;
        if(ok){ for(int i=0;i<dw;i++){ tmap[d+i][sx]=T_FLOOR; ftype[d+i][sx]=ftype[d+i][sx-1]; } return; }
    }
    int d=y+h/2; for(int i=-1;i<=1;i++){ tmap[d+i][sx]=T_FLOOR; if(tmap[d+i][sx-1]!=T_FLOOR){tmap[d+i][sx-1]=T_FLOOR;} if(tmap[d+i][sx+1]!=T_FLOOR) tmap[d+i][sx+1]=T_FLOOR; }
}
static void doorH(int sy,int x,int w){
    int dw = (mrnd()%4==0)?5:3; if(dw>w-2) dw=w-2;
    for(int t=0;t<80;t++){
        int d=x+(int)(mrnd()%(unsigned)(w-dw+1)); bool ok=true;
        for(int i=0;i<dw;i++) if(tmap[sy-1][d+i]!=T_FLOOR||tmap[sy+1][d+i]!=T_FLOOR) ok=false;
        if(ok){ for(int i=0;i<dw;i++){ tmap[sy][d+i]=T_FLOOR; ftype[sy][d+i]=ftype[sy-1][d+i]; } return; }
    }
    int d=x+w/2; for(int i=-1;i<=1;i++){ tmap[sy][d+i]=T_FLOOR; tmap[sy-1][d+i]=T_FLOOR; tmap[sy+1][d+i]=T_FLOOR; }
}
static void bsp(int x,int y,int w,int h,int depth){
    bool canV=w>=20, canH=h>=14;
    bool stop = depth>=3 && w<30 && h<20 && (mrnd()%3==0);
    if(depth<7 && (canV||canH) && !stop){
        bool vert = canV && (!canH || w>h*1.3f || (w>=h*0.8f && (mrnd()&1)));
        if(vert){ int sx=x+7+(int)(mrnd()%(unsigned)(w-14)); bsp(x,y,sx-x,h,depth+1); bsp(sx+1,y,x+w-sx-1,h,depth+1); doorV(sx,y,h); }
        else    { int sy=y+5+(int)(mrnd()%(unsigned)(h-10)); bsp(x,y,w,sy-y,depth+1); bsp(x,sy+1,w,y+h-sy-1,depth+1); doorH(sy,x,w); }
        return;
    }
    int r=mrnd()%9, kind = r<3?F_CARPET:(r<5?F_TILE:(r<7?F_WOOD:F_CONCRETE));
    if(w*h>200 && mrnd()%2) kind=F_CARPET;
    for(int j=y;j<y+h;j++) for(int i=x;i<x+w;i++){ tmap[j][i]=T_FLOOR; ftype[j][i]=kind; fvar[j][i]=mrnd()%4; }
    if(nrooms<160){ Room R={x,y,w,h,kind}; rooms[nrooms++]=R; }
}
static bool clearAround(int x,int y){
    for(int j=-1;j<=1;j++) for(int i=-1;i<=1;i++) if(tileAt(x+i,y+j)!=T_FLOOR) return false;
    return true;
}
static Vector2 tc(int x,int y){ return v2((x+0.5f)*TS,(y+0.5f)*TS); }

static void lampsIn(Room *R,int n,Vector3 col,float r,float inten,int badPct){
    for(int k=0;k<n;k++) for(int t=0;t<40;t++){
        int x=R->x+1+(int)(mrnd()%(unsigned)(R->w-2)), y=R->y+1+(int)(mrnd()%(unsigned)(R->h-2));
        if(!clearAround(x,y)) continue;
        bool near=false; for(int l=0;l<nStatic;l++){ Vector2 d={lights[l].p.x-(x+0.5f)*TS, lights[l].p.y-(y+0.5f)*TS}; if(lights[l].kind==LK_LAMP && lenv(d)<5*TS) near=true; }
        if(near) continue;
        addLight(tc(x,y),r,col,inten,LK_LAMP,(int)(mrnd()%100)<badPct?FL_BULB:FL_NONE); break;
    }
}
static const Vector3 PAL[5]={{0.25f,0.85f,1.0f},{1.0f,0.3f,0.7f},{0.4f,1.0f,0.5f},{1.0f,0.75f,0.25f},{0.6f,0.45f,1.0f}};

static void furnish(Room *R){
    int x=R->x,y=R->y,w=R->w,h=R->h; bool dark = mrnd()%8==0;
    switch(R->kind){
    case F_CARPET:
        for(int cx=x+1;cx<x+w-1;cx+=3){
            if(tileAt(cx,y-1)==T_FLOOR||tileAt(cx-1,y)!=T_FLOOR&&cx==x) continue;
            if(tileAt(cx,y-1)!=T_WALL) continue;
            tmap[y][cx]=T_CAB;
            addLight(v2((cx+0.5f)*TS,(y+1)*TS+3),70,PAL[mrnd()%5],0.9f,LK_SCREEN,FL_SCREEN);
        }
        if(h>=10) for(int cx=x+3;cx<x+w-3;cx+=3){
            int yy=y+h/2; if(!clearAround(cx,yy)) continue;
            tmap[yy][cx]=T_CAB;
            addLight(v2((cx+0.5f)*TS,(yy+1)*TS+3),70,PAL[mrnd()%5],0.9f,LK_SCREEN,FL_SCREEN);
        }
        if(tileAt(x+w/2,y+h)==T_WALL && tileAt(x+w/2,y+h-1)==T_FLOOR)
            addLight(v2((x+w/2+0.5f)*TS,(y+h)*TS-3),160,(mrnd()&1)?PAL[0]:PAL[1],1.1f,LK_NEON,FL_NEON);
        if(!dark && mrnd()%2) lampsIn(R,1,(Vector3){1.0f,0.82f,0.6f},150,0.8f,40);
        if(mrnd()%2) for(int t=0;t<30;t++){ int tx=x+1+(int)(mrnd()%(unsigned)(w-2)), ty=y+1+(int)(mrnd()%(unsigned)(h-2)); if(clearAround(tx,ty)){ tmap[ty][tx]=T_XBARREL; break; } }
        break;
    case F_TILE:
        for(int j=y+1;j<y+h-1;j++) if(tileAt(x-1,j)==T_WALL) tmap[j][x]=T_COUNTER;
        if(!dark) lampsIn(R,1+(w*h)/90,(Vector3){0.75f,0.9f,1.0f},150,0.95f,45);
        break;
    case F_WOOD:
        for(int i=x+2;i<x+w-2;i++) if(tileAt(i,y-1)==T_WALL) tmap[y][i]=T_COUNTER;
        for(int k=0;k<(w*h)/30;k++){ int tx=x+2+(int)(mrnd()%(unsigned)(w-4>1?w-4:1)), ty=y+3+(int)(mrnd()%(unsigned)(h-5>1?h-5:1));
            if(clearAround(tx,ty)&&clearAround(tx+1,ty)){ tmap[ty][tx]=T_TABLE; tmap[ty][tx+1]=T_TABLE; } }
        if(!dark) lampsIn(R,2+(w*h)/120,(Vector3){1.0f,0.7f,0.42f},140,1.0f,15);
        for(int t=0;t<30;t++){ int tx=x+1+(int)(mrnd()%(unsigned)(w-2)), ty=y+1+(int)(mrnd()%(unsigned)(h-2)); if(clearAround(tx,ty)){ tmap[ty][tx]=T_XBARREL; break; } }
        for(int k=0;k<2;k++) for(int t=0;t<30;t++){ int tx=x+1+(int)(mrnd()%(unsigned)(w-2)), ty=y+1+(int)(mrnd()%(unsigned)(h-2)); if(clearAround(tx,ty)){ tmap[ty][tx]=T_CRATE; break; } }
        break;
    default:
        for(int k=0;k<(w*h)/16;k++){ int tx=x+2+(int)(mrnd()%(unsigned)(w-4>1?w-4:1)), ty=y+2+(int)(mrnd()%(unsigned)(h-4>1?h-4:1));
            if(clearAround(tx,ty)) tmap[ty][tx]=T_CRATE; }
        for(int k=0;k<1+(w*h)/60;k++) for(int t=0;t<30;t++){ int tx=x+2+(int)(mrnd()%(unsigned)(w-4>1?w-4:1)), ty=y+2+(int)(mrnd()%(unsigned)(h-4>1?h-4:1));
            if(clearAround(tx,ty)){ tmap[ty][tx]=T_XBARREL; break; } }
        for(int t=0;t<40;t++){ int tx=x+2+(int)(mrnd()%(unsigned)(w-4>1?w-4:1)), ty=y+2+(int)(mrnd()%(unsigned)(h-4>1?h-4:1));
            if(clearAround(tx,ty)){ tmap[ty][tx]=T_BARREL; addLight(tc(tx,ty),180,(Vector3){1.0f,0.5f,0.18f},1.3f,LK_FIRE,FL_FIRE); break; } }
        if(!dark && mrnd()%2) lampsIn(R,1,(Vector3){1.0f,0.85f,0.7f},130,0.7f,70);
        break;
    }
}

static void buildSegments(void){
    nsegs=0;
    for(int y=0;y<=MH;y++){ int run=0; float sx=0;
        for(int x=0;x<=MW;x++){
            int code=0; if(x<MW){ bool a=occl(tileAt(x,y-1)), b=occl(tileAt(x,y)); code = a!=b ? (a?1:2) : 0; }
            if(code!=run){ if(run&&nsegs<MAXSEG){ segs[nsegs].a=v2(sx,y*TS); segs[nsegs].b=v2(x*TS,y*TS); segs[nsegs].nx=0; segs[nsegs].ny=run==1?1:-1; nsegs++; } run=code; sx=x*TS; }
        } }
    for(int x=0;x<=MW;x++){ int run=0; float sy=0;
        for(int y=0;y<=MH;y++){
            int code=0; if(y<MH){ bool a=occl(tileAt(x-1,y)), b=occl(tileAt(x,y)); code = a!=b ? (a?1:2) : 0; }
            if(code!=run){ if(run&&nsegs<MAXSEG){ segs[nsegs].a=v2(x*TS,sy); segs[nsegs].b=v2(x*TS,y*TS); segs[nsegs].nx=run==1?1:-1; segs[nsegs].ny=0; nsegs++; } run=code; sy=y*TS; }
        } }
    static int cnt[GW*GH]; memset(cnt,0,sizeof cnt);
    for(int pass=0;pass<2;pass++){
        if(pass==1){ cellStart[0]=0; for(int c=0;c<GW*GH;c++) cellStart[c+1]=cellStart[c]+cnt[c]; memset(cnt,0,sizeof cnt); }
        for(int s=0;s<nsegs;s++){
            int x0=(int)(fminf(segs[s].a.x,segs[s].b.x)/SG), x1=(int)(fmaxf(segs[s].a.x,segs[s].b.x)/SG);
            int y0=(int)(fminf(segs[s].a.y,segs[s].b.y)/SG), y1=(int)(fmaxf(segs[s].a.y,segs[s].b.y)/SG);
            for(int cy=y0;cy<=y1;cy++) for(int cx=x0;cx<=x1;cx++){ if(cx<0||cy<0||cx>=GW||cy>=GH) continue;
                int c=cy*GW+cx; if(pass==1) cellList[cellStart[c]+cnt[c]]=s; cnt[c]++; }
        }
    }
}

static int cmpf(const void *a,const void *b){ float x=*(const float*)a,y=*(const float*)b; return (x>y)-(x<y); }
// Visibility polygon from P within a square of half-size R. Rays that hit a wall go pen px into it,
// so the facing edge of a wall top picks up light.
typedef struct { float d; int id; } Cand;
static int cmpc(const void *a,const void *b){ float x=((const Cand*)a)->d,y=((const Cand*)b)->d; return (x>y)-(x<y); }
static int visPoly(Vector2 P,float R,float pen,Vector2 *out,int maxOut){
    static Cand cand[4096]; static Seg cs[4096]; static float cd[4096]; static float ang[20000]; int nc=0, na=0; stampCur++;
    int x0=(int)((P.x-R)/SG), x1=(int)((P.x+R)/SG), y0=(int)((P.y-R)/SG), y1=(int)((P.y+R)/SG);
    if(x0<0)x0=0; if(y0<0)y0=0; if(x1>=GW)x1=GW-1; if(y1>=GH)y1=GH-1;
    for(int cy=y0;cy<=y1;cy++) for(int cx=x0;cx<=x1;cx++){ int c=cy*GW+cx;
        for(int k=cellStart[c];k<cellStart[c+1];k++){ int id=cellList[k]; if(segStamp[id]==stampCur) continue; segStamp[id]=stampCur;
            Seg *g=&segs[id]; if((P.x-g->a.x)*g->nx+(P.y-g->a.y)*g->ny<=0) continue;   // back-facing: a front face is always hit first
            float qx=clampf(P.x,fminf(g->a.x,g->b.x),fmaxf(g->a.x,g->b.x)), qy=clampf(P.y,fminf(g->a.y,g->b.y),fmaxf(g->a.y,g->b.y));
            float d=sqrtf((qx-P.x)*(qx-P.x)+(qy-P.y)*(qy-P.y)); if(d>R*1.415f) continue;
            if(nc<4096){ cand[nc].d=d; cand[nc].id=id; nc++; } } }
    qsort(cand,nc,sizeof(Cand),cmpc);
    for(int i=0;i<nc;i++){ cs[i]=segs[cand[i].id]; cd[i]=cand[i].d; }
    for(int i=0;i<nc&&na<19900;i++){ Seg s=cs[i];
        for(int e=0;e<2;e++){ Vector2 q=e?s.b:s.a;
            if(fabsf(q.x-P.x)<=R&&fabsf(q.y-P.y)<=R){ float a=atan2f(q.y-P.y,q.x-P.x); ang[na++]=a-0.0003f; ang[na++]=a+0.0003f; } } }
    for(int k=0;k<48;k++) ang[na++]=-PI+k*(2*PI/48);
    qsort(ang,na,sizeof(float),cmpf);
    int m=0; for(int i=0;i<na;i++) if(m==0||ang[i]-ang[m-1]>0.00005f) ang[m++]=ang[i]; na=m;
    int n=0;
    for(int i=0;i<na&&n<maxOut;i++){
        float dx=cosf(ang[i]), dy=sinf(ang[i]);
        float tsq=R, t=tsq; bool hit=false;
        for(int j=0;j<nc;j++){ if(cd[j]>=t) break; Seg *g=&cs[j];
            float ex=g->b.x-g->a.x, ey=g->b.y-g->a.y, den=dx*ey-dy*ex; if(fabsf(den)<1e-9f) continue;
            float ax=g->a.x-P.x, ay=g->a.y-P.y, tt=(ax*ey-ay*ex)/den; if(tt<=0||tt>=t) continue;
            float u=(ax*dy-ay*dx)/den; if(u<0||u>1) continue; t=tt; hit=true; }
        if(hit) t+=pen; if(t>tsq) t=tsq;
        out[n++]=v2(P.x+dx*t,P.y+dy*t);
    }
    return n;
}

// ------------------------------------------------------------------ flow fields
static unsigned short distP[MH][MW], distA[MH][MW], distB[MH][MW];
static void bfs(unsigned short d[MH][MW],Vector2 *src,int ns){
    static int q[MW*MH]; int qh=0,qt=0;
    for(int y=0;y<MH;y++) for(int x=0;x<MW;x++) d[y][x]=65535;
    for(int i=0;i<ns;i++){ int x=(int)(src[i].x/TS), y=(int)(src[i].y/TS); if(tileAt(x,y)!=T_FLOOR) continue; if(d[y][x]){ d[y][x]=0; q[qt++]=y*MW+x; } }
    static const int dx[4]={1,-1,0,0}, dy[4]={0,0,1,-1};
    while(qh<qt){ int c=q[qh++], x=c%MW, y=c/MW;
        for(int k=0;k<4;k++){ int nx=x+dx[k], ny=y+dy[k]; if(tileAt(nx,ny)!=T_FLOOR) continue;
            if(d[ny][nx]==65535){ d[ny][nx]=d[y][x]+1; q[qt++]=ny*MW+nx; } } }
}
static bool stepField(unsigned short d[MH][MW],Vector2 p,Vector2 *dir){
    int x=(int)(p.x/TS), y=(int)(p.y/TS); if(tileAt(x,y)!=T_FLOOR) return false;
    int best=d[y][x]; if(best==65535) return false; int bx=x,by=y;
    for(int j=-1;j<=1;j++) for(int i=-1;i<=1;i++){ if(!i&&!j) continue; int nx=x+i, ny=y+j;
        if(tileAt(nx,ny)!=T_FLOOR) continue; if(i&&j&&(tileAt(x+i,y)!=T_FLOOR||tileAt(x,y+j)!=T_FLOOR)) continue;
        if(d[ny][nx]<best){ best=d[ny][nx]; bx=nx; by=ny; } }
    if(bx==x&&by==y) return false;
    Vector2 t=tc(bx,by); Vector2 v={t.x-p.x,t.y-p.y}; float l=lenv(v); if(l<0.01f) return false;
    dir->x=v.x/l; dir->y=v.y/l; return true;
}

// ------------------------------------------------------------------ entities
typedef struct { Vector2 p; float ang, speed, anim; int hp, var, hit, dead, runner; float wander; int aware; float burn; int attackT; } Zombie;
static Zombie zs[MAXZ]; static int nz=300, nzActive;
typedef struct { Vector2 p, vel; float aim, aimT; int cd, pad; bool ai, torch, human; Color col; int target; int retarget; float fireHeld; int weapon, ammo, reload, shootT; float animT, feetT, moveAng; bool moving; Vector2 aimPt; bool aimBarrel; int hp, maxHp; } Player;
static Player pl[2];
typedef struct { Vector2 p,v; int life; } Part; static Part parts[MAXP]; static int nparts;
typedef struct { int kind; Vector2 p; float rot, size; int var; Color c; } Stamp; static Stamp stamps[MAXSTAMP]; static int nstamps;
typedef struct { Vector2 a,b; int life; } Tracer; static Tracer tracers[MAXTR];
typedef struct { Vector2 p; int life, maxLife; float r, inten; Vector3 col; int n; Vector2 poly[FLPOLY]; } Flash; static Flash flashes[MAXFL];
static int zhead[MW*MH], znext[MAXZ];

static void addStamp(int kind,Vector2 p,float rot,float size,int var,Color c){ if(nstamps<MAXSTAMP){ Stamp s={kind,p,rot,size,var,c}; stamps[nstamps++]=s; } }

static bool clearLine(Vector2 a,Vector2 b){
    Vector2 d={b.x-a.x,b.y-a.y}; float l=lenv(d); int n=(int)(l/4)+1;
    for(int i=1;i<n;i++){ float t=(float)i/n; if(occlPx(a.x+d.x*t,a.y+d.y*t)) return false; }
    return true;
}
static Vector2 randomFloorFar(float minD){
    for(int t=0;t<400;t++){ int x=1+rnd()%(MW-2), y=1+rnd()%(MH-2); if(tmap[y][x]!=T_FLOOR) continue;
        Vector2 p=tc(x,y); bool ok=true; for(int i=0;i<2;i++){ Vector2 d={p.x-pl[i].p.x,p.y-pl[i].p.y}; if(lenv(d)<minD) ok=false; }
        if(ok) return p; }
    return tc(MW/2,MH/2);
}
static void spawnZombie(Zombie *z){
    memset(z,0,sizeof *z);   // clears burn/attack state too, or a burning zombie would carry into the next stage
    z->p=randomFloorFar(320); z->ang=frange(-PI,PI); z->runner = rnd()%10==0;
    z->speed = z->runner? frange(0.95f,1.15f) : frange(0.3f,0.55f);
    z->hp = z->runner?2:3; z->var=rnd()%4; z->hit=0; z->dead=0; z->anim=frange(0,4); z->wander=frange(-PI,PI); z->aware=0;
}

// ------------------------------------------------------------------ settings
typedef struct { bool shadows, los, normals, bloom, grain; int lightsMode, resIdx; bool stats, vsync, halfLight, batch, lasers, hpBars, fastFinal; } Settings;
static Settings S = { true, true, true, true, true, 0, 1, true, true, true, true, true, true, true };
static const int RESW[3]={640,960,1280}, RESH[3]={360,540,720};
#define VW 640
#define VH 360
static const char *LMODE[3]={"All","Half","Torches only"};
static int IW=640, IH=360;

// ------------------------------------------------------------------ textures
static Texture2D texTiles, texSpr, texNrm;
static void px(Image *im,int x,int y,Color c){ if(x<0||y<0||x>=im->width||y>=im->height) return; ((Color*)im->data)[y*im->width+x]=c; }
static Color shade(Color c,float f){ Color r={(unsigned char)clampf(c.r*f,0,255),(unsigned char)clampf(c.g*f,0,255),(unsigned char)clampf(c.b*f,0,255),c.a}; return r; }

static void genTiles(void){
    Image im=GenImageColor(256,32,BLANK);
    for(int v=0;v<4;v++) for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // carpet
        Color c={34,18,52,255}; c=shade(c,0.85f+0.3f*hn(x,y,v));
        float h=hn(x/2,y/2,v+7);
        if(h>0.9f){ int k=(int)(hn(x/2,y/2,v+9)*3); Color cc[3]={{40,130,150,255},{150,50,100,255},{160,135,50,255}}; c=shade(cc[k],0.8f+0.2f*hn(x,y,3)); }
        px(&im,v*16+x,y,c); }
    for(int v=0;v<2;v++) for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // tiles
        bool g=(x%8==0)||(y%8==0); int sq=((x/8)+(y/8)+v)&1;
        Color c = g?(Color){80,86,84,255}:(sq?(Color){190,195,186,255}:(Color){162,170,164,255});
        c=shade(c,0.9f+0.12f*hn(x,y,v+20)); if(hn(x,y,v+30)>0.93f) c=shade(c,0.7f);
        px(&im,64+v*16+x,y,c); }
    for(int v=0;v<2;v++) for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // wood
        int pk=y/4; Color c={112,76,46,255}; c=shade(c,0.8f+0.35f*hn(pk,v,40));
        c=shade(c,0.9f+0.15f*hn(x/3,y,41+v)); if(y%4==3) c=(Color){58,38,24,255};
        if(x==((pk*7+v*5)%16)) c=shade(c,0.55f);
        px(&im,96+v*16+x,y,c); }
    for(int v=0;v<2;v++) for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // concrete
        Color c={92,92,96,255}; c=shade(c,0.85f+0.25f*hn(x,y,v+50)); if(hn(x/2,y,v+51)>0.95f) c=shade(c,0.6f);
        px(&im,128+v*16+x,y,c); }
    for(int v=0;v<2;v++) for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // wall top / wall with front face
        Color c={84,86,100,255}; c=shade(c,0.9f+0.15f*hn(x,y,60)); if(x==0||y==0) c=shade(c,1.12f);
        if(v==1&&y>=10){ c=(Color){96,84,86,255}; if(y==10) c=(Color){30,30,38,255}; else if((y-11)%3==2||((x+((y-11)/3)*4)%8==0)) c=(Color){70,60,62,255}; c=shade(c,0.92f+0.1f*hn(x,y,61)); }
        px(&im,160+x,v*16+y,c); }
    for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // cabinet
        Color c={26,22,36,255}; if(x==0||y==0) c=(Color){54,48,70,255}; if(x==15||y==15) c=(Color){14,12,20,255};
        if(y>=12&&y<15&&x>1&&x<14) c=(Color){48,44,60,255};
        if(y==13&&(x==4||x==7||x==10)) c=(x==4)?(Color){220,60,60,255}:(x==7?(Color){60,120,230,255}:(Color){230,200,60,255});
        px(&im,176+x,y,c); }
    for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // crate
        Color c={126,90,50,255}; c=shade(c,0.85f+0.2f*hn(x,y,70));
        if(x<2||y<2||x>13||y>13) c=(Color){82,56,30,255}; if(abs(x-y)<=1||abs(x+y-15)<=1) c=(Color){100,70,38,255};
        px(&im,192+x,y,c); }
    for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // counter
        Color c={150,156,162,255}; c=shade(c,0.92f+0.1f*hn(x,y,80)); if(x==0||x==15||y==0||y==15) c=(Color){96,100,108,255};
        if(x>4&&x<11&&y>4&&y<11) c=(Color){120,126,134,255}; px(&im,208+x,y,c); }
    for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // table (with alpha)
        if(y<2||y>13) continue; Color c={98,62,36,255}; c=shade(c,0.85f+0.25f*hn(x/4,y,90)); if(y==2||y==13) c=(Color){64,40,22,255};
        px(&im,224+x,y,c); }
    for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // barrel
        float d=sqrtf((x-7.5f)*(x-7.5f)+(y-7.5f)*(y-7.5f)); if(d>6.8f) continue;
        Color c = d>5.6f?(Color){72,42,26,255}:(Color){28,18,14,255}; if(d>5.6f) c=shade(c,0.8f+0.4f*hn(x,y,95));
        px(&im,240+x,y,c); }
    texTiles=LoadTextureFromImage(im); UnloadImage(im); SetTextureFilter(texTiles,TEXTURE_FILTER_POINT);
}

// sprite height-field painter: draws an ellipse into height+albedo buffers
static float hb[16*16]; static Color cb[16*16];
static void hEll(float cx,float cy,float rx,float ry,float base,float amp,Color c,float noise,int seed){
    for(int y=0;y<16;y++) for(int x=0;x<16;x++){
        float dx=(x+0.5f-cx)/rx, dy=(y+0.5f-cy)/ry, q=1-dx*dx-dy*dy; if(q<=0) continue;
        float h=base+amp*sqrtf(q); if(h<=hb[y*16+x]) continue;
        hb[y*16+x]=h; cb[y*16+x]=shade(c,1.0f-noise+noise*2*hn(x,y,seed)); }
}
static void flushSprite(Image *alb,Image *nrm,int ox,int oy){
    for(int y=0;y<16;y++) for(int x=0;x<16;x++){ if(hb[y*16+x]>0) continue; bool edge=false;
        for(int j=-1;j<=1;j++) for(int i=-1;i<=1;i++){ int xx=x+i,yy=y+j; if(xx>=0&&yy>=0&&xx<16&&yy<16&&hb[yy*16+xx]>0.0001f&&(i==0||j==0)) edge=true; }
        if(edge){ px(alb,ox+x,oy+y,(Color){14,12,14,255}); px(nrm,ox+x,oy+y,(Color){128,128,255,255}); } }
    for(int y=0;y<16;y++) for(int x=0;x<16;x++){
        float h=hb[y*16+x]; if(h<=0) continue;
        #define H(i,j) ((i)<0||(j)<0||(i)>15||(j)>15?0:hb[(j)*16+(i)])
        float gx=(H(x+1,y)-H(x-1,y))*0.5f, gy=(H(x,y+1)-H(x,y-1))*0.5f;
        float nx=-gx*2.2f, ny=-gy*2.2f, nzz=1; float l=sqrtf(nx*nx+ny*ny+nzz*nzz); nx/=l; ny/=l; nzz/=l;
        px(alb,ox+x,oy+y,cb[y*16+x]);
        Color n={(unsigned char)(nx*127+128),(unsigned char)(ny*127+128),(unsigned char)(nzz*127+128),255}; px(nrm,ox+x,oy+y,n);
    }
}
static void genSprites(void){
    Image alb=GenImageColor(64,96,BLANK), nrm=GenImageColor(64,96,BLANK);
    Color shirts[4]={{70,84,52,255},{104,48,52,255},{50,62,96,255},{150,140,120,255}};
    Color skin={138,150,102,255}, skinD={96,108,72,255};
    for(int v=0;v<4;v++) for(int f=0;f<4;f++){ // zombies, facing +x
        memset(hb,0,sizeof hb); float sw=(f==1)?1.2f:(f==3?-1.2f:0);
        hEll(9+sw,4.2f,4.0f,1.6f,0.25f,0.35f,skin,0.1f,v*7+f);   // left arm
        hEll(9-sw,11.8f,4.0f,1.6f,0.25f,0.35f,skin,0.1f,v*7+f+1); // right arm
        hEll(6.6f,8,3.6f,6.0f,0.2f,0.6f,shirts[v],0.15f,v*3);     // shoulders
        hEll(7.8f,8,3.0f,3.0f,0.7f,0.5f,skin,0.12f,v);           // head
        hEll(6.6f,8,1.6f,2.4f,0.95f,0.2f,skinD,0.1f,v+40);         // hair/back of head
        for(int k=0;k<3;k++){ int bx=3+(int)(hn(v,k,f*0+5)*6), by=4+(int)(hn(k,v,6)*8); if(hb[by*16+bx]>0&&hb[by*16+bx]<0.8f) cb[by*16+bx]=(Color){92,18,20,255}; }
        flushSprite(&alb,&nrm,f*16,v*16);
    }
    Color jk[2]={{224,180,35,255},{47,163,160,255}};
    for(int p=0;p<2;p++) for(int f=0;f<2;f++){ // players
        memset(hb,0,sizeof hb); Color sk={217,180,143,255};
        for(int x=8;x<16;x++) for(int y=9;y<11;y++){ hb[y*16+x]=0.9f; cb[y*16+x]=(Color){24,26,30,255}; } // gun
        hEll(10,4.5f,3.0f,1.5f,0.3f,0.3f,jk[p],0.08f,p);
        hEll(9.5f,10.5f,2.6f,1.5f,0.3f,0.3f,sk,0.05f,p+1);
        hEll(6.4f,8,3.4f,5.8f,0.2f,0.6f,jk[p],0.08f,p+3);
        hEll(7.6f,8,2.9f,2.9f,0.7f,0.5f,sk,0.06f,p+4);
        hEll(6.6f,8,2.0f,2.6f,0.95f,0.25f,(Color){58,42,30,255},0.1f,p+5);
        if(f==1) for(int x=14;x<16;x++) for(int y=9;y<11;y++){ hb[y*16+x]=1; cb[y*16+x]=(Color){255,240,190,255}; }
        flushSprite(&alb,&nrm,p*32+f*16,64);
    }
    for(int v=0;v<4;v++){ // dead bodies (albedo only use)
        memset(hb,0,sizeof hb);
        hEll(6,8,5.5f,3.4f,0.2f,0.5f,shirts[v],0.15f,v+60);
        hEll(12.5f,8.5f,2.6f,2.6f,0.5f,0.4f,skin,0.12f,v+61);
        hEll(6,3,3.6f,1.4f,0.2f,0.3f,skin,0.1f,v+62); hEll(4,13,3.6f,1.4f,0.2f,0.3f,skin,0.1f,v+63);
        for(int k=0;k<4;k++){ int bx=3+(int)(hn(v,k,66)*8), by=6+(int)(hn(k,v,67)*4); if(hb[by*16+bx]>0) cb[by*16+bx]=(Color){92,18,20,255}; }
        flushSprite(&alb,&nrm,v*16,80);
    }
    texSpr=LoadTextureFromImage(alb); texNrm=LoadTextureFromImage(nrm);
    SetTextureFilter(texSpr,TEXTURE_FILTER_POINT); SetTextureFilter(texNrm,TEXTURE_FILTER_POINT);
    UnloadImage(alb); UnloadImage(nrm);
}

// ------------------------------------------------------------------ shaders (GLSL ES 1.00)
static const char *VS_LIGHT =
"#version 100\n"
"attribute vec3 vertexPosition; attribute vec2 vertexTexCoord; attribute vec4 vertexColor; uniform mat4 mvp;\n"
"varying vec2 vRel; varying vec4 vCol; varying float vRad;\n"
"void main(){ vRel=vertexPosition.xy-vertexTexCoord; vCol=vertexColor; vRad=vertexPosition.z; gl_Position=mvp*vec4(vertexPosition.xy,0.0,1.0); }\n";
#define FS_PREC "#version 100\n#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n"
static const char *FS_LIGHT = FS_PREC
"varying vec2 vRel; varying vec4 vCol; varying float vRad;\n"
"void main(){ float d=length(vRel); float a=clamp(1.0-d/vRad,0.0,1.0); a=a*a*(0.6+0.4*a); gl_FragColor=vec4(vCol.rgb*a,1.0); }\n";
static const char *FS_CONE = FS_PREC
"varying vec2 vRel; varying vec4 vCol; varying float vRad; uniform vec2 ldir; uniform float cosO, cosI;\n"
"void main(){ float d=length(vRel); float a=clamp(1.0-d/vRad,0.0,1.0); a=a*a*(0.6+0.4*a);\n"
" float c=dot(vRel/max(d,0.001),ldir); float cone=smoothstep(cosO,cosI,c); cone=max(cone,clamp(1.0-d/30.0,0.0,1.0)*0.35);\n"
" gl_FragColor=vec4(vCol.rgb*a*cone,1.0); }\n";

static const char *FS_LIT =
"#version 100\nprecision mediump float;\n"
"varying vec2 fragTexCoord; varying vec4 fragColor;\n"
"uniform sampler2D texture0; uniform sampler2D texLight; uniform sampler2D texLos; uniform vec2 res; uniform float losOn, losMin, selfLit;\n"
"void main(){ vec4 a=texture2D(texture0,fragTexCoord); if(a.a<0.02) discard; vec2 uv=gl_FragCoord.xy/res;\n"
" vec3 L=texture2D(texLight,uv).rgb*2.0+selfLit; vec3 col=a.rgb*L;\n"
" float seen=max(mix(1.0,smoothstep(0.2,0.7,texture2D(texLos,uv).r),losOn),losMin);\n"
" float lum=dot(a.rgb,vec3(0.3,0.59,0.11)); vec3 mem=vec3(dot(col,vec3(0.3,0.59,0.11)))*vec3(0.55,0.62,0.85)*0.3+vec3(lum)*vec3(0.08,0.09,0.13);\n"
" gl_FragColor=vec4(mix(mem,col,seen),a.a); }\n";

static const char *FS_SPR =
"#version 100\nprecision mediump float;\n"
"varying vec2 fragTexCoord; varying vec4 fragColor;\n"
"uniform sampler2D texture0; uniform sampler2D texNorm; uniform sampler2D texLight; uniform sampler2D texLos; uniform vec2 res; uniform float losOn, normalOn;\n"
"float lu(vec2 uv){ return dot(texture2D(texLight,uv).rgb,vec3(0.3,0.5,0.2)); }\n"
"void main(){ vec4 a=texture2D(texture0,fragTexCoord); if(a.a<0.5) discard; vec2 uv=gl_FragCoord.xy/res; vec2 o=3.0/res;\n"
" vec3 L=texture2D(texLight,uv).rgb*2.0; vec3 n=texture2D(texNorm,fragTexCoord).rgb*2.0-1.0;\n"
" vec2 g=vec2(lu(uv+vec2(o.x,0.0))-lu(uv-vec2(o.x,0.0)), lu(uv+vec2(0.0,o.y))-lu(uv-vec2(0.0,o.y)));\n"
" vec2 cs=fragColor.rg*2.0-1.0; vec2 nw=vec2(n.x*cs.x-n.y*cs.y, n.x*cs.y+n.y*cs.x); nw.y=-nw.y;\n"
" float side=max(dot(nw,g/(length(g)+0.0001)),0.0)*clamp(length(g)*14.0,0.0,1.0);\n"
" vec3 col=mix(a.rgb*L, a.rgb*L*(0.45+0.55*n.z) + a.rgb*L*side*1.6, normalOn);\n"
" col=mix(col, vec3(1.0,0.85,0.75)*(0.5+L*0.5), fragColor.b);\n"
" float seen=mix(1.0,smoothstep(0.25,0.6,texture2D(texLos,uv).r),losOn);\n"
" gl_FragColor=vec4(col,seen*fragColor.a); }\n";

static const char *FS_BRIGHT =
"#version 100\nprecision mediump float;\nvarying vec2 fragTexCoord; uniform sampler2D texture0; uniform vec2 texel;\n"
"void main(){ vec3 c=texture2D(texture0,fragTexCoord+texel*vec2(-1.0,-1.0)).rgb+texture2D(texture0,fragTexCoord+texel*vec2(1.0,-1.0)).rgb\n"
" +texture2D(texture0,fragTexCoord+texel*vec2(-1.0,1.0)).rgb+texture2D(texture0,fragTexCoord+texel*vec2(1.0,1.0)).rgb; c*=0.25;\n"
" float m=max(c.r,max(c.g,c.b)); gl_FragColor=vec4(c*smoothstep(0.55,1.0,m)*1.4,1.0); }\n";

static const char *FS_BLUR =
"#version 100\nprecision mediump float;\nvarying vec2 fragTexCoord; uniform sampler2D texture0; uniform vec2 dir;\n"
"void main(){ vec3 c=texture2D(texture0,fragTexCoord).rgb*0.227;\n"
" c+=(texture2D(texture0,fragTexCoord+dir*1.385).rgb+texture2D(texture0,fragTexCoord-dir*1.385).rgb)*0.316;\n"
" c+=(texture2D(texture0,fragTexCoord+dir*3.231).rgb+texture2D(texture0,fragTexCoord-dir*3.231).rgb)*0.070;\n"
" gl_FragColor=vec4(c,1.0); }\n";

static const char *FS_FINAL =
"#version 100\nprecision mediump float;\nvarying vec2 fragTexCoord; uniform sampler2D texture0; uniform sampler2D texBloom; uniform float bloomOn, grainOn, t;\n"
"float h(vec2 p){ return fract(sin(dot(p,vec2(12.9898,78.233)))*43758.5453); }\n"
"void main(){ vec3 c=texture2D(texture0,fragTexCoord).rgb + texture2D(texBloom,fragTexCoord).rgb*1.3*bloomOn;\n"
" vec2 d=fragTexCoord-0.5; c*=1.0-dot(d,d)*0.9;\n"
" c+=(h(floor(gl_FragCoord.xy/3.0)+t)-0.5)*0.045*grainOn;\n"
" gl_FragColor=vec4(c,1.0); }\n";

static const char *FS_POST =
"#version 100\nprecision mediump float;\nvarying vec2 fragTexCoord; uniform sampler2D texture0; uniform sampler2D texBloom; uniform sampler2D texNoise; uniform float bloomOn, grainOn; uniform vec2 noiseOfs;\n"
"void main(){ vec3 c=texture2D(texture0,fragTexCoord).rgb + texture2D(texBloom,fragTexCoord).rgb*1.3*bloomOn;\n"
" vec2 d=fragTexCoord-0.5; c*=1.0-dot(d,d)*0.9;\n"
" c+=(texture2D(texNoise,gl_FragCoord.xy*(1.0/192.0)+noiseOfs).r-0.5)*0.045*grainOn;\n"
" gl_FragColor=vec4(c,1.0); }\n";
static Shader shLight, shCone, shLit, shSpr, shBright, shBlur, shFinal, shPost; static Texture2D texNoise; static int uP_bloom,uP_noise,uP_bloomOn,uP_grainOn,uP_ofs;
static int uC_dir,uC_cosO,uC_cosI;
static int uT_light,uT_los,uT_res,uT_losOn,uT_losMin,uT_self;
static int uS_norm,uS_light,uS_los,uS_res,uS_losOn,uS_normOn;
static int uB_texel,uBl_dir,uF_bloom,uF_bloomOn,uF_grainOn,uF_t;

static RenderTexture2D rtLight, rtLos, rtScene, rtBloomA, rtBloomB, rtPost;
// The decal layer (blood, bodies, scorch marks) is split into 512x512 chunks. The Pi's GPU works in tiles and has to
// load and store a whole render target every time we draw into it, so stamping into one 3072x1792 texture cost
// ~40 MB of memory traffic per frame. Now only the chunks that actually get a stamp are touched.
#define DCH 256
#define DCX ((WORLD_W+DCH-1)/DCH)
#define DCY ((WORLD_H+DCH-1)/DCH)
static RenderTexture2D rtDec[DCY][DCX]; static bool decUsed[DCY][DCX];   // chunks never stamped are skipped when drawing
static void makeTargets(void){
    if(rtScene.id){ UnloadRenderTexture(rtLight); UnloadRenderTexture(rtLos); UnloadRenderTexture(rtScene); UnloadRenderTexture(rtBloomA); UnloadRenderTexture(rtBloomB); UnloadRenderTexture(rtPost); }
    IW=RESW[S.resIdx]; IH=RESH[S.resIdx];
    int lw=S.halfLight?VW/2:VW, lh=S.halfLight?VH/2:VH;
    rtLight=LoadRenderTexture(lw,lh); rtLos=LoadRenderTexture(lw,lh); rtScene=LoadRenderTexture(IW,IH);
    rtBloomA=LoadRenderTexture(IW/4,IH/4); rtBloomB=LoadRenderTexture(IW/4,IH/4);
    SetTextureFilter(rtLight.texture,TEXTURE_FILTER_BILINEAR); SetTextureFilter(rtLos.texture,TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(rtScene.texture,TEXTURE_FILTER_POINT); rtPost=LoadRenderTexture(IW,IH); SetTextureFilter(rtPost.texture,TEXTURE_FILTER_POINT);
    SetTextureFilter(rtBloomA.texture,TEXTURE_FILTER_BILINEAR); SetTextureFilter(rtBloomB.texture,TEXTURE_FILTER_BILINEAR);
}

// ------------------------------------------------------------------ input
typedef struct { SDL_GameController *gc; SDL_Joystick *js; SDL_JoystickID id; } Pad;
static Pad pads[4]; static int npads;
typedef struct { float lx,ly,rx,ry,rt; bool a,b,y,start,back,up,down,left,right,rb; } PadState;
static PadState padNow[4], padPrev[4];
static void scanPads(void){
    for(int i=0;i<npads;i++){ bool att = pads[i].gc? SDL_GameControllerGetAttached(pads[i].gc) : SDL_JoystickGetAttached(pads[i].js);
        if(!att){ if(pads[i].gc) SDL_GameControllerClose(pads[i].gc); else SDL_JoystickClose(pads[i].js); pads[i]=pads[--npads]; i--; } }
    for(int j=0;j<SDL_NumJoysticks()&&npads<4;j++){
        SDL_JoystickID id=SDL_JoystickGetDeviceInstanceID(j); bool have=false;
        for(int i=0;i<npads;i++) if(pads[i].id==id) have=true; if(have) continue;
        Pad p={0}; p.id=id;
        if(SDL_IsGameController(j)){ p.gc=SDL_GameControllerOpen(j); if(!p.gc) continue; p.js=SDL_GameControllerGetJoystick(p.gc);
            printf("Pad %d: %s\n",npads,SDL_GameControllerName(p.gc)); }
        else { p.js=SDL_JoystickOpen(j); if(!p.js) continue; printf("Pad %d (raw joystick): %s\n",npads,SDL_JoystickName(p.js)); }
        pads[npads++]=p;
    }
}
static float ax(SDL_GameController *g,SDL_GameControllerAxis a){ return SDL_GameControllerGetAxis(g,a)/32767.0f; }
static void readPads(void){
    for(int i=0;i<4;i++){ padPrev[i]=padNow[i]; memset(&padNow[i],0,sizeof(PadState)); }
    for(int i=0;i<npads;i++){ PadState *s=&padNow[i]; SDL_GameController *g=pads[i].gc;
        if(g){
            s->lx=ax(g,SDL_CONTROLLER_AXIS_LEFTX); s->ly=ax(g,SDL_CONTROLLER_AXIS_LEFTY);
            s->rx=ax(g,SDL_CONTROLLER_AXIS_RIGHTX); s->ry=ax(g,SDL_CONTROLLER_AXIS_RIGHTY); s->rt=ax(g,SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
            s->a=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_A); s->b=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_B);
            s->y=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_Y); s->rb=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
            s->start=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_START); s->back=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_BACK);
            s->up=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_DPAD_UP); s->down=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_DPAD_DOWN);
            s->left=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_DPAD_LEFT); s->right=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
        } else { SDL_Joystick *j=pads[i].js; int na=SDL_JoystickNumAxes(j), nb=SDL_JoystickNumButtons(j);
            if(na>1){ s->lx=SDL_JoystickGetAxis(j,0)/32767.0f; s->ly=SDL_JoystickGetAxis(j,1)/32767.0f; }
            if(na>4){ s->rx=SDL_JoystickGetAxis(j,3)/32767.0f; s->ry=SDL_JoystickGetAxis(j,4)/32767.0f; } else if(na>3){ s->rx=SDL_JoystickGetAxis(j,2)/32767.0f; s->ry=SDL_JoystickGetAxis(j,3)/32767.0f; }
            if(nb>0) s->a=SDL_JoystickGetButton(j,0); if(nb>1) s->b=SDL_JoystickGetButton(j,1); if(nb>3) s->y=SDL_JoystickGetButton(j,3);
            for(int b=4;b<8&&b<nb;b++) if(SDL_JoystickGetButton(j,b)) s->rb=true;
            if(nb>7) s->start=SDL_JoystickGetButton(j,7)||(nb>9&&SDL_JoystickGetButton(j,9)); if(nb>6) s->back=SDL_JoystickGetButton(j,6)||(nb>8&&SDL_JoystickGetButton(j,8));
            if(SDL_JoystickNumHats(j)>0){ Uint8 h=SDL_JoystickGetHat(j,0); s->up=h&SDL_HAT_UP; s->down=h&SDL_HAT_DOWN; s->left=h&SDL_HAT_LEFT; s->right=h&SDL_HAT_RIGHT; }
        }
    }
}
#define PRESSED(i,f) (padNow[i].f && !padPrev[i].f)

// ------------------------------------------------------------------ game state
static Vector2 cam; static float simT; static int frameNo;
static bool forceAI=false, menuOpen=false; static int menuSel=0;
static bool kbHuman=false;
static Vector2 aiTargets[2];

static void initWorld(void){
    ms=1234567u;
    for(int y=0;y<MH;y++) for(int x=0;x<MW;x++){ tmap[y][x]=T_WALL; ftype[y][x]=F_CONCRETE; fvar[y][x]=0; }
    nrooms=0; nStatic=0; bsp(1,1,MW-2,MH-2,0);
    for(int i=0;i<nrooms;i++) furnish(&rooms[i]);
    buildSegments();
    int total=0;
    static Vector2 tmp[6000];
    for(int i=0;i<nStatic;i++){ Light *L=&lights[i];
        int n=visPoly(L->p,L->r,4,tmp,6000); L->poly=(Vector2*)malloc(sizeof(Vector2)*n); memcpy(L->poly,tmp,sizeof(Vector2)*n); L->npoly=n; total+=n; }
    printf("Map: %d rooms, %d wall segments, %d static lights (%d shadow verts)\n",nrooms,nsegs,nStatic,total);
}


#define DS 2.0f   /* decal layer pixels per world unit */

// ------------------------------------------------------------------ art (loaded from assets/)
typedef struct { char name[40]; int frames, cols, cw, ch; float px, py; int ox, oy; } Anim;
static Anim anims[64]; static int nanims; static Texture2D texFx;
#define SPR 1.0f
static Anim *anim(const char *n){ for(int i=0;i<nanims;i++) if(!strcmp(anims[i].name,n)) return &anims[i]; return &anims[0]; }
static Anim *A_body[2][2][4], *A_feetWalk, *A_feetIdle, *A_zom[4], *A_corpse;
static bool loadArt(void){
    char dir[1024], path[1200]; snprintf(dir,sizeof dir,"%sassets/",GetApplicationDirectory());
    snprintf(path,sizeof path,"%ssprites.txt",dir); char *txt=LoadFileText(path); if(!txt){ printf("Missing %s\n",path); return false; }
    char *line=strtok(txt,"\n"); nanims=0;
    while(line&&nanims<64){ Anim *A=&anims[nanims]; if(sscanf(line,"%39s %d %d %d %d %f %f %d %d",A->name,&A->frames,&A->cols,&A->cw,&A->ch,&A->px,&A->py,&A->ox,&A->oy)==9) nanims++; line=strtok(NULL,"\n"); }
    UnloadFileText(txt);
    snprintf(path,sizeof path,"%stiles.png",dir); texTiles=LoadTexture(path); SetTextureFilter(texTiles,TEXTURE_FILTER_POINT);
    snprintf(path,sizeof path,"%ssprites.png",dir); texSpr=LoadTexture(path); SetTextureFilter(texSpr,TEXTURE_FILTER_BILINEAR);
    snprintf(path,sizeof path,"%ssprites_n.png",dir); texNrm=LoadTexture(path); SetTextureFilter(texNrm,TEXTURE_FILTER_BILINEAR);
    snprintf(path,sizeof path,"%sfx.png",dir); texFx=LoadTexture(path); SetTextureFilter(texFx,TEXTURE_FILTER_BILINEAR);
    const char *W[2]={"rifle","handgun"}, *AN[4]={"idle","move","shoot","reload"};
    for(int p=0;p<2;p++) for(int w=0;w<2;w++) for(int a=0;a<4;a++){ char n[64]; snprintf(n,sizeof n,"p%d_%s_%s",p+1,W[w],AN[a]); A_body[p][w][a]=anim(n); }
    A_feetWalk=anim("feet_walk"); A_feetIdle=anim("feet_idle"); A_corpse=anim("corpse");
    for(int v=0;v<4;v++){ char n[32]; snprintf(n,sizeof n,"zombie%d",v); A_zom[v]=anim(n); }
    printf("Art: %d animations, sprite atlas %dx%d\n",nanims,texSpr.width,texSpr.height);
    return texTiles.id&&texSpr.id&&texNrm.id&&texFx.id;
}
static void drawAnim(Anim *A,int f,Vector2 p,float ang,float scale,Color tint){
    f%=A->frames; if(f<0) f+=A->frames;
    Rectangle src={(float)(A->ox+(f%A->cols)*A->cw),(float)(A->oy+(f/A->cols)*A->ch),(float)A->cw,(float)A->ch};
    float k=0.5f*SPR*scale; Rectangle dst={p.x,p.y,A->cw*k,A->ch*k};
    DrawTexturePro(texSpr,src,dst,v2(A->px*k,A->py*k),ang*RAD2DEG,tint);
}
static Color rotTint(float a,float flash){ Color c={(unsigned char)(cosf(a)*127.5f+127.5f),(unsigned char)(sinf(a)*127.5f+127.5f),(unsigned char)(clampf(flash,0,1)*255),255}; return c; }
static void drawFx(int sx,int sy,int sw,int sh,Vector2 p,float size,float rotDeg,Color c){
    float k=size/(float)(sw>sh?sw:sh); DrawTexturePro(texFx,(Rectangle){(float)sx,(float)sy,(float)sw,(float)sh},(Rectangle){p.x,p.y,sw*k,sh*k},v2(sw*k*0.5f,sh*k*0.5f),rotDeg,c);
}

// ------------------------------------------------------------------ decals
enum { ST_DROP, ST_CORPSE, ST_HOLE, ST_SCORCH, ST_BURNTCORPSE, ST_SPLAT };
static float stampExtent(Stamp *s){ switch(s->kind){ case ST_CORPSE: case ST_BURNTCORPSE: return 34; case ST_SCORCH: case ST_SPLAT: return s->size*0.75f+1; default: return s->size+2; } }
static void drawStamp(Stamp *s){
    switch(s->kind){
    case ST_DROP: DrawCircleV(s->p,s->size,s->c); break;
    case ST_CORPSE: drawAnim(A_corpse,s->var,s->p,s->rot*DEG2RAD,1,(Color){205,200,200,255}); break;
    case ST_BURNTCORPSE: drawAnim(A_corpse,s->var,s->p,s->rot*DEG2RAD,1,(Color){60,52,48,255}); break;
    case ST_HOLE: DrawCircleV(s->p,0.7f,s->c); break;
    case ST_SCORCH: drawFx(128,0,64,64,s->p,s->size,s->rot,WHITE); break;
    case ST_SPLAT: drawFx((s->var&3)*32,64,32,32,s->p,s->size,s->rot,WHITE); break; }
}
static int stampWait;
static void stampAll(void){
    if(!nstamps) return;
    bool urgent=false; for(int i=0;i<nstamps;i++) if(stamps[i].kind==ST_CORPSE||stamps[i].kind==ST_BURNTCORPSE||stamps[i].kind==ST_SCORCH) urgent=true;
    if(!urgent && ++stampWait<3 && nstamps<200) return;   // batch a few frames of blood drops and bullet holes together
    stampWait=0;
    for(int cy=0;cy<DCY;cy++) for(int cx=0;cx<DCX;cx++){
        float x0=cx*DCH, y0=cy*DCH; bool any=false;
        for(int i=0;i<nstamps&&!any;i++){ float e=stampExtent(&stamps[i]); if(stamps[i].p.x+e>x0&&stamps[i].p.x-e<x0+DCH&&stamps[i].p.y+e>y0&&stamps[i].p.y-e<y0+DCH) any=true; }
        if(!any) continue;
        Camera2D dc={0}; dc.zoom=DS; dc.target=v2(x0,y0);
        BeginTextureMode(rtDec[cy][cx]); BeginMode2D(dc); decUsed[cy][cx]=true;
        for(int i=0;i<nstamps;i++){ float e=stampExtent(&stamps[i]); if(stamps[i].p.x+e>x0&&stamps[i].p.x-e<x0+DCH&&stamps[i].p.y+e>y0&&stamps[i].p.y-e<y0+DCH) drawStamp(&stamps[i]); }
        EndMode2D(); EndTextureMode();
    }
    nstamps=0;
}
static void splat(Vector2 p,float sz){ addStamp(ST_SPLAT,p,frange(0,360),sz*2.2f,rnd()&3,WHITE); }

static bool lightVisible(Light *L);
static bool benchOn=false, benchFire=false; static bool replayMode=false;   /* bench or stress: fixed route, one step per frame */
// Visual-only randomness (camera shake) has its own generator, so drawing more or fewer frames can never change the game.
static unsigned int vrs=0x1234567u;
static float vfr(float a,float b){ vrs^=vrs<<13; vrs^=vrs>>17; vrs^=vrs<<5; return a+(b-a)*((vrs&0xFFFFFF)/16777216.0f); }
// The game uses an unsnapped camera; the renderer snaps it to whole pixels. Otherwise the scene resolution would change the game.
static Vector2 simCam;
static bool simSees(Vector2 p,float r){ return p.x+r>simCam.x && p.x-r<simCam.x+640 && p.y+r>simCam.y && p.y-r<simCam.y+360; }
// Fixed benchmark route: a tour through different kinds of room.
static Vector2 route[8]; static int routeN, routeIdx;
// Per-pass GPU timing on sampled frames (glFinish between passes).
static bool probe; static double prT0, prLight, prScene, prBloom;
typedef void (*GLFinishFn)(void); static GLFinishFn glFinishPtr;
static void gpuSync(void){ if(glFinishPtr){ rlDrawRenderBatchActive(); glFinishPtr(); } }
// ------------------------------------------------------------------ particles (flames, smoke, embers)
#define MAXFX 4000
typedef struct { Vector2 p,v; float life,max,size,rot,spin; unsigned char kind; } Fx;
enum { FX_FLAME, FX_SMOKE, FX_EMBER };
static Fx fx[MAXFX]; static int fxHead, fxLive;
static void addFx(int kind,Vector2 p,Vector2 v,float life,float size){
    Fx *f=&fx[fxHead]; fxHead=(fxHead+1)%MAXFX; f->kind=(unsigned char)kind; f->p=p; f->v=v; f->life=f->max=life; f->size=size; f->rot=frange(0,360); f->spin=frange(-3,3);
}
static void updateFx(void){
    fxLive=0;
    for(int i=0;i<MAXFX;i++){ Fx *f=&fx[i]; if(f->life<=0) continue; f->life-=STEP; fxLive++;
        f->p.x+=f->v.x; f->p.y+=f->v.y; f->rot+=f->spin;
        if(f->kind==FX_FLAME){ f->v.x*=0.93f; f->v.y*=0.93f; f->v.x+=frange(-0.05f,0.05f); f->v.y+=frange(-0.05f,0.05f)-0.01f; }
        else if(f->kind==FX_SMOKE){ f->v.x*=0.985f; f->v.y*=0.985f; f->v.x+=0.004f; f->size+=0.12f; }
        else { f->v.x*=0.97f; f->v.y*=0.97f; f->v.x+=frange(-0.08f,0.08f); f->v.y+=frange(-0.08f,0.08f); } }
}
static void flameBurst(Vector2 p,float rad,int n,float sz){
    for(int i=0;i<n;i++){ float a=frange(-PI,PI), r=frange(0,rad); addFx(FX_FLAME,v2(p.x+cosf(a)*r,p.y+sinf(a)*r),v2(cosf(a)*frange(0,0.4f),sinf(a)*frange(0,0.4f)),frange(0.25f,0.6f),frange(sz*0.6f,sz*1.3f)); }
}
static void drawFlames(void){
    BeginBlendMode(BLEND_ADDITIVE);
    for(int i=0;i<MAXFX;i++){ Fx *f=&fx[i]; if(f->life<=0) continue;
        if(f->p.x<cam.x-40||f->p.y<cam.y-40||f->p.x>cam.x+VW+40||f->p.y>cam.y+VH+40) continue;
        float t=1-f->life/f->max; Color c;
        if(f->kind==FX_FLAME){
            if(t<0.25f){ float k=t/0.25f; c=(Color){255,(unsigned char)(235-60*k),(unsigned char)(170-120*k),255}; }
            else { float k=(t-0.25f)/0.75f; c=(Color){(unsigned char)(255-120*k),(unsigned char)(175-145*k),(unsigned char)(50-40*k),(unsigned char)(255*(1-k))}; }
            float sz=f->size*(t<0.2f?0.6f+2*t:1.0f-(t-0.2f)*0.5f);
            drawFx(0,0,32,32,f->p,sz,0,c);
            if((i%3)==0) drawFx(32,0,32,48,f->p,sz*0.9f,f->rot*0.15f+180,(Color){255,(unsigned char)(c.g*0.9f),(unsigned char)(c.b*0.5f),(unsigned char)(c.a*0.6f)});
        } else if(f->kind==FX_EMBER){ c=(Color){255,(unsigned char)(200-120*t),60,(unsigned char)(255*(1-t))}; drawFx(0,0,32,32,f->p,f->size,0,c); }
    }
    EndBlendMode();
    for(int i=0;i<MAXFX;i++){ Fx *f=&fx[i]; if(f->life<=0||f->kind!=FX_SMOKE) continue;
        if(f->p.x<cam.x-60||f->p.y<cam.y-60||f->p.x>cam.x+VW+60||f->p.y>cam.y+VH+60) continue;
        float t=1-f->life/f->max; drawFx(64,0,64,64,f->p,f->size,f->rot,(Color){26,24,24,(unsigned char)(110*(1-t)*fminf(1,t*6))}); }
}

// ------------------------------------------------------------------ fire
#define MAXFIRE 48
typedef struct { Vector2 p; float life, maxLife, size; int kind, tx, ty, n; bool on; Vector2 poly[600]; } Fire;
enum { FK_CRATE, FK_FUEL };
static Fire fires[MAXFIRE]; static int nFiresActive;
typedef struct { int tx,ty; float t; bool on; } Fuse; static Fuse fuses[32];
static void rebuildAround(int tx,int ty){
    buildSegments(); static Vector2 tmp[6000]; Vector2 c=tc(tx,ty);
    for(int i=0;i<nStatic;i++){ Light *L=&lights[i]; if(fabsf(L->p.x-c.x)>L->r+24||fabsf(L->p.y-c.y)>L->r+24) continue;
        int n=visPoly(L->p,L->r,4,tmp,6000); free(L->poly); L->poly=(Vector2*)malloc(sizeof(Vector2)*n); memcpy(L->poly,tmp,sizeof(Vector2)*n); L->npoly=n; }
    for(int i=0;i<MAXFIRE;i++) if(fires[i].on) fires[i].n=visPoly(fires[i].p,170,3,fires[i].poly,600);
    mapDirty=true;
}
static Fire *addFire(Vector2 p,int kind,float life,float size,int tx,int ty){
    for(int i=0;i<MAXFIRE;i++) if(!fires[i].on){ Fire *F=&fires[i]; F->on=true; F->p=p; F->kind=kind; F->life=F->maxLife=life; F->size=size; F->tx=tx; F->ty=ty;
        F->n=visPoly(p,170,3,F->poly,600); return F; }
    return NULL;
}
static bool crateBurning(int tx,int ty){ for(int i=0;i<MAXFIRE;i++) if(fires[i].on&&fires[i].kind==FK_CRATE&&fires[i].tx==tx&&fires[i].ty==ty) return true; return false; }
static void igniteCrate(int tx,int ty){ if(tileAt(tx,ty)!=T_CRATE||crateBurning(tx,ty)) return; addFire(tc(tx,ty),FK_CRATE,frange(12,17),9,tx,ty); }
static void igniteZombie(Zombie *z){ if(z->dead||z->burn>0) return; z->burn=frange(3.5f,5.0f); z->aware=1; }
static void startFuse(int tx,int ty,float t){ for(int i=0;i<32;i++) if(fuses[i].on&&fuses[i].tx==tx&&fuses[i].ty==ty){ if(fuses[i].t>t) fuses[i].t=t; return; }
    for(int i=0;i<32;i++) if(!fuses[i].on){ fuses[i]=(Fuse){tx,ty,t,true}; return; } }
static float shake;
static void addFlash(Vector2 p,float r,Vector3 col,float inten,int life){
    for(int i=0;i<MAXFL;i++) if(flashes[i].life<=0){ Flash *f=&flashes[i]; f->p=p; f->r=r; f->col=col; f->inten=inten; f->life=f->maxLife=life; f->n=S.shadows?visPoly(p,r,3,f->poly,FLPOLY):0; return; }
}
static void explode(int tx,int ty){
    Vector2 p=tc(tx,ty); tmap[ty][tx]=T_FLOOR; mapDirty=true;
    addStamp(ST_SCORCH,p,frange(0,360),60,0,WHITE);
    addFlash(p,280,(Vector3){1.0f,0.7f,0.35f},2.6f,26); shake=fmaxf(shake,7);
    flameBurst(p,22,50,16);
    for(int i=0;i<26;i++){ float a=frange(-PI,PI); addFx(FX_SMOKE,v2(p.x+cosf(a)*frange(0,18),p.y+sinf(a)*frange(0,18)),v2(cosf(a)*frange(0.2f,0.9f),sinf(a)*frange(0.2f,0.9f)),frange(2.5f,4.5f),frange(18,30)); }
    for(int i=0;i<40;i++){ float a=frange(-PI,PI), s=frange(1,4); addFx(FX_EMBER,p,v2(cosf(a)*s,sinf(a)*s),frange(0.6f,1.6f),frange(1.5f,3)); }
    for(int k=0;k<4;k++) for(int t=0;t<8;t++){ float a=frange(-PI,PI), r=frange(8,36); Vector2 q={p.x+cosf(a)*r,p.y+sinf(a)*r};
        if(!solidPx(q.x,q.y)&&clearLine(p,q)){ addFire(q,FK_FUEL,frange(7,12),frange(4,6),-1,-1); break; } }
    for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead) continue; float dx=z->p.x-p.x, dy=z->p.y-p.y, d=sqrtf(dx*dx+dy*dy);
        if(d<50&&clearLine(p,z->p)){ splat(z->p,8); addStamp(ST_BURNTCORPSE,z->p,frange(0,360),1,z->var,WHITE); z->dead=90; }
        else if(d<95&&clearLine(p,z->p)){ igniteZombie(z); if(d>0.1f){ z->p.x+=dx/d*6; z->p.y+=dy/d*6; } z->aware=1; } }
    for(int j=-5;j<=5;j++) for(int i=-5;i<=5;i++){ int x=tx+i, y=ty+j; float d=sqrtf((float)(i*i+j*j))*TS;
        if(tileAt(x,y)==T_XBARREL && d<80) startFuse(x,y,frange(0.15f,0.4f));
        if(tileAt(x,y)==T_CRATE && d<60) igniteCrate(x,y); }
    for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead||z->aware) continue; float dx=z->p.x-p.x, dy=z->p.y-p.y; if(dx*dx+dy*dy<400*400) z->aware=1; }
}
static void hitBarrel(int tx,int ty){ if(++xhits[ty][tx]>=2) startFuse(tx,ty,frange(1.0f,1.6f)); else flameBurst(tc(tx,ty),3,4,6); }

static void updateFire(void){
    nFiresActive=0;
    for(int i=0;i<32;i++) if(fuses[i].on){ Fuse *u=&fuses[i]; u->t-=STEP; Vector2 p=tc(u->tx,u->ty);
        if(frameNo%2==0) addFx(FX_FLAME,v2(p.x+frange(-3,3),p.y+frange(-3,3)),v2(frange(-0.6f,0.6f),frange(-0.6f,0.6f)),frange(0.2f,0.45f),frange(5,9));
        if(u->t<=0){ u->on=false; if(tileAt(u->tx,u->ty)==T_XBARREL) explode(u->tx,u->ty); } }
    for(int i=0;i<MAXFIRE;i++){ Fire *F=&fires[i]; if(!F->on) continue; nFiresActive++;
        F->life-=STEP; float k=clampf(F->life/F->maxLife*3,0,1), sz=F->size*(F->kind==FK_CRATE?1.0f:k);
        int rate = F->kind==FK_CRATE?2:1;
        for(int r=0;r<rate;r++) addFx(FX_FLAME,v2(F->p.x+frange(-sz*0.7f,sz*0.7f),F->p.y+frange(-sz*0.7f,sz*0.7f)),v2(frange(-0.15f,0.15f),frange(-0.15f,0.15f)),frange(0.35f,0.7f),frange(sz*0.8f,sz*1.4f));
        if(frameNo%7==i%7) addFx(FX_SMOKE,v2(F->p.x+frange(-4,4),F->p.y+frange(-4,4)),v2(frange(-0.2f,0.3f),frange(-0.3f,0.2f)),frange(2,3.5f),frange(10,16));
        if(frameNo%11==i%11) addFx(FX_EMBER,F->p,v2(frange(-1,1),frange(-1,1)),frange(0.8f,1.6f),frange(1,2));
        if(frameNo%15==i%15){
            for(int z=0;z<nz;z++){ Zombie *q=&zs[z]; if(q->dead) continue; float dx=q->p.x-F->p.x, dy=q->p.y-F->p.y; if(dx*dx+dy*dy<(sz+8)*(sz+8)) igniteZombie(q); }
            if(F->kind==FK_CRATE) for(int j=-1;j<=1;j++) for(int x=-1;x<=1;x++) if(rnd()%6==0) igniteCrate(F->tx+x,F->ty+j);
            int fx2=(int)(F->p.x/TS), fy=(int)(F->p.y/TS); for(int j=-1;j<=1;j++) for(int x=-1;x<=1;x++){ if(tileAt(fx2+x,fy+j)==T_XBARREL && rnd()%5==0) startFuse(fx2+x,fy+j,frange(0.6f,1.2f)); if(F->kind==FK_FUEL&&rnd()%8==0) igniteCrate(fx2+x,fy+j); }
        }
        if(F->life<=0){ F->on=false;
            if(F->kind==FK_CRATE&&tileAt(F->tx,F->ty)==T_CRATE){ tmap[F->ty][F->tx]=T_FLOOR; deco[F->ty][F->tx]=1; addStamp(ST_SCORCH,F->p,frange(0,360),34,0,WHITE); rebuildAround(F->tx,F->ty);
                for(int s=0;s<10;s++) addFx(FX_SMOKE,F->p,v2(frange(-0.4f,0.4f),frange(-0.4f,0.4f)),frange(2,4),frange(12,20)); }
            else addStamp(ST_SCORCH,F->p,frange(0,360),F->size*3.2f,0,WHITE); }
    }
}

#define GUNS 2
static const int MAG[GUNS]={30,12}, ROF[GUNS]={7,13}, RELOAD[GUNS]={96,84};
static const float TIPX[GUNS]={20.5f,15.0f}, TIPY[GUNS]={3.0f,3.5f};
static void fire(Player *P){
    if(P->reload>0) return;
    if(P->ammo<=0){ P->reload=RELOAD[P->weapon]; return; }
    P->ammo--; P->shootT=6; if(P->ammo<=0) P->reload=RELOAD[P->weapon];
    Vector2 d={cosf(P->aim),sinf(P->aim)};
    Vector2 tip={P->p.x+d.x*TIPX[P->weapon]-d.y*TIPY[P->weapon],P->p.y+d.y*TIPX[P->weapon]+d.x*TIPY[P->weapon]};
    float a=P->aim+frange(-0.035f,0.035f); d=v2(cosf(a),sinf(a));
    Vector2 hitp=tip; Zombie *hz=NULL; int bx=-1,by=-1;
    for(float t=0;t<360;t+=3){ Vector2 q={tip.x+d.x*t,tip.y+d.y*t}; hitp=q;
        int qx=(int)floorf(q.x/TS), qy=(int)floorf(q.y/TS);
        if(tileAt(qx,qy)==T_XBARREL){ bx=qx; by=qy; break; }
        if(occlPx(q.x,q.y)) break;
        int cx=(int)(q.x/TS), cy=(int)(q.y/TS); bool got=false;
        for(int j=-1;j<=1&&!got;j++) for(int i=-1;i<=1&&!got;i++){ int x=cx+i,y=cy+j; if(x<0||y<0||x>=MW||y>=MH) continue;
            for(int k=zhead[y*MW+x];k>=0;k=znext[k]){ Zombie *z=&zs[k]; Vector2 dd={z->p.x-q.x,z->p.y-q.y}; if(dd.x*dd.x+dd.y*dd.y<64){ hz=z; got=true; break; } } }
        if(got) break; }
    for(int i=0;i<MAXTR;i++) if(tracers[i].life<=0){ tracers[i].a=tip; tracers[i].b=hitp; tracers[i].life=3; break; }
    addFlash(tip,140,(Vector3){1.0f,0.8f,0.45f},1.2f,3);
    if(bx>=0) hitBarrel(bx,by);
    else if(hz){
        hz->hp--; hz->hit=4; hz->p.x+=d.x*2; hz->p.y+=d.y*2;
        for(int k=0,c=0;k<MAXP&&c<6;k++) if(parts[k].life<=0){ parts[k].p=hitp; float s=frange(0.5f,2.2f), aa=a+frange(-0.6f,0.6f); parts[k].v=v2(cosf(aa)*s,sinf(aa)*s); parts[k].life=(int)frange(6,16); c++; }
        if(hz->hp<=0){ splat(hz->p,9); addStamp(ST_CORPSE,hz->p,hz->ang*RAD2DEG,1,hz->var,WHITE); hz->dead=90; }
    } else addStamp(ST_HOLE,hitp,0,1,0,(Color){30,30,30,255});
    for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead||z->aware) continue; float dx=z->p.x-P->p.x, dy=z->p.y-P->p.y; if(dx*dx+dy*dy<260*260) z->aware=1; }
    P->cd=ROF[P->weapon];
}

static void resetActors(void){
    rs=0x9E3779B9u; simT=0; frameNo=0;
    memset(fires,0,sizeof fires); memset(fuses,0,sizeof fuses); memset(fx,0,sizeof fx); memset(xhits,0,sizeof xhits); memset(deco,0,sizeof deco); shake=0;
    if(mapDirty){ memcpy(tmap,tmap0,sizeof tmap); buildSegments(); static Vector2 tmp[6000];
        for(int i=0;i<nStatic;i++){ Light *L=&lights[i]; int n=visPoly(L->p,L->r,4,tmp,6000); free(L->poly); L->poly=(Vector2*)malloc(sizeof(Vector2)*n); memcpy(L->poly,tmp,sizeof(Vector2)*n); L->npoly=n; }
        mapDirty=false; }
    memset(parts,0,sizeof parts); memset(tracers,0,sizeof tracers); for(int i=0;i<MAXFL;i++) flashes[i].life=0; nstamps=0;
    for(int i=0;i<nStatic;i++){ lights[i].timer=0; lights[i].on=true; }
    for(int cy=0;cy<DCY;cy++) for(int cx=0;cx<DCX;cx++) if(rtDec[cy][cx].id&&decUsed[cy][cx]){ BeginTextureMode(rtDec[cy][cx]); ClearBackground(BLANK); EndTextureMode(); decUsed[cy][cx]=false; }
    stampWait=0;
    int best=0; for(int i=1;i<nrooms;i++) if(rooms[i].w*rooms[i].h>rooms[best].w*rooms[best].h) best=i;
    Room *R=&rooms[best];
    for(int i=0;i<2;i++){ memset(&pl[i],0,sizeof(Player)); int bx=R->x+R->w/2+i*2-1, by=R->y+R->h/2; bool found=false;
        for(int rr=0;rr<12&&!found;rr++) for(int j=-rr;j<=rr&&!found;j++) for(int k=-rr;k<=rr&&!found;k++) if(tileAt(bx+k,by+j)==T_FLOOR && !(i==1&&bx+k==(int)(pl[0].p.x/TS)&&by+j==(int)(pl[0].p.y/TS))){ pl[i].p=tc(bx+k,by+j); found=true; }
        if(!found) pl[i].p=randomFloorFar(0);
        pl[i].torch=true; pl[i].pad=-1; pl[i].ai=true; pl[i].aimT=0; pl[i].target=-1; }
    for(int i=0;i<2;i++){ pl[i].weapon=i; pl[i].ammo=MAG[i]; pl[i].hp=pl[i].maxHp=100; }
    pl[0].col=(Color){224,180,35,255}; pl[1].col=(Color){47,163,160,255};
    for(int i=0;i<MAXZ;i++) spawnZombie(&zs[i]);

    Vector2 s2[2]={pl[0].p,pl[1].p}; bfs(distP,s2,2);
    for(int i=0;i<MW*MH;i++) zhead[i]=-1;   // the zombie grid is empty until the first sim step
    // Everything the AI reads before its first refresh must be rebuilt here, or the previous stage leaks in.
    { Vector2 a=pl[0].p; bfs(distB,&a,1); bfs(distA,&a,1); }
    { Vector2 mid={(pl[0].p.x+pl[1].p.x)*0.5f,(pl[0].p.y+pl[1].p.y)*0.5f}; simCam.x=clampf(mid.x-VW/2,0,WORLD_W-VW); simCam.y=clampf(mid.y-VH/2,0,WORLD_H-VH); }
}

static Zombie *nearestVisibleZombie(Vector2 p,float range){
    Zombie *best=NULL; float bd=range*range;
    for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead) continue; float dx=z->p.x-p.x, dy=z->p.y-p.y, d2=dx*dx+dy*dy; if(d2<bd && clearLine(p,z->p)){ bd=d2; best=z; } }
    return best;
}

static void movePlayer(Player *P,Vector2 mv,float speed){
    float l=lenv(mv); if(l>1){ mv.x/=l; mv.y/=l; }
    float nx=P->p.x+mv.x*speed, ny=P->p.y+mv.y*speed, r=6;
    if(!solidPx(nx-r,P->p.y-r)&&!solidPx(nx+r,P->p.y-r)&&!solidPx(nx-r,P->p.y+r)&&!solidPx(nx+r,P->p.y+r)) P->p.x=nx;
    if(!solidPx(P->p.x-r,ny-r)&&!solidPx(P->p.x+r,ny-r)&&!solidPx(P->p.x-r,ny+r)&&!solidPx(P->p.x+r,ny+r)) P->p.y=ny;
}

static float angDiff(float a,float b){ float d=fmodf(b-a+3*PI,2*PI)-PI; return d; }

static void updatePlayer(int idx,float scale,Vector2 mouseWorld){
    Player *P=&pl[idx]; if(P->cd>0) P->cd--;
    Vector2 mv={0,0}; bool wantFire=false; float aimTo=P->aim; bool aimSet=false;
    int pi=P->pad;
    if(!P->ai){
        if(pi>=0){ PadState *s=&padNow[pi];
            if(fabsf(s->lx)>0.2f||fabsf(s->ly)>0.2f) mv=v2(s->lx,s->ly);
            if(fabsf(s->rx)>0.25f||fabsf(s->ry)>0.25f){ aimTo=atan2f(s->ry,s->rx); aimSet=true; }   // right stick aims only; the trigger fires
            else if(lenv(mv)>0.2f){ aimTo=atan2f(mv.y,mv.x); aimSet=true; }
            if(s->rt>0.3f||s->rb) wantFire=true;
            if(PRESSED(pi,y)) P->torch=!P->torch;
        } else if(idx==0 && kbHuman){
            if(IsKeyDown(KEY_W)) mv.y-=1; if(IsKeyDown(KEY_S)) mv.y+=1; if(IsKeyDown(KEY_A)) mv.x-=1; if(IsKeyDown(KEY_D)) mv.x+=1;
            aimTo=atan2f(mouseWorld.y-P->p.y,mouseWorld.x-P->p.x); aimSet=true;
            if(IsMouseButtonDown(MOUSE_BUTTON_LEFT)||IsKeyDown(KEY_SPACE)) wantFire=true;
            if(IsKeyPressed(KEY_F)) P->torch=!P->torch;
        }
        if(menuOpen){ mv=v2(0,0); wantFire=false; }
    } else {
        // AI: P1 roams between rooms, P2 follows P1. Both shoot what they can see.
        if(idx==0 || pl[0].ai==false || true){
            if(idx==0){
                if(replayMode && routeN>0){ if(P->target!=routeIdx){ P->target=routeIdx; aiTargets[0]=route[routeIdx]; Vector2 s=aiTargets[0]; bfs(distA,&s,1); } P->retarget=1000; }
                if(P->target<0||P->retarget<=0){ int r=rnd()%nrooms; P->target=r; aiTargets[0]=tc(rooms[r].x+rooms[r].w/2,rooms[r].y+rooms[r].h/2);
                    Vector2 s=aiTargets[0]; bfs(distA,&s,1); P->retarget=60*14; }
                P->retarget--; Vector2 d; Vector2 dv={aiTargets[0].x-P->p.x,aiTargets[0].y-P->p.y};
                int pd=distB[(int)(pl[1].p.y/TS)][(int)(pl[1].p.x/TS)]; bool wait = pl[1].ai && pd!=65535 && pd>7;
                if(lenv(dv)<20){ if(replayMode&&routeN>0) routeIdx=(routeIdx+1)%routeN; else P->retarget=0; } else if(wait){} else if(stepField(distA,P->p,&d)) mv=v2(d.x*0.8f,d.y*0.8f); else P->retarget=0;
            } else {
                if(frameNo%20==0){ Vector2 s=pl[0].p; bfs(distB,&s,1); }
                Vector2 dv={pl[0].p.x-P->p.x,pl[0].p.y-P->p.y}; Vector2 d;
                if(lenv(dv)>34 && stepField(distB,P->p,&d)) mv=v2(d.x*0.85f,d.y*0.85f);
            }
        }
        if(frameNo%6==idx*3){ Zombie *z=nearestVisibleZombie(P->p,210); P->aimT = z? atan2f(z->p.y-P->p.y,z->p.x-P->p.x) : (lenv(mv)>0.1f? atan2f(mv.y,mv.x):P->aim); P->fireHeld = z?1:0;
            // smart AI: shoot an explosive barrel when a crowd is standing next to it
            int px=(int)(P->p.x/TS), py=(int)(P->p.y/TS);
            for(int j=-11;j<=11;j++) for(int i=-11;i<=11;i++){ int x=px+i,y=py+j; if(tileAt(x,y)!=T_XBARREL) continue; Vector2 b=tc(x,y);
                float dd=lenv(v2(b.x-P->p.x,b.y-P->p.y)); if(dd<70||dd>200||!clearLine(P->p,b)) continue; int cnt=0;
                for(int k=0;k<nz;k++){ Zombie *q=&zs[k]; if(q->dead||!q->aware) continue; float dx=q->p.x-b.x, dy=q->p.y-b.y; if(dx*dx+dy*dy<48*48) cnt++; }
                if(cnt>=3){ P->aimT=atan2f(b.y-P->p.y,b.x-P->p.x); P->fireHeld=1; } } }
        aimTo=P->aimT; aimSet=true; if(P->fireHeld>0 && fabsf(angDiff(P->aim,aimTo))<0.12f) wantFire=true;
    }
    if(aimSet){ float d=angDiff(P->aim,aimTo); float mx=P->ai?0.12f:0.6f; P->aim+=clampf(d,-mx,mx); }
    Vector2 before=P->p; movePlayer(P,mv,1.25f*scale);
    Vector2 dv={P->p.x-before.x,P->p.y-before.y}; float sp=lenv(dv); P->moving=sp>0.2f;
    if(P->moving){ float ta=atan2f(dv.y,dv.x); P->moveAng+=clampf(angDiff(P->moveAng,ta),-0.25f,0.25f); P->feetT+=sp*0.09f; } else P->moveAng=P->aim;
    P->animT+=P->moving?0.25f:0.15f; if(P->shootT>0) P->shootT--;
    if(P->reload>0){ if(--P->reload==0) P->ammo=MAG[P->weapon]; }
    else if(wantFire && P->cd<=0) fire(P);
}

static void updateZombies(void){
    for(int i=0;i<MW*MH;i++) zhead[i]=-1;
    for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead) continue; int x=(int)(z->p.x/TS), y=(int)(z->p.y/TS); if(x<0||y<0||x>=MW||y>=MH) continue; znext[i]=zhead[y*MW+x]; zhead[y*MW+x]=i; }
    nzActive=0;
    for(int i=0;i<nz;i++){ Zombie *z=&zs[i];
        if(z->dead){ if(--z->dead==0) spawnZombie(z); continue; }
        nzActive++; if(z->hit>0) z->hit--;
        if(z->burn>0){ z->burn-=STEP; if(frameNo%2==(i&1)) addFx(FX_FLAME,v2(z->p.x+frange(-5,5),z->p.y+frange(-5,5)),v2(frange(-0.3f,0.3f),frange(-0.3f,0.3f)),frange(0.25f,0.5f),frange(5,9));
            if(frameNo%9==i%9) addFx(FX_SMOKE,z->p,v2(frange(-0.2f,0.2f),frange(-0.2f,0.2f)),frange(1.2f,2.2f),frange(6,10));
            if(z->burn<=0){ addStamp(ST_BURNTCORPSE,z->p,z->ang*RAD2DEG,1,z->var,WHITE); addStamp(ST_SCORCH,z->p,frange(0,360),22,0,WHITE); z->dead=90; z->burn=0; continue; } }
        Vector2 dir; Player *np=&pl[0]; Vector2 d0={pl[0].p.x-z->p.x,pl[0].p.y-z->p.y}, d1={pl[1].p.x-z->p.x,pl[1].p.y-z->p.y};
        Vector2 dn=d0; if(lenv(d1)<lenv(d0)){ np=&pl[1]; dn=d1; } float dl=lenv(dn);
        if(!z->aware){ if(dl<110 || (dl<300 && ((i+frameNo)%20==0) && clearLine(z->p,np->p))) z->aware=1; }
        else if(dl>650) z->aware=0;
        if(z->aware && dl<20) z->attackT++; else z->attackT=0;
        if(z->aware && dl<24){ dir=v2(dn.x/dl,dn.y/dl); }
        else if(z->aware && stepField(distP,z->p,&dir)){}
        else { if(rnd()%120==0) z->wander=frange(-PI,PI); dir=v2(cosf(z->wander)*0.35f,sinf(z->wander)*0.35f); }
        float sp=z->speed*(z->hit?0.3f:1.0f)*(z->burn>0?1.6f:1.0f);
        Vector2 v={dir.x*sp,dir.y*sp};
        int cx=(int)(z->p.x/TS), cy=(int)(z->p.y/TS);
        for(int j=-1;j<=1;j++) for(int k=-1;k<=1;k++){ int x=cx+k,y=cy+j; if(x<0||y<0||x>=MW||y>=MH) continue;
            for(int o=zhead[y*MW+x];o>=0;o=znext[o]){ if(o==i) continue; Zombie *w=&zs[o]; float dx=z->p.x-w->p.x, dy=z->p.y-w->p.y, d2=dx*dx+dy*dy;
                if(d2<196&&d2>0.001f){ float d=sqrtf(d2), f=(14.0f-d)*0.13f; v.x+=dx/d*f; v.y+=dy/d*f;
                    if(z->burn>0&&w->burn<=0&&d2<120&&rnd()%180==0) igniteZombie(w); } } }
        if(dl<15&&dl>0.01f){ v.x-=dn.x/dl*(15-dl)*0.3f; v.y-=dn.y/dl*(15-dl)*0.3f; }
        float r=5.5f, nx=z->p.x+v.x, ny=z->p.y+v.y;
        if(!solidPx(nx-r,z->p.y-r)&&!solidPx(nx+r,z->p.y-r)&&!solidPx(nx-r,z->p.y+r)&&!solidPx(nx+r,z->p.y+r)) z->p.x=nx;
        if(!solidPx(z->p.x-r,ny-r)&&!solidPx(z->p.x+r,ny-r)&&!solidPx(z->p.x-r,ny+r)&&!solidPx(z->p.x+r,ny+r)) z->p.y=ny;
        if(lenv(dir)>0.1f){ float ta=atan2f(dir.y,dir.x); z->ang+=clampf(angDiff(z->ang,ta),-0.08f,0.08f); }
        z->anim+=sp*0.22f;
    }
}

static void simStep(Vector2 mouseWorld){
    simT+=STEP; frameNo++;
    if(frameNo%15==0){ Vector2 s[2]={pl[0].p,pl[1].p}; bfs(distP,s,2); }
    for(int i=0;i<2;i++) updatePlayer(i,1.0f,mouseWorld);
    if(getenv("LABDBG")&&frameNo%60==0) printf("f%d P1 %.0f,%.0f  P2 %.0f,%.0f d=%d\n",frameNo,pl[0].p.x,pl[0].p.y,pl[1].p.x,pl[1].p.y,(int)distB[(int)(pl[1].p.y/TS)][(int)(pl[1].p.x/TS)]);
    updateZombies();
    for(int i=0;i<MAXP;i++) if(parts[i].life>0){ parts[i].p.x+=parts[i].v.x; parts[i].p.y+=parts[i].v.y; parts[i].v.x*=0.85f; parts[i].v.y*=0.85f;
        if(--parts[i].life==0 && !solidPx(parts[i].p.x,parts[i].p.y)){ unsigned char r=(unsigned char)frange(60,95); addStamp(ST_DROP,parts[i].p,0,frange(0.5f,1.2f),0,(Color){r,(unsigned char)(r/8),(unsigned char)(r/8),255}); } }
    for(int i=0;i<MAXTR;i++) if(tracers[i].life>0) tracers[i].life--;
    for(int i=0;i<MAXFL;i++) if(flashes[i].life>0) flashes[i].life--;
    if(replayMode && benchFire && (frameNo==180||frameNo==900)){ int n=0; int px=(int)(pl[0].p.x/TS), py=(int)(pl[0].p.y/TS);
        for(int r=1;r<16&&n<3;r++) for(int j=-r;j<=r&&n<3;j++) for(int i=-r;i<=r&&n<3;i++){ if(abs(i)!=r&&abs(j)!=r) continue; if(tileAt(px+i,py+j)==T_XBARREL){ startFuse(px+i,py+j,0.2f+n*0.5f); n++; } }
        int c=0; for(int r=1;r<16&&c<2;r++) for(int j=-r;j<=r&&c<2;j++) for(int i=-r;i<=r&&c<2;i++){ if(abs(i)!=r&&abs(j)!=r) continue; if(tileAt(px+i,py+j)==T_CRATE){ igniteCrate(px+i,py+j); c++; } } }
    updateFire(); updateFx(); shake*=0.88f;
    for(int i=0;i<nStatic;i++) if(lights[i].kind==LK_FIRE && frameNo%2==0 && simSees(lights[i].p,lights[i].r)) addFx(FX_FLAME,v2(lights[i].p.x+frange(-3,3),lights[i].p.y+frange(-3,3)),v2(frange(-0.1f,0.1f),frange(-0.1f,0.1f)),frange(0.3f,0.55f),frange(6,10));
    // static light flicker
    for(int i=0;i<nStatic;i++){ Light *L=&lights[i]; float t=simT+L->phase, f=1;
        switch(L->flick){
        case FL_BULB: L->timer-=STEP; if(L->timer<=0){ L->on=!L->on; L->timer = L->on? frange(0.3f,4.0f) : frange(0.04f,0.25f); } f=L->on?1.0f:0.08f; break;
        case FL_NEON: f=0.88f+0.12f*sinf(t*60); if(fmodf(t,7.3f)<0.12f) f*=0.2f; break;
        case FL_FIRE: f=0.72f+0.14f*sinf(t*9.1f)+0.09f*sinf(t*23.7f+1.3f)+0.06f*sinf(t*41.0f); break;
        case FL_SCREEN: f=0.85f+0.15f*sinf(t*5.0f)*sinf(t*1.7f); break; }
        L->cur=L->inten*f; }
}

// ------------------------------------------------------------------ rendering helpers
static void fan(Vector2 c,Vector2 *p,int n,Color col){
    rlCheckRenderBatchLimit(n*3+3);
    rlSetTexture(rlGetTextureIdDefault()); rlBegin(RL_TRIANGLES); rlColor4ub(col.r,col.g,col.b,col.a);
    for(int i=0;i<n;i++){ Vector2 a=p[i], b=p[(i+1)%n]; rlVertex2f(c.x,c.y); rlVertex2f(a.x,a.y); rlVertex2f(b.x,b.y); }
    rlEnd(); rlSetTexture(0);
}
static void quad(Vector2 c,float r){ Vector2 p[4]={{c.x-r,c.y-r},{c.x+r,c.y-r},{c.x+r,c.y+r},{c.x-r,c.y+r}}; fan(c,p,4,WHITE); }

static int litCount, shadowCount;
// Lights carry their own parameters per vertex (centre in texcoord, radius in z, colour in vertex colour),
// so every omni light goes into one batch. With batching off we flush after each light, like v0.1.
static void emitLight(Light *L,Vector2 *poly,int n){
    Vector2 sq[4]={{L->p.x-L->r,L->p.y-L->r},{L->p.x+L->r,L->p.y-L->r},{L->p.x+L->r,L->p.y+L->r},{L->p.x-L->r,L->p.y+L->r}};
    if(!(S.shadows&&n>0)){ poly=sq; n=4; } else shadowCount++;
    unsigned char cr=(unsigned char)clampf(L->col.x*L->cur*0.5f*255,0,255), cg=(unsigned char)clampf(L->col.y*L->cur*0.5f*255,0,255), cb2=(unsigned char)clampf(L->col.z*L->cur*0.5f*255,0,255);
    rlCheckRenderBatchLimit(n*3+3);
    rlSetTexture(rlGetTextureIdDefault()); rlBegin(RL_TRIANGLES); rlColor4ub(cr,cg,cb2,255);
    for(int i=0;i<n;i++){ Vector2 a=poly[i], b=poly[(i+1)%n];
        rlTexCoord2f(L->p.x,L->p.y); rlVertex3f(L->p.x,L->p.y,L->r);
        rlTexCoord2f(L->p.x,L->p.y); rlVertex3f(a.x,a.y,L->r);
        rlTexCoord2f(L->p.x,L->p.y); rlVertex3f(b.x,b.y,L->r); }
    rlEnd(); rlSetTexture(0); litCount++;
    if(!S.batch) rlDrawRenderBatchActive();
}
static void drawLight(Light *L,Vector2 *poly,int n){ if(L->cur<0.01f) return; emitLight(L,poly,n); }
static void drawCone(Light *L,Vector2 *poly,int n){
    if(L->cur<0.01f) return;
    float dir[2]={L->dir.x,L->dir.y};
    SetShaderValue(shCone,uC_dir,dir,SHADER_UNIFORM_VEC2); SetShaderValue(shCone,uC_cosO,&L->cosO,SHADER_UNIFORM_FLOAT); SetShaderValue(shCone,uC_cosI,&L->cosI,SHADER_UNIFORM_FLOAT);
    emitLight(L,poly,n); rlDrawRenderBatchActive();
}
static bool lightVisible(Light *L){ return L->p.x+L->r>cam.x && L->p.x-L->r<cam.x+VW && L->p.y+L->r>cam.y && L->p.y-L->r<cam.y+VH; }

static void bindLit(float losMin,float selfLit){
    float res[2]={(float)IW,(float)IH}; float lo=S.los?1.0f:0.0f;
    SetShaderValueTexture(shLit,uT_light,rtLight.texture); SetShaderValueTexture(shLit,uT_los,rtLos.texture);
    SetShaderValue(shLit,uT_res,res,SHADER_UNIFORM_VEC2); SetShaderValue(shLit,uT_losOn,&lo,SHADER_UNIFORM_FLOAT); SetShaderValue(shLit,uT_losMin,&losMin,SHADER_UNIFORM_FLOAT); SetShaderValue(shLit,uT_self,&selfLit,SHADER_UNIFORM_FLOAT);
}
static void drawTile(int sx,int sy,float x,float y){ DrawTexturePro(texTiles,(Rectangle){sx+0.05f,sy+0.05f,31.9f,31.9f},(Rectangle){x,y,TS,TS},v2(0,0),0,WHITE); }
static int floorSrcX(int x,int y){ int f=ftype[y][x], v=fvar[y][x]; switch(f){ case F_CARPET: return v*32; case F_TILE: return 128+(v&1)*32; case F_WOOD: return 192+(v&1)*32; default: return 256+(v&1)*32; } }

static Vector2 torchPoly[2][3000], losPoly[2][5000]; static int torchN[2], losN[2];
static double tLightCPU, tSimCPU;

static void renderWorld(void){
    Camera2D c2={0}; c2.target=v2(cam.x+vfr(-shake,shake)*0.5f,cam.y+vfr(-shake,shake)*0.5f); c2.zoom=IW/(float)VW;
    if(probe){ gpuSync(); prT0=GetTime(); }
    double t0=GetTime();
    // dynamic lights: torches + muzzle flashes
    nLights=nStatic;
    for(int i=0;i<2;i++){ Player *P=&pl[i]; if(!P->torch) { torchN[i]=0; continue; }
        Light *L=&lights[nLights++]; memset(L,0,sizeof *L); L->p=P->p; L->r=300; L->col=(Vector3){1.0f,0.93f,0.78f}; L->cur=1.1f; L->kind=LK_TORCH;
        L->dir=v2(cosf(P->aim),sinf(P->aim)); L->cosO=cosf(0.52f); L->cosI=cosf(0.30f);
        torchN[i]=S.shadows?visPoly(P->p,300,3,torchPoly[i],3000):0; L->poly=torchPoly[i]; L->npoly=torchN[i]; }
    if(S.los){ float R=(float)VW*0.75f; for(int i=0;i<2;i++) losN[i]=visPoly(pl[i].p,R,5,losPoly[i],5000); }
    tLightCPU=GetTime()-t0;

    // light buffer
    litCount=shadowCount=0;
    Camera2D cl=c2; cl.zoom=S.halfLight?0.5f:1.0f;
    BeginTextureMode(rtLight); ClearBackground((Color){11,12,19,255});
    BeginMode2D(cl); BeginBlendMode(BLEND_ADDITIVE); BeginShaderMode(shLight);
    for(int i=0;i<nStatic;i++){ if(S.lightsMode==2) break; if(S.lightsMode==1&&(i&1)) continue; Light *L=&lights[i]; if(!lightVisible(L)) continue; drawLight(L,L->poly,L->npoly); }
    for(int i=0;i<MAXFL;i++) if(flashes[i].life>0){ Flash *f=&flashes[i]; Light L={0}; L.p=f->p; L.r=f->r; L.col=f->col; L.cur=f->inten*f->life/(float)f->maxLife; if(lightVisible(&L)) drawLight(&L,f->poly,f->n); }
    for(int i=0;i<MAXFIRE;i++) if(fires[i].on){ Fire *F=&fires[i]; Light L={0}; L.p=F->p; L.r=F->kind==FK_CRATE?170:110; L.col=(Vector3){1.0f,0.55f,0.2f};
        float k=clampf(F->life/F->maxLife*3,0,1); L.cur=(F->kind==FK_CRATE?0.95f:0.55f)*k*(0.75f+0.15f*sinf(simT*11+i)+0.1f*sinf(simT*27+i*3)); if(lightVisible(&L)) drawLight(&L,F->poly,F->n); }
    { int nb=0; for(int i=0;i<nz&&nb<24;i++){ Zombie *z=&zs[i]; if(z->dead||z->burn<=0) continue; Light L={0}; L.p=z->p; L.r=70; L.col=(Vector3){1.0f,0.5f,0.18f}; L.cur=0.9f+0.2f*sinf(simT*13+i); if(lightVisible(&L)){ drawLight(&L,NULL,0); nb++; } } }
    for(int i=0;i<32;i++) if(fuses[i].on){ Light L={0}; L.p=tc(fuses[i].tx,fuses[i].ty); L.r=90; L.col=(Vector3){1.0f,0.6f,0.25f}; L.cur=0.8f+0.4f*sinf(simT*30); if(lightVisible(&L)) drawLight(&L,NULL,0); }
    EndShaderMode();
    BeginShaderMode(shCone); for(int i=nStatic;i<nLights;i++) drawCone(&lights[i],lights[i].poly,lights[i].npoly); EndShaderMode();
    EndBlendMode(); EndMode2D(); EndTextureMode();

    // line of sight
    BeginTextureMode(rtLos);
    if(S.los){ ClearBackground(BLACK); BeginMode2D(cl); BeginBlendMode(BLEND_ADDITIVE); for(int i=0;i<2;i++) fan(pl[i].p,losPoly[i],losN[i],WHITE); EndBlendMode(); EndMode2D(); }
    else ClearBackground(WHITE);
    EndTextureMode();

    if(probe){ gpuSync(); double t=GetTime(); prLight=t-prT0; prT0=t; }
    // scene
    BeginTextureMode(rtScene); ClearBackground(BLACK); BeginMode2D(c2);
    int x0=(int)(cam.x/TS)-1, y0=(int)(cam.y/TS)-1, x1=x0+VW/TS+3, y1=y0+VH/TS+3;
    if(x0<0)x0=0; if(y0<0)y0=0; if(x1>MW)x1=MW; if(y1>MH)y1=MH;
    BeginShaderMode(shLit); bindLit(0,0);
    for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++){ int t=tmap[y][x]; if(t==T_WALL) continue; drawTile(floorSrcX(x,y),0,x*TS,y*TS); }
    for(int cy=(int)(cam.y/DCH);cy<=(int)((cam.y+VH)/DCH)&&cy<DCY;cy++) for(int cx=(int)(cam.x/DCH);cx<=(int)((cam.x+VW)/DCH)&&cx<DCX;cx++)
        if(decUsed[cy][cx]) DrawTexturePro(rtDec[cy][cx].texture,(Rectangle){0,0,DCH*DS,-DCH*DS},(Rectangle){(float)cx*DCH,(float)cy*DCH,DCH,DCH},v2(0,0),0,WHITE);
    for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++) if(deco[y][x]==1) drawTile(384,32,x*TS,y*TS);
    rlDrawRenderBatchActive(); bindLit(0.5f,0.16f);
    for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++){ int t=tmap[y][x]; if(t==T_FLOOR) continue;
        if(t==T_WALL) drawTile(320,(tileAt(x,y+1)!=T_WALL)?32:0,x*TS,y*TS);
        else if(t==T_XBARREL) drawTile(480,32,x*TS,y*TS);
        else drawTile(352+(t-T_CAB)*32,0,x*TS,y*TS); }
    EndShaderMode();
    // sprites
    BeginShaderMode(shSpr);
    { float res[2]={(float)IW,(float)IH}; float lo=S.los?1.0f:0.0f, no=S.normals?1.0f:0.0f;
      SetShaderValueTexture(shSpr,uS_norm,texNrm); SetShaderValueTexture(shSpr,uS_light,rtLight.texture); SetShaderValueTexture(shSpr,uS_los,rtLos.texture);
      SetShaderValue(shSpr,uS_res,res,SHADER_UNIFORM_VEC2); SetShaderValue(shSpr,uS_losOn,&lo,SHADER_UNIFORM_FLOAT); SetShaderValue(shSpr,uS_normOn,&no,SHADER_UNIFORM_FLOAT); }
    for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead) continue;
        if(z->p.x<cam.x-24||z->p.y<cam.y-24||z->p.x>cam.x+VW+24||z->p.y>cam.y+VH+24) continue;
        int f = z->attackT>0 ? 12+(z->attackT/4)%8 : ((int)z->anim)%12;
        drawAnim(A_zom[z->var],f,z->p,z->ang,1.0f,rotTint(z->ang,z->hit?0.8f:0)); }
    for(int i=0;i<2;i++){ Player *P=&pl[i];
        if(P->moving) drawAnim(A_feetWalk,(int)P->feetT,P->p,P->moveAng,1.0f,rotTint(P->moveAng,0));
        else drawAnim(A_feetIdle,0,P->p,P->aim,1.0f,rotTint(P->aim,0));
        Anim *A; int f;
        if(P->reload>0){ A=A_body[i][P->weapon][3]; f=(int)((1-P->reload/(float)RELOAD[P->weapon])*A->frames); }
        else if(P->shootT>0){ A=A_body[i][P->weapon][2]; f=(6-P->shootT)/2; }
        else { A=A_body[i][P->weapon][P->moving?1:0]; f=(int)P->animT; }
        drawAnim(A,f,P->p,P->aim,1.0f,rotTint(P->aim,0)); }
    EndShaderMode();
    // emissives
    BeginBlendMode(BLEND_ADDITIVE);
    for(int i=0;i<nStatic;i++){ Light *L=&lights[i]; if(!lightVisible(L)) continue; if(S.lightsMode==2||(S.lightsMode==1&&(i&1))) continue;
        float k=clampf(L->cur/L->inten,0,1.2f); Color c={(unsigned char)clampf(L->col.x*255*k,0,255),(unsigned char)clampf(L->col.y*255*k,0,255),(unsigned char)clampf(L->col.z*255*k,0,255),255};
        switch(L->kind){
        case LK_LAMP: DrawRectangle((int)L->p.x-2,(int)L->p.y-2,4,4,c); DrawRectangle((int)L->p.x-1,(int)L->p.y-1,2,2,(Color){255,255,255,(unsigned char)(200*k)}); break;
        case LK_NEON: DrawRectangle((int)L->p.x-16,(int)L->p.y-1,32,2,c); DrawRectangle((int)L->p.x-17,(int)L->p.y-2,34,4,(Color){c.r,c.g,c.b,90}); break;
        case LK_SCREEN: DrawRectangle((int)L->p.x-5,(int)L->p.y-7,10,4,c); break;
        case LK_FIRE: for(int f=0;f<5;f++){ float a=simT*7+f*1.7f; DrawRectangle((int)(L->p.x-3+2*sinf(a)+f%3),(int)(L->p.y-3+2*cosf(a*1.3f)),2,2,f<2?(Color){255,230,150,255}:(Color){255,120,40,220}); } break; }
    }
    for(int i=0;i<MAXTR;i++) if(tracers[i].life>0) DrawLineEx(tracers[i].a,tracers[i].b,0.6f,(Color){255,220,140,(unsigned char)(70*tracers[i].life)});
    for(int i=0;i<2;i++) if(pl[i].shootT>3){ Player *P=&pl[i]; Vector2 d={cosf(P->aim),sinf(P->aim)};
        Vector2 tip={P->p.x+d.x*(TIPX[P->weapon]+5)-d.y*TIPY[P->weapon],P->p.y+d.y*(TIPX[P->weapon]+5)+d.x*TIPY[P->weapon]};
        drawFx(192,0,64,64,tip,14,P->aim*RAD2DEG,WHITE); }
    EndBlendMode();
    drawFlames();
    // laser sights: a red beam from the muzzle to whatever it first touches
    if(S.lasers){ BeginBlendMode(BLEND_ADDITIVE);
        for(int i=0;i<2;i++){ Player *P=&pl[i]; if(P->reload>0) continue; Vector2 d={cosf(P->aim),sinf(P->aim)};
            Vector2 tip={P->p.x+d.x*TIPX[P->weapon]-d.y*TIPY[P->weapon],P->p.y+d.y*TIPX[P->weapon]+d.x*TIPY[P->weapon]};
            float len=0; bool hitThing=false;
            for(;len<320;len+=2){ Vector2 q={tip.x+d.x*len,tip.y+d.y*len}; int qx=(int)floorf(q.x/TS), qy=(int)floorf(q.y/TS);
                if(occlPx(q.x,q.y)||tileAt(qx,qy)==T_XBARREL){ hitThing=true; break; }
                bool hz=false; if(qx>=0&&qy>=0&&qx<MW&&qy<MH) for(int k=zhead[qy*MW+qx];k>=0;k=znext[k]){ Vector2 dd={zs[k].p.x-q.x,zs[k].p.y-q.y}; if(dd.x*dd.x+dd.y*dd.y<36){ hz=true; break; } }
                if(hz){ hitThing=true; break; } }
            Vector2 end={tip.x+d.x*len,tip.y+d.y*len};
            const int segs=6; for(int k=0;k<segs;k++){ float a0=k/(float)segs, a1=(k+1)/(float)segs;
                DrawLineEx(v2(tip.x+d.x*len*a0,tip.y+d.y*len*a0),v2(tip.x+d.x*len*a1,tip.y+d.y*len*a1),0.55f,(Color){255,30,25,(unsigned char)(150*(1-a0*0.7f))}); }
            if(hitThing){ drawFx(0,0,32,32,end,7,0,(Color){255,40,30,170}); DrawCircleV(end,0.9f,(Color){255,190,180,255}); } }
        EndBlendMode(); }
    // health bars above each player (screen-up, not rotated), coloured per player so you can tell who is who
    if(S.hpBars) for(int i=0;i<2;i++){ Player *P=&pl[i]; float w=20, h=2.6f, x=P->p.x-w/2, y=P->p.y-17;
        Color pc = i==0 ? (Color){232,184,40,255} : (Color){70,150,235,255};
        float f=clampf(P->hp/(float)P->maxHp,0,1);
        DrawRectangleRounded((Rectangle){x-0.8f,y-0.8f,w+1.6f,h+1.6f},0.5f,4,(Color){8,8,10,210});
        DrawRectangleRounded((Rectangle){x,y,w*f,h},0.5f,4,pc);
        DrawRectangleRec((Rectangle){x,y,w*f,h*0.35f},(Color){255,255,255,60});
        DrawCircleV(v2(x-3.2f,y+h*0.5f),2.0f,(Color){8,8,10,210}); DrawCircleV(v2(x-3.2f,y+h*0.5f),1.3f,pc); }
    for(int i=0;i<MAXP;i++) if(parts[i].life>0) DrawRectangleV(parts[i].p,v2(1,1),(Color){120,14,16,255});
    EndMode2D(); EndTextureMode();

    if(probe){ gpuSync(); double t=GetTime(); prScene=t-prT0; prT0=t; }
    // bloom
    int BW=IW/4, BH=IH/4;
    BeginTextureMode(rtBloomA); ClearBackground(BLACK);
    if(S.bloom){ float tx[2]={1.0f/IW,1.0f/IH}; BeginShaderMode(shBright); SetShaderValue(shBright,uB_texel,tx,SHADER_UNIFORM_VEC2);
        DrawTexturePro(rtScene.texture,(Rectangle){0,0,(float)IW,-(float)IH},(Rectangle){0,0,(float)BW,(float)BH},v2(0,0),0,WHITE); EndShaderMode(); }
    EndTextureMode();
    if(S.bloom) for(int pass=0;pass<2;pass++){
        float d1[2]={1.0f/BW,0}, d2[2]={0,1.0f/BH};
        BeginTextureMode(rtBloomB); BeginShaderMode(shBlur); SetShaderValue(shBlur,uBl_dir,d1,SHADER_UNIFORM_VEC2);
        DrawTexturePro(rtBloomA.texture,(Rectangle){0,0,(float)BW,-(float)BH},(Rectangle){0,0,(float)BW,(float)BH},v2(0,0),0,WHITE); EndShaderMode(); EndTextureMode();
        BeginTextureMode(rtBloomA); BeginShaderMode(shBlur); SetShaderValue(shBlur,uBl_dir,d2,SHADER_UNIFORM_VEC2);
        DrawTexturePro(rtBloomB.texture,(Rectangle){0,0,(float)BW,-(float)BH},(Rectangle){0,0,(float)BW,(float)BH},v2(0,0),0,WHITE); EndShaderMode(); EndTextureMode();
    }
    if(probe){ gpuSync(); double t=GetTime(); prBloom=t-prT0; prT0=t; }
}

// ------------------------------------------------------------------ benchmark
static const char *glRenderer(void){ typedef const unsigned char *(*F)(unsigned int); F f=(F)SDL_GL_GetProcAddress("glGetString"); return f?(const char*)f(0x1F01):"?"; }

// ------------------------------------------------------------------ benchmark (v0.5: frame-locked timedemo)
// Every stage resets the world and draws exactly BENCH_FRAMES frames, one game step per frame, so every stage
// shows the same frames in the same order whatever the frame rate. The players walk a fixed route.
// A fingerprint of the world at the end of each stage proves the run really was the same.
typedef struct { const char *name; int res, zombies; bool shadows, los, bloom, normals; int lmode; bool half, batch, fire; bool classic; } Stage;
static const Stage STAGES[]={
    {"A  960x540 / 320 light (default)",     1, 300,true, true, true, true, 0,true, true,true},
    {"   1280x720 / 320 light",              2, 300,true, true, true, true, 0,true, true,true},
    {"   1280x720 / 640 light",              2, 300,true, true, true, true, 0,false,true,true},
    {"   960x540 / 640 light",               1, 300,true, true, true, true, 0,false,true,true},
    {"   640x360 / 640 light",               0, 300,true, true, true, true, 0,false,true,true},
    {"   default, old final pass (v0.5)",    1, 300,true, true, true, true, 0,true, true,true, true},
    {"   default, no shadows",               1, 300,false,true, true, true, 0,true, true,true},
    {"   default, no line of sight",         1, 300,true, false,true, true, 0,true, true,true},
    {"   default, no bloom",                 1, 300,true, true, false,true, 0,true, true,true},
    {"   default, no normal-lit sprites",    1, 300,true, true, true, false,0,true, true,true},
    {"   default, no fires (different run)", 1, 300,true, true, true, true, 0,true, true,false},
    {"   default, 600 zombies (different run)",1,600,true,true, true, true, 0,true, true,true},
    {"A  960x540 / 320 light (repeat)",      1, 300,true, true, true, true, 0,true, true,true},
};
#define NSTAGES ((int)(sizeof(STAGES)/sizeof(STAGES[0])))
#define BENCH_FRAMES 1620   /* 27 s of game time */
#define BENCH_WARM 120      /* first 2 s not counted */
#define PROBE_EVERY 30
typedef struct { double fps, ms, low, sim, build, swap, gl, gs, gb, gf; float t0, t1; unsigned int print; int frames, probes; } StageRes;
static StageRes SR[NSTAGES];
static bool benchExit=false; static int benchStage;
static double bSum, bSim, bBuild, bSwap, bGL, bGS, bGB, bGF; static int bFrames, bProbes; static float benchWorst[4000]; static int nbw;
static bool showBench=false; static Settings preBench; static int preNz;
static unsigned int worldPrint(void){   // FNV hash of everything the game decides: player and zombie positions, fires, map
    unsigned int h=2166136261u; int v;
    #define HV(x) { v=(int)(x); h=(h^(unsigned)v)*16777619u; }
    for(int i=0;i<2;i++){ HV(pl[i].p.x*16) HV(pl[i].p.y*16) HV(pl[i].aim*1000) HV(pl[i].ammo) }
    for(int i=0;i<nz;i++){ HV(zs[i].p.x*16) HV(zs[i].p.y*16) HV(zs[i].dead) HV(zs[i].hp) }
    for(int i=0;i<MAXFIRE;i++) if(fires[i].on){ HV(fires[i].p.x*16) HV(fires[i].p.y*16) }
    for(int y=0;y<MH;y++) for(int x=0;x<MW;x++) HV(tmap[y][x])
    return h;
}
static void applyStage(int i){ const Stage *s=&STAGES[i]; int old=S.resIdx; bool oh=S.halfLight; S.resIdx=s->res; nz=s->zombies; S.shadows=s->shadows; S.los=s->los; S.bloom=s->bloom; S.normals=s->normals; S.lightsMode=s->lmode; S.halfLight=s->half; S.batch=s->batch; benchFire=s->fire; S.fastFinal=!s->classic; if(old!=S.resIdx||oh!=S.halfLight) makeTargets(); resetActors(); routeIdx=0; vrs=0x1234567u;
    bSum=bSim=bBuild=bSwap=bGL=bGS=bGB=bGF=0; bFrames=bProbes=0; nbw=0; }
static int cmpd(const void *a,const void *b){ float x=*(const float*)a,y=*(const float*)b; return (x<y)-(x>y); }
static float readTemp(void){ FILE *f=fopen("/sys/class/thermal/thermal_zone0/temp","r"); if(!f) return -1; int v=0; int ok=fscanf(f,"%d",&v); fclose(f); return ok==1? v/1000.0f : -1; }
#define COOL_MAX 90.0f
static int benchCools=0; static float benchCoolTotal=0;
static bool benchCooling=false; static float benchCoolT, benchBaseTemp, stageStartTemp, benchTempNow;
static void finishBench(void);
static void startBench(void){ memset(SR,0,sizeof SR); benchCools=0; benchCoolTotal=0; preBench=S; preNz=nz; benchOn=true; benchStage=0; forceAI=true; menuOpen=false; SDL_GL_SetSwapInterval(0); benchBaseTemp=readTemp(); stageStartTemp=benchBaseTemp; benchCooling=false; applyStage(0); }
// Rest only if the chip is more than 3C warmer than when the benchmark started (black screen, vsync on, max COOL_MAX s).
static void coolTick(float dt){
    static float rt=0; benchCoolT+=dt; rt+=dt; if(rt>=0.5f){ rt=0; benchTempNow=readTemp(); }
    bool cool = benchBaseTemp<0 || benchTempNow<=benchBaseTemp+3.0f;
    if(cool||benchCoolT>=COOL_MAX){ benchCooling=false; benchCools++; benchCoolTotal+=benchCoolT; SDL_GL_SetSwapInterval(0); stageStartTemp=readTemp(); applyStage(benchStage); }
}
typedef struct { float dt, sim, build, swap; bool probe; double gl, gs, gb, gf; } FrameT;
static void benchTick(FrameT *t){
    if(frameNo>BENCH_WARM){
        if(t->probe){ bGL+=t->gl; bGS+=t->gs; bGB+=t->gb; bGF+=t->gf; bProbes++; }
        else { bSum+=t->dt; bSim+=t->sim; bBuild+=t->build; bSwap+=t->swap; bFrames++; if(nbw<4000) benchWorst[nbw++]=t->dt; }
    }
    if(frameNo>=BENCH_FRAMES){
        StageRes *r=&SR[benchStage];
        qsort(benchWorst,nbw,sizeof(float),cmpd); int k=nbw/100; if(k<1)k=1; double w=0; for(int i=0;i<k;i++) w+=benchWorst[i]; w/=k;
        double n=bFrames>0?bFrames:1, np=bProbes>0?bProbes:1;
        r->ms=bSum/n*1000; r->fps=1000/r->ms; r->low=1/w; r->sim=bSim/n; r->build=bBuild/n; r->swap=bSwap/n;
        r->gl=bGL/np*1000; r->gs=bGS/np*1000; r->gb=bGB/np*1000; r->gf=bGF/np*1000; r->frames=bFrames; r->probes=bProbes;
        r->t0=stageStartTemp; r->t1=readTemp(); r->print=worldPrint();
        printf("BENCH %-40s %6.1f fps %6.2f ms low %5.1f  sim %.2f build %.2f swap %.2f | gpu light %.2f scene %.2f bloom %.2f final %.2f | %08x\n",
            STAGES[benchStage].name,r->fps,r->ms,r->low,r->sim,r->build,r->swap,r->gl,r->gs,r->gb,r->gf,r->print); fflush(stdout);
        if(++benchStage>=NSTAGES) finishBench();
        else { benchTempNow=readTemp();
            if(benchBaseTemp>0 && benchTempNow>benchBaseTemp+3.0f){ benchCooling=true; benchCoolT=0; SDL_GL_SetSwapInterval(1); }
            else { stageStartTemp=benchTempNow; applyStage(benchStage); } }
    }
}
static void finishBench(void){
    benchOn=false; benchCooling=false; showBench=true; S=preBench; nz=preNz; makeTargets(); SDL_GL_SetSwapInterval(S.vsync?1:0); forceAI=false;
    char path[1024]; snprintf(path,sizeof path,"%sbench.txt",GetApplicationDirectory()); FILE *f=fopen(path,"w"); if(!f) return;
    if(benchStage<NSTAGES) fprintf(f,"(stopped early)\n");
    fprintf(f,"DEAD TIDE Light Lab v0.6 benchmark\nGL: %s\n",glRenderer());
    fprintf(f,"Frame-locked replay: every stage draws the same %d frames (%d counted, first %d are warm-up), one game step per frame,\n"
              "players on a fixed %d-stop route, nearest barrels set off at frames 180 and 900. Vsync off.\n",BENCH_FRAMES,BENCH_FRAMES-BENCH_WARM,BENCH_WARM,routeN);
    if(benchBaseTemp>0) fprintf(f,"Cooldown only when needed (more than 3C above the starting %.1fC, max %.0fs): %d cooldowns, %.0fs total.\n",benchBaseTemp,COOL_MAX,benchCools,benchCoolTotal);
    else fprintf(f,"No cooldowns (temperature not readable).\n");
    fprintf(f,"\n%-40s %6s %7s %6s | %5s %6s %5s | %13s %6s %6s %6s | %-9s %s\n","Stage","fps","ms","1%low","sim","build","swap","GPU: light+LOS","scene","bloom","final","temp","run");
    for(int i=0;i<NSTAGES;i++){ StageRes *r=&SR[i]; if(!r->frames) continue;
        bool shouldMatch = strstr(STAGES[i].name,"different run")==NULL;
        const char *same = !shouldMatch ? "differs (expected)" : (r->print==SR[0].print ? "same as A" : "DIFFERENT");
        char tmp[24]=""; if(r->t1>0) snprintf(tmp,sizeof tmp,"%2.0f->%2.0fC",r->t0,r->t1);
        fprintf(f,"%-40s %6.1f %7.2f %6.1f | %5.2f %6.2f %5.2f | %13.2f %6.2f %6.2f %6.2f | %-9s %s\n",STAGES[i].name,r->fps,r->ms,r->low,r->sim,r->build,r->swap,r->gl,r->gs,r->gb,r->gf,tmp,same); }
    if(SR[0].frames&&SR[NSTAGES-1].frames) fprintf(f,"\nRepeatability: A vs A repeat = %+.1f%% fps, %+.1f%% 1%% low. Treat smaller differences than this as noise.\n",
        (SR[NSTAGES-1].fps/SR[0].fps-1)*100,(SR[NSTAGES-1].low/SR[0].low-1)*100);
    fprintf(f,"\nColumns (ms): sim = game logic; build = CPU time preparing the frame (can include waiting on the GPU);\n"
              "swap = time inside the buffer swap. GPU columns come from 1 in %d frames where the GPU is made to finish\n"
              "after each pass (those frames aren't in the fps figures): light+LOS buffers, main scene, bloom, final upscale + HUD.\n",PROBE_EVERY);
    fclose(f); printf("Wrote %s\n",path);
}
static void buildRoute(void){
    // Start in the players' room, then visit the nearest room of each other kind in turn, then come back.
    int best=0; for(int i=1;i<nrooms;i++) if(rooms[i].w*rooms[i].h>rooms[best].w*rooms[best].h) best=i;
    bool used[160]={0}, kindDone[4]={0}; used[best]=true; kindDone[rooms[best].kind]=true;
    Vector2 cur=pl[0].p; routeN=0;
    for(int step=0;step<4&&routeN<7;step++){
        bfs(distA,&cur,1); int pick=-1, pd=65535;
        for(int i=0;i<nrooms;i++){ if(used[i]) continue; bool newKind=!kindDone[rooms[i].kind];
            int cx=rooms[i].x+rooms[i].w/2, cy=rooms[i].y+rooms[i].h/2; int d=distA[cy][cx]; if(d==65535) continue; if(!newKind) d+=10000;
            if(d<pd){ pd=d; pick=i; } }
        if(pick<0) break; used[pick]=true; kindDone[rooms[pick].kind]=true;
        Room *R=&rooms[pick]; int bx=R->x+R->w/2, by=R->y+R->h/2;
        for(int rr=0;rr<8;rr++){ bool f=false; for(int j=-rr;j<=rr&&!f;j++) for(int k=-rr;k<=rr&&!f;k++) if(tileAt(bx+k,by+j)==T_FLOOR){ bx+=k; by+=j; f=true; } if(f) break; }
        route[routeN++]=tc(bx,by); cur=route[routeN-1];
    }
    route[routeN++]=pl[0].p;
    printf("Bench route: %d stops\n",routeN);
}
// ------------------------------------------------------------------ stress test (thermal soak)
// Worst case, flat out, for a long time: 1280x720 scene, full-res lights, 600 zombies, all effects, vsync off,
// the benchmark route replayed back to back so barrels keep going off. Every 10 s it logs the SoC temperature,
// CPU clock, GPU clock and the firmware's throttle flags, plus the frame rate over those 10 s.
static bool stressOn=false, stressExit=false; static float stressMins=20, stressT, stressWin; static int stressWinFrames, stressLoops;
typedef struct { float t, temp, fps; int cpuMHz, gpuMHz; unsigned int thr; } StressPt;
static StressPt spts[1024]; static int nspts; static bool haveVcgen=true; static unsigned int thrSeen, thrBase;
static Settings preStress; static int preStressNz;
static int readCpuMHz(void){ int best=0; for(int c=0;c<4;c++){ char p[96]; snprintf(p,sizeof p,"/sys/devices/system/cpu/cpu%d/cpufreq/scaling_cur_freq",c); FILE *f=fopen(p,"r"); if(!f) continue; int v=0; if(fscanf(f,"%d",&v)==1&&v/1000>best) best=v/1000; fclose(f); } return best; }
static bool vcgen(const char *args,char *out,int n){
    if(!haveVcgen) return false; char cmd[96]; snprintf(cmd,sizeof cmd,"vcgencmd %s 2>/dev/null",args);
    FILE *p=popen(cmd,"r"); if(!p){ haveVcgen=false; return false; } out[0]=0; if(!fgets(out,n,p)) out[0]=0; int rc=pclose(p);
    if(rc!=0||!out[0]){ haveVcgen=false; return false; } return true; }
static unsigned int readThrottled(void){ char b[64]; if(!vcgen("get_throttled",b,sizeof b)) return 0xFFFFFFFFu; char *e=strchr(b,'='); return e?(unsigned int)strtoul(e+1,NULL,16):0xFFFFFFFFu; }
static int readGpuMHz(void){ char b[64]; if(!vcgen("measure_clock v3d",b,sizeof b)) return 0; char *e=strchr(b,'='); return e?(int)(strtoull(e+1,NULL,10)/1000000ull):0; }
static void startStress(void){
    preStress=S; preStressNz=nz; stressOn=true; forceAI=true; menuOpen=false; nspts=0; stressT=stressWin=0; stressWinFrames=0; stressLoops=0; thrSeen=0; haveVcgen=true;
    S.resIdx=2; S.halfLight=false; S.shadows=S.los=S.bloom=S.normals=S.grain=true; S.lightsMode=0; S.fastFinal=true; nz=600; benchFire=true;
    makeTargets(); resetActors(); routeIdx=0; SDL_GL_SetSwapInterval(0);
    unsigned int b0=readThrottled(); thrBase = b0==0xFFFFFFFFu ? 0 : (b0>>16)&0xF;   // "has happened since boot" flags already set before we started
}
static void finishStress(void){
    stressOn=false; S=preStress; nz=preStressNz; makeTargets(); SDL_GL_SetSwapInterval(S.vsync?1:0); forceAI=false; benchFire=false;
    char path[1024]; snprintf(path,sizeof path,"%sstress.txt",GetApplicationDirectory()); FILE *f=fopen(path,"w"); if(!f) return;
    float tmax=0, f1=0, f2=0; int n1=0, n2=0, cmin=99999, cmax=0, gmin=99999, gmax=0;
    for(int i=0;i<nspts;i++){ StressPt *p=&spts[i]; if(p->temp>tmax) tmax=p->temp; if(p->cpuMHz){ if(p->cpuMHz<cmin) cmin=p->cpuMHz; if(p->cpuMHz>cmax) cmax=p->cpuMHz; }
        if(p->gpuMHz){ if(p->gpuMHz<gmin) gmin=p->gpuMHz; if(p->gpuMHz>gmax) gmax=p->gpuMHz; }
        float win = stressT>=600 ? 300 : stressT/3;   // several route loops per window, so the route's own ups and downs average out
        if(p->t>=60 && p->t<60+win){ f1+=p->fps; n1++; } if(p->t>=stressT-win){ f2+=p->fps; n2++; } }
    f1=n1?f1/n1:0; f2=n2?f2/n2:0;
    fprintf(f,"DEAD TIDE Light Lab stress test (thermal soak)\nGL: %s\n",glRenderer());
    fprintf(f,"Worst case, vsync off: 1280x720 scene, 640x360 lights, 600 zombies, every effect on, benchmark route replayed back to back (%d loops) with barrels going off.\n",stressLoops);
    fprintf(f,"Ran %.1f of %.0f minutes. Samples every 10 s. Real play has vsync on, so it works the Pi less hard than this.\n\n",stressT/60,stressMins);
    fprintf(f,"Max SoC temperature: %.1fC   (Pi 5 starts throttling at 80C, hard limit 85C)\n",tmax);
    if(cmax) fprintf(f,"CPU clock: %d-%d MHz%s\n",cmin,cmax,cmin<cmax-100?"   <-- dropped, see the log":"");
    if(gmax) fprintf(f,"GPU clock: %d-%d MHz%s\n",gmin,gmax,gmin<gmax-50?"   <-- dropped, see the log":"");
    fprintf(f,"Frame rate, early vs late (minutes 1-6 vs the last 5, averaged over several route loops): %.1f -> %.1f fps (%+.1f%%)\n",f1,f2,f1>0?(f2/f1-1)*100:0);
    if(thrSeen==0xFFFFFFFFu||!haveVcgen) fprintf(f,"Firmware throttle flags: not available (vcgencmd not found)\n");
    else { fprintf(f,"Firmware throttle flags seen during the run: 0x%x\n",thrSeen);
        if(!thrSeen) fprintf(f,"  none: no under-voltage, no frequency cap, no throttling\n");
        if(thrSeen&0x1) fprintf(f,"  under-voltage detected (power supply)\n");
        if(thrSeen&0x2) fprintf(f,"  ARM frequency capped\n");
        if(thrSeen&0x4) fprintf(f,"  throttled\n");
        if(thrSeen&0x8) fprintf(f,"  soft temperature limit active\n"); }
    bool thermalOK = tmax<75 && (thrSeen==0||!haveVcgen) && (cmax==0||cmin>=cmax-100) && (f1<=0||f2>=f1*0.97f);
    const char *verdict = tmax<=0 ? "UNKNOWN - temperature couldn't be read on this machine"
                        : thermalOK ? "PASS - stayed well below the throttle point, clocks and frame rate held"
                        : tmax>=80||(haveVcgen&&(thrSeen&0xC)) ? "FAIL - the Pi throttled; it needs better cooling for long sessions"
                        : "CHECK - no throttling, but see the notes above";
    fprintf(f,"\nVerdict: %s\n\n",verdict);
    fprintf(f,"%7s %7s %7s %8s %8s %10s\n","time","temp","fps","CPU MHz","GPU MHz","throttle");
    for(int i=0;i<nspts;i++){ StressPt *p=&spts[i]; char th[16]; if(p->thr==0xFFFFFFFFu) snprintf(th,sizeof th,"n/a"); else snprintf(th,sizeof th,"0x%x",p->thr);
        fprintf(f,"%4d:%02d %6.1fC %7.1f %8d %8d %10s\n",(int)p->t/60,(int)p->t%60,p->temp,p->fps,p->cpuMHz,p->gpuMHz,th); }
    fclose(f); printf("Wrote %s\n",path);
}
static void stressTick(float dt){
    stressT+=dt; stressWin+=dt; stressWinFrames++;
    if(frameNo>=BENCH_FRAMES){ resetActors(); routeIdx=0; stressLoops++; }
    if(stressWin>=10.0f||nspts==0&&stressT>1.0f){
        StressPt *p=&spts[nspts<1024?nspts++:1023]; p->t=stressT; p->temp=readTemp(); p->fps=stressWinFrames/stressWin; p->cpuMHz=readCpuMHz(); p->gpuMHz=readGpuMHz();
        p->thr=readThrottled(); if(p->thr!=0xFFFFFFFFu) thrSeen|=(p->thr&0xF)|(((p->thr>>16)&0xF)&~thrBase);   // now, or happened since the last sample
        printf("STRESS %4.0fs %5.1fC %6.1f fps cpu %d MHz gpu %d MHz thr 0x%x\n",p->t,p->temp,p->fps,p->cpuMHz,p->gpuMHz,p->thr); fflush(stdout);
        stressWin=0; stressWinFrames=0; }
    if(stressT>=stressMins*60) finishStress();
}
static void drawStressOverlay(int sw,int sh){
    int fs=sh/36; char b[200]; StressPt *last=nspts?&spts[nspts-1]:NULL;
    int gx=sw/20, gy=sh-sh/3, gw=sw-sw/10, gh=sh/4;
    DrawRectangle(gx-10,gy-fs*2-10,gw+20,gh+fs*2+20,(Color){0,0,0,190});
    snprintf(b,sizeof b,"STRESS TEST  %d:%02d / %d:00   %s",(int)stressT/60,(int)stressT%60,(int)stressMins,last?TextFormat("%.1fC  %.0f fps  CPU %d MHz  GPU %d MHz",last->temp,last->fps,last->cpuMHz,last->gpuMHz):"warming up");
    DrawText(b,gx,gy-fs*2,fs,(Color){255,220,90,255});
    DrawText("red: temperature 40-85C   green: fps 0-120   START or B to stop",gx,gy-fs+2,fs*2/3,(Color){180,180,180,255});
    DrawRectangleLines(gx,gy,gw,gh,(Color){90,90,90,255});
    float y80=gy+gh-(80-40)/45.0f*gh; DrawLine(gx,(int)y80,gx+gw,(int)y80,(Color){255,60,60,120});
    float span=stressMins*60; if(span<1) span=1;
    for(int i=1;i<nspts;i++){ StressPt *a=&spts[i-1],*c=&spts[i];
        float x0=gx+a->t/span*gw, x1=gx+c->t/span*gw;
        DrawLineEx(v2(x0,gy+gh-clampf((a->temp-40)/45,0,1)*gh),v2(x1,gy+gh-clampf((c->temp-40)/45,0,1)*gh),2,(Color){255,90,80,255});
        DrawLineEx(v2(x0,gy+gh-clampf(a->fps/120,0,1)*gh),v2(x1,gy+gh-clampf(c->fps/120,0,1)*gh),2,(Color){120,255,140,255}); }
}
// ------------------------------------------------------------------ menu
enum { MI_SHADOWS, MI_LOS, MI_NORMALS, MI_BLOOM, MI_FAST, MI_GRAIN, MI_LIGHTS, MI_HALF, MI_BATCH, MI_RES, MI_ZOMBIES, MI_LASER, MI_HPBAR, MI_VSYNC, MI_STATS, MI_BENCH, MI_STRESS, MI_QUIT, MI_COUNT };
static bool quitReq=false;
static void menuChange(int item,int dir){
    switch(item){
    case MI_SHADOWS: S.shadows=!S.shadows; break; case MI_LOS: S.los=!S.los; break; case MI_NORMALS: S.normals=!S.normals; break;
    case MI_BLOOM: S.bloom=!S.bloom; break; case MI_GRAIN: S.grain=!S.grain; break;
    case MI_LIGHTS: S.lightsMode=(S.lightsMode+3+(dir?dir:1))%3; break;
    case MI_HALF: S.halfLight=!S.halfLight; makeTargets(); break; case MI_BATCH: S.batch=!S.batch; break;
    case MI_RES: S.resIdx=(S.resIdx+3+(dir?dir:1))%3; makeTargets(); break;
    case MI_ZOMBIES: nz+= (dir?dir:1)*100; if(nz>1000) nz=dir?1000:0; if(nz<0) nz=0; break;
    case MI_VSYNC: S.vsync=!S.vsync; SDL_GL_SetSwapInterval(S.vsync?1:0); break;
    case MI_STATS: S.stats=!S.stats; break; case MI_FAST: S.fastFinal=!S.fastFinal; break; case MI_LASER: S.lasers=!S.lasers; break; case MI_HPBAR: S.hpBars=!S.hpBars; break;
    case MI_BENCH: if(!dir) startBench(); break;
    case MI_STRESS: if(!dir) startStress(); break;
    case MI_QUIT: if(!dir) quitReq=true; break; }
}
static const char *onoff(bool b){ return b?"ON":"OFF"; }
static void menuLabel(int i,char *buf,int n){
    switch(i){
    case MI_SHADOWS: snprintf(buf,n,"Shadows: %s",onoff(S.shadows)); break; case MI_LOS: snprintf(buf,n,"Line of sight: %s",onoff(S.los)); break;
    case MI_NORMALS: snprintf(buf,n,"Normal-lit sprites: %s",onoff(S.normals)); break; case MI_BLOOM: snprintf(buf,n,"Bloom: %s",onoff(S.bloom)); break;
    case MI_GRAIN: snprintf(buf,n,"Film grain: %s",onoff(S.grain)); break; case MI_LIGHTS: snprintf(buf,n,"Room lights: %s",LMODE[S.lightsMode]); break;
    case MI_HALF: snprintf(buf,n,"Light buffer: %s",S.halfLight?"half res":"full res"); break; case MI_BATCH: snprintf(buf,n,"Light batching: %s",onoff(S.batch)); break;
    case MI_RES: snprintf(buf,n,"Scene res: %dx%d",RESW[S.resIdx],RESH[S.resIdx]); break; case MI_ZOMBIES: snprintf(buf,n,"Zombies: %d",nz); break;
    case MI_LASER: snprintf(buf,n,"Laser sights: %s",onoff(S.lasers)); break; case MI_HPBAR: snprintf(buf,n,"Health bars: %s",onoff(S.hpBars)); break;
    case MI_FAST: snprintf(buf,n,"Fast final pass: %s",onoff(S.fastFinal)); break;
    case MI_VSYNC: snprintf(buf,n,"Vsync: %s",onoff(S.vsync)); break; case MI_STATS: snprintf(buf,n,"Stats overlay: %s",onoff(S.stats)); break;
    case MI_BENCH: snprintf(buf,n,"Run benchmark (about 6 min)"); break; case MI_STRESS: snprintf(buf,n,"Run stress test (%.0f min)",stressMins); break; case MI_QUIT: snprintf(buf,n,"Quit"); break; }
}

// ------------------------------------------------------------------ main
int main(int argc,char **argv){
    int testFrames=0; const char *testShot="shot.png"; int winW=0, winH=0; bool windowed=false, benchArg=false;
    for(int i=1;i<argc;i++){
        if(!strcmp(argv[i],"--test")&&i+2<argc){ testFrames=atoi(argv[++i]); testShot=argv[++i]; forceAI=true; }
        else if(!strcmp(argv[i],"--windowed")&&i+2<argc){ windowed=true; winW=atoi(argv[++i]); winH=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--bench")){ benchArg=true; }
        else if(!strcmp(argv[i],"--stress")){ stressExit=true; if(i+1<argc&&atof(argv[i+1])>0) stressMins=(float)atof(argv[++i]); }
        else if(!strcmp(argv[i],"--auto")) forceAI=true;
        else if(!strcmp(argv[i],"--menu")) menuOpen=true;
        else if(!strcmp(argv[i],"--res")&&i+1<argc){ S.resIdx=atoi(argv[++i]); if(S.resIdx<0||S.resIdx>2) S.resIdx=1; }
        else if(!strcmp(argv[i],"--zombies")&&i+1<argc){ nz=atoi(argv[++i]); if(nz>MAXZ) nz=MAXZ; }
        else if(!strcmp(argv[i],"--noshadows")) S.shadows=false;
        else if(!strcmp(argv[i],"--nolos")) S.los=false;
        else if(!strcmp(argv[i],"--halflight")) S.halfLight=true;
        else if(!strcmp(argv[i],"--fulllight")) S.halfLight=false;
        else if(!strcmp(argv[i],"--nobloom")) S.bloom=false;
        else if(!strcmp(argv[i],"--nograin")) S.grain=false;
        else if(!strcmp(argv[i],"--classicfinal")) S.fastFinal=false;
    }
    SetTraceLogLevel(LOG_WARNING);
    if(!windowed){ SDL_Init(SDL_INIT_VIDEO); SDL_DisplayMode dm; if(SDL_GetDesktopDisplayMode(0,&dm)==0){ winW=dm.w; winH=dm.h; } else { winW=1920; winH=1080; } }
    SetConfigFlags(S.vsync?FLAG_VSYNC_HINT:0);
    InitWindow(winW,winH,"DEAD TIDE Light Lab");
    if(!windowed){ SDL_SetWindowFullscreen((SDL_Window*)GetWindowHandle(),SDL_WINDOW_FULLSCREEN_DESKTOP); HideCursor(); }
    SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER|SDL_INIT_JOYSTICK);
    glFinishPtr=(GLFinishFn)SDL_GL_GetProcAddress("glFinish");
    { char path[1024]; snprintf(path,sizeof path,"%sgamecontrollerdb.txt",GetApplicationDirectory()); if(FileExists(path)) printf("Mappings added: %d\n",SDL_GameControllerAddMappingsFromFile(path)); }
    printf("GL renderer: %s\n",glRenderer());
    SetTargetFPS(0); rlDisableBackfaceCulling();

    if(!loadArt()){ printf("Could not load assets/ folder\n"); CloseWindow(); return 1; }
    shLight=LoadShaderFromMemory(VS_LIGHT,FS_LIGHT); shCone=LoadShaderFromMemory(VS_LIGHT,FS_CONE); shLit=LoadShaderFromMemory(NULL,FS_LIT); shSpr=LoadShaderFromMemory(NULL,FS_SPR);
    shBright=LoadShaderFromMemory(NULL,FS_BRIGHT); shBlur=LoadShaderFromMemory(NULL,FS_BLUR); shFinal=LoadShaderFromMemory(NULL,FS_FINAL); shPost=LoadShaderFromMemory(NULL,FS_POST);
    uP_bloom=GetShaderLocation(shPost,"texBloom"); uP_noise=GetShaderLocation(shPost,"texNoise"); uP_bloomOn=GetShaderLocation(shPost,"bloomOn"); uP_grainOn=GetShaderLocation(shPost,"grainOn"); uP_ofs=GetShaderLocation(shPost,"noiseOfs");
    { Image n=GenImageWhiteNoise(128,128,0.5f); for(int i=0;i<128*128;i++){ Color *c=&((Color*)n.data)[i]; unsigned char v=(unsigned char)(GetRandomValue(0,255)); c->r=c->g=c->b=v; c->a=255; }
      texNoise=LoadTextureFromImage(n); UnloadImage(n); SetTextureFilter(texNoise,TEXTURE_FILTER_POINT); SetTextureWrap(texNoise,TEXTURE_WRAP_REPEAT); }
    uC_dir=GetShaderLocation(shCone,"ldir"); uC_cosO=GetShaderLocation(shCone,"cosO"); uC_cosI=GetShaderLocation(shCone,"cosI");
    uT_light=GetShaderLocation(shLit,"texLight"); uT_los=GetShaderLocation(shLit,"texLos"); uT_res=GetShaderLocation(shLit,"res"); uT_losOn=GetShaderLocation(shLit,"losOn"); uT_losMin=GetShaderLocation(shLit,"losMin"); uT_self=GetShaderLocation(shLit,"selfLit");
    uS_norm=GetShaderLocation(shSpr,"texNorm"); uS_light=GetShaderLocation(shSpr,"texLight"); uS_los=GetShaderLocation(shSpr,"texLos"); uS_res=GetShaderLocation(shSpr,"res"); uS_losOn=GetShaderLocation(shSpr,"losOn"); uS_normOn=GetShaderLocation(shSpr,"normalOn");
    uB_texel=GetShaderLocation(shBright,"texel"); uBl_dir=GetShaderLocation(shBlur,"dir");
    uF_bloom=GetShaderLocation(shFinal,"texBloom"); uF_bloomOn=GetShaderLocation(shFinal,"bloomOn"); uF_grainOn=GetShaderLocation(shFinal,"grainOn"); uF_t=GetShaderLocation(shFinal,"t");
    makeTargets(); for(int cy=0;cy<DCY;cy++) for(int cx=0;cx<DCX;cx++){ rtDec[cy][cx]=LoadRenderTexture((int)(DCH*DS),(int)(DCH*DS)); SetTextureFilter(rtDec[cy][cx].texture,TEXTURE_FILTER_BILINEAR); BeginTextureMode(rtDec[cy][cx]); ClearBackground(BLANK); EndTextureMode(); }
    initWorld(); memcpy(tmap0,tmap,sizeof tmap); resetActors(); buildRoute(); resetActors();
    if(benchArg){ benchExit=true; startBench(); }
    else if(stressExit) startStress();

    double acc=0, fpsT=0, logT=0; int fpsFrames=0; float fps=0, frameMs=0, cpuMs=0; double holdQuit=0;
    float ftHist[60]={0}; int fh=0;
    while(!WindowShouldClose() && !quitReq){
        double fstart=GetTime(); float dt=GetFrameTime(); if(dt>0.1f) dt=0.1f;
        static int loopN=0; if((loopN++)%60==0) scanPads();
        readPads();
        // assign pads: first pad -> P1, second -> P2
        for(int i=0;i<2;i++){ pl[i].pad = i<npads ? i : -1; }
        if(IsKeyDown(KEY_W)||IsKeyDown(KEY_A)||IsKeyDown(KEY_S)||IsKeyDown(KEY_D)||IsMouseButtonDown(MOUSE_BUTTON_LEFT)) kbHuman=true;
        pl[0].ai = forceAI || (pl[0].pad<0 && !kbHuman);
        pl[1].ai = forceAI || pl[1].pad<0;

        // menu / global input
        bool mUp=IsKeyPressed(KEY_UP), mDown=IsKeyPressed(KEY_DOWN), mLeft=IsKeyPressed(KEY_LEFT), mRight=IsKeyPressed(KEY_RIGHT), mOk=IsKeyPressed(KEY_ENTER), mBack=false, mToggle=IsKeyPressed(KEY_TAB)||IsKeyPressed(KEY_ESCAPE);
        bool quitHeld=false;
        for(int i=0;i<npads;i++){ mUp|=PRESSED(i,up); mDown|=PRESSED(i,down); mLeft|=PRESSED(i,left); mRight|=PRESSED(i,right); mOk|=PRESSED(i,a); mBack|=PRESSED(i,b); mToggle|=PRESSED(i,start);
            if(PRESSED(i,back)) S.stats=!S.stats; if(padNow[i].start&&padNow[i].back) quitHeld=true; }
        if(IsKeyPressed(KEY_F1)) S.stats=!S.stats;
        if((IsKeyDown(KEY_LEFT_ALT)||IsKeyDown(KEY_RIGHT_ALT))&&IsKeyPressed(KEY_F4)) break;
        holdQuit = quitHeld? holdQuit+dt : 0; if(holdQuit>1.0) break;
        if(showBench && (mOk||mBack||mToggle)){ showBench=false; mToggle=false; mOk=false; }
        if(benchOn && (mToggle||mBack)){ finishBench(); mToggle=false; }
        else if(stressOn && (mToggle||mBack)){ finishStress(); mToggle=false; }
        else if(mToggle) menuOpen=!menuOpen;
        else if(menuOpen){
            if(mUp) menuSel=(menuSel+MI_COUNT-1)%MI_COUNT; if(mDown) menuSel=(menuSel+1)%MI_COUNT;
            if(mLeft) menuChange(menuSel,-1); if(mRight) menuChange(menuSel,1); if(mOk) menuChange(menuSel,0); if(mBack) menuOpen=false;
        }

        // window scaling
        int sw=GetScreenWidth(), sh=GetScreenHeight(); float sc=fminf((float)sw/IW,(float)sh/IH); if(sc>=1) { float isc=floorf(sc); if(sc-isc<0.02f) sc=isc; }
        Rectangle dest={(sw-IW*sc)*0.5f,(sh-IH*sc)*0.5f,IW*sc,IH*sc};
        Vector2 mp=GetMousePosition(); Vector2 mouseWorld={(mp.x-dest.x)/sc*VW/IW+cam.x,(mp.y-dest.y)/sc*VH/IH+cam.y};

        if(benchOn && benchCooling){
            coolTick(dt);
            BeginDrawing(); ClearBackground(BLACK); int fs=GetScreenHeight()/30; char b[160];
            snprintf(b,sizeof b,"Cooling down before stage %d of %d",benchStage+1,NSTAGES); DrawText(b,GetScreenWidth()/2-MeasureText(b,fs)/2,GetScreenHeight()/2-fs*2,fs,(Color){224,180,35,255});
            if(benchTempNow>0) snprintf(b,sizeof b,"SoC %.1fC  (started at %.1fC)   %.0fs",benchTempNow,benchBaseTemp,benchCoolT); else snprintf(b,sizeof b,"%.0fs",benchCoolT);
            DrawText(b,GetScreenWidth()/2-MeasureText(b,fs*2/3)/2,GetScreenHeight()/2,fs*2/3,RAYWHITE);
            snprintf(b,sizeof b,"Last stage: %s  %.1f fps, 1%% low %.1f",STAGES[benchStage-1].name,SR[benchStage-1].fps,SR[benchStage-1].low); DrawText(b,GetScreenWidth()/2-MeasureText(b,fs/2)/2,GetScreenHeight()/2+fs*2,fs/2,(Color){160,160,160,255});
            EndDrawing(); WaitTime(0.02); continue; }
        double ts=GetTime();
        replayMode = benchOn||stressOn;
        if(replayMode){ simStep(mouseWorld); acc=0; }   // timedemo: exactly one game step per drawn frame
        else { acc+=dt; int steps=0; while(acc>=STEP && steps<4){ simStep(mouseWorld); acc-=STEP; steps++; } if(steps==4) acc=0; }
        tSimCPU=GetTime()-ts;
        probe = benchOn && frameNo>BENCH_WARM && frameNo%PROBE_EVERY==15;

        // camera: midpoint of both players, players kept on screen
        Vector2 mid={(pl[0].p.x+pl[1].p.x)*0.5f,(pl[0].p.y+pl[1].p.y)*0.5f};
        simCam.x=clampf(mid.x-VW/2,0,WORLD_W-VW); simCam.y=clampf(mid.y-VH/2,0,WORLD_H-VH);
        { float zs2=IW/(float)VW; cam.x=floorf(simCam.x*zs2)/zs2; cam.y=floorf(simCam.y*zs2)/zs2; }
        for(int i=0;i<2;i++){ pl[i].p.x=clampf(pl[i].p.x,simCam.x+10,simCam.x+VW-10); pl[i].p.y=clampf(pl[i].p.y,simCam.y+10,simCam.y+VH-10); }

        stampAll();
        renderWorld();

        if(S.fastFinal){
            // Bloom, vignette and grain applied at scene resolution, then a plain (shader-free) upscale to the screen.
            float bo=S.bloom?1.0f:0.0f, go=S.grain?1.0f:0.0f, ofs[2]={vfr(0,1),vfr(0,1)};
            BeginTextureMode(rtPost); BeginShaderMode(shPost);
            SetShaderValueTexture(shPost,uP_bloom,rtBloomA.texture); SetShaderValueTexture(shPost,uP_noise,texNoise);
            SetShaderValue(shPost,uP_bloomOn,&bo,SHADER_UNIFORM_FLOAT); SetShaderValue(shPost,uP_grainOn,&go,SHADER_UNIFORM_FLOAT); SetShaderValue(shPost,uP_ofs,ofs,SHADER_UNIFORM_VEC2);
            DrawTexturePro(rtScene.texture,(Rectangle){0,0,(float)IW,-(float)IH},(Rectangle){0,0,(float)IW,(float)IH},v2(0,0),0,WHITE);
            EndShaderMode(); EndTextureMode();
        }
        BeginDrawing(); ClearBackground(BLACK);
        if(S.fastFinal) DrawTexturePro(rtPost.texture,(Rectangle){0,0,(float)IW,-(float)IH},dest,v2(0,0),0,WHITE);
        else { BeginShaderMode(shFinal);
        { float bo=S.bloom?1.0f:0.0f, go=S.grain?1.0f:0.0f, t=(float)fmod(GetTime()*37.0,100.0);
          SetShaderValueTexture(shFinal,uF_bloom,rtBloomA.texture); SetShaderValue(shFinal,uF_bloomOn,&bo,SHADER_UNIFORM_FLOAT); SetShaderValue(shFinal,uF_grainOn,&go,SHADER_UNIFORM_FLOAT); SetShaderValue(shFinal,uF_t,&t,SHADER_UNIFORM_FLOAT); }
        DrawTexturePro(rtScene.texture,(Rectangle){0,0,(float)IW,-(float)IH},dest,v2(0,0),0,WHITE);
        EndShaderMode(); }

        int fs=sh/40; if(fs<16) fs=16; int pad=fs/2;
        if(S.stats||benchOn){
            char b[256]; int y=pad;
            DrawRectangle(pad/2,pad/2,fs*17,fs*7+pad,(Color){0,0,0,150});
            snprintf(b,sizeof b,"%.0f FPS   %.2f ms",fps,frameMs); DrawText(b,pad,y,fs+4,fps>=58?(Color){120,255,140,255}:(fps>=40?(Color){255,220,90,255}:(Color){255,90,90,255})); y+=fs+8;
            snprintf(b,sizeof b,"CPU: frame %.2f ms  sim %.2f  shadows %.2f",cpuMs,tSimCPU*1000,tLightCPU*1000); DrawText(b,pad,y,fs-4,RAYWHITE); y+=fs;
            snprintf(b,sizeof b,"Lights drawn %d (%d with shadows)",litCount,shadowCount); DrawText(b,pad,y,fs-4,RAYWHITE); y+=fs;
            snprintf(b,sizeof b,"Zombies %d  Fires %d  Scene %dx%d  Light %dx%d -> %dx%d",nzActive,nFiresActive,IW,IH,rtLight.texture.width,rtLight.texture.height,sw,sh); DrawText(b,pad,y,fs-4,RAYWHITE); y+=fs;
            snprintf(b,sizeof b,"Shadows %s  LOS %s  Normals %s  Bloom %s  Batch %s%s",onoff(S.shadows),onoff(S.los),onoff(S.normals),onoff(S.bloom),onoff(S.batch),S.halfLight?"  HalfLight":""); DrawText(b,pad,y,fs-4,RAYWHITE); y+=fs;
            snprintf(b,sizeof b,"P1 %s  P2 %s  pads %d",pl[0].ai?"CPU":"you",pl[1].ai?"CPU":"you",npads); DrawText(b,pad,y,fs-4,(Color){200,200,200,255}); y+=fs;
            DrawText("START: options   SELECT: stats   START+SELECT: quit",pad,y,fs-6,(Color){170,170,170,255});
        }
        if(benchOn){ char b[200]; snprintf(b,sizeof b,"BENCHMARK %d/%d: %s",benchStage+1,NSTAGES,STAGES[benchStage].name);
            int w=MeasureText(b,fs+2); DrawRectangle(sw/2-w/2-pad,sh-fs*3,w+pad*2,fs+pad,(Color){0,0,0,180}); DrawText(b,sw/2-w/2,sh-fs*3+pad/2,fs+2,(Color){255,220,90,255}); }
        if(showBench){ int w=fs*30, h=(NSTAGES+4)*fs+pad*2, x=sw/2-w/2, y=sh/2-h/2; DrawRectangle(x,y,w,h,(Color){5,6,10,235}); DrawRectangleLines(x,y,w,h,(Color){224,180,35,255});
            DrawText("Benchmark results (also saved to bench.txt)",x+pad,y+pad,fs,(Color){224,180,35,255});
            for(int i=0;i<NSTAGES;i++){ char b2[160]; if(!SR[i].frames) continue; snprintf(b2,sizeof b2,"%-40s %6.1f fps  1%% low %5.1f   %s",STAGES[i].name,SR[i].fps,SR[i].low,
                strstr(STAGES[i].name,"different")?"":(SR[i].print==SR[0].print?"same run":"DIFFERENT RUN")); DrawText(b2,x+pad,y+pad+(i+2)*fs,fs-6,RAYWHITE); }
            DrawText("Press A to close",x+pad,y+h-fs-pad/2,fs-6,(Color){170,170,170,255}); }
        if(menuOpen){ int w=fs*16, h=(MI_COUNT+2)*(fs+6)+pad, x=sw-w-pad, y=pad; DrawRectangle(x,y,w,h,(Color){5,6,10,225}); DrawRectangleLines(x,y,w,h,(Color){224,180,35,255});
            DrawText("LIGHT LAB OPTIONS",x+pad,y+pad/2,fs,(Color){224,180,35,255});
            for(int i=0;i<MI_COUNT;i++){ char b[96]; menuLabel(i,b,sizeof b); int yy=y+pad/2+(i+1)*(fs+6)+6;
                if(i==menuSel) DrawRectangle(x+4,yy-3,w-8,fs+4,(Color){224,180,35,60}); DrawText(b,x+pad,yy,fs-4,i==menuSel?(Color){255,230,150,255}:RAYWHITE); }
            DrawText("D-pad: move/change  A: select  B: close",x+pad,y+h-fs,fs-8,(Color){150,150,150,255}); }
        double prFinal=0; if(probe){ gpuSync(); prFinal=GetTime()-prT0; }
        if(stressOn) drawStressOverlay(sw,sh);
        cpuMs=(float)((GetTime()-fstart)*1000);
        double tsw=GetTime(); EndDrawing(); double tEnd=GetTime(), swapMs=(tEnd-tsw)*1000; static double prevEnd=0; float selfDt=prevEnd>0?(float)(tEnd-prevEnd):dt; prevEnd=tEnd;

        ftHist[fh++%60]=dt; fpsT+=dt; fpsFrames++;
        if(fpsT>=0.5){ fps=fpsFrames/(float)fpsT; frameMs=(float)(fpsT/fpsFrames*1000); fpsT=0; fpsFrames=0; }
        logT+=dt; if(logT>=5){ logT=0; printf("fps %.1f  frame %.2fms  cpu %.2fms  lights %d/%d  zombies %d  res %dx%d\n",fps,frameMs,cpuMs,litCount,shadowCount,nzActive,IW,IH); fflush(stdout); }
        if(benchOn){ FrameT ft={selfDt,(float)(tSimCPU*1000),(float)(cpuMs-tSimCPU*1000),(float)swapMs,probe,prLight,prScene,prBloom,prFinal}; benchTick(&ft); }
        if(stressOn) stressTick(selfDt);
        if(benchExit && !benchOn) break;
        if(stressExit && !stressOn) break;
        if(testFrames>0 && frameNo>=testFrames){ TakeScreenshot(testShot);
            if(getenv("LABDUMP")){ Image a=LoadImageFromTexture(rtLight.texture); ImageFlipVertical(&a); ExportImage(a,"dump_light.png"); Image b=LoadImageFromTexture(rtScene.texture); ImageFlipVertical(&b); ExportImage(b,"dump_scene.png"); }
            break; }
    }
    CloseWindow();
    return 0;
}
