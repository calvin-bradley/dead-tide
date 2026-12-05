// DEAD TIDE: bench (part of the unity build, included by src/main.c)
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
static void applyStage(int i){ const Stage *s=&STAGES[i]; int old=S.resIdx; bool oh=S.halfLight; S.resIdx=s->res; nz=s->zombies; S.shadows=s->shadows; S.los=s->los; S.bloom=s->bloom; S.normals=s->normals; S.lightsMode=s->lmode; S.halfLight=s->half; S.batch=s->batch; benchFire=s->fire; S.fastFinal=!s->classic; if(old!=S.resIdx||oh!=S.halfLight) makeTargets(); T=TUNE_DEF; resetActors(); routeIdx=0; vrs=0x1234567u;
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
