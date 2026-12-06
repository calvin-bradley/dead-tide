// DEAD TIDE: decals (part of the unity build, included by src/main.c)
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
static bool benchOn=false, benchFire=false, benchNoOutline=false; static bool replayMode=false;   /* bench or stress: fixed route, one step per frame */
// Visual-only randomness (camera shake) has its own generator, so drawing more or fewer frames can never change the game.
static unsigned int vrs=0x1234567u;
static float vfr(float a,float b){ vrs^=vrs<<13; vrs^=vrs>>17; vrs^=vrs<<5; return a+(b-a)*((vrs&0xFFFFFF)/16777216.0f); }
// The game uses an unsnapped camera; the renderer snaps it to whole pixels. Otherwise the scene resolution would change the game.
static Vector2 simCam;
static bool simSees(Vector2 p,float r){ return p.x+r>simCam.x && p.x-r<simCam.x+640 && p.y+r>simCam.y && p.y-r<simCam.y+360; }
// Fixed benchmark route: a tour through different kinds of room.
static Vector2 route[48]; static int routeN, routeIdx;
// Per-pass GPU timing on sampled frames (glFinish between passes).
static bool probe; static double prT0, prLight, prScene, prBloom;
typedef void (*GLFinishFn)(void); static GLFinishFn glFinishPtr;
static void gpuSync(void){ if(glFinishPtr){ rlDrawRenderBatchActive(); glFinishPtr(); } }
