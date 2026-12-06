// DEAD TIDE: bench (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ benchmark
static const char *glRenderer(void){ typedef const unsigned char *(*F)(unsigned int); F f=(F)SDL_GL_GetProcAddress("glGetString"); return f?(const char*)f(0x1F01):"?"; }

// ------------------------------------------------------------------ benchmark (v0.5: frame-locked timedemo)
// Every stage resets the world and draws exactly BENCH_FRAMES frames, one game step per frame, so every stage
// shows the same frames in the same order whatever the frame rate. The players walk a fixed route.
// A fingerprint of the world at the end of each stage proves the run really was the same.
typedef struct { const char *name; int res, zombies; bool shadows, los, bloom, normals; int lmode; bool half, batch, fire; bool classic; bool noAO, pointTiles, noOutline; const char *map; } Stage;
// One run covers everything: the Light Lab (settings, one at a time) then real levels, where the CPU players
// follow the level's benchmark route (Tiled 'route' points) through its doors and windows.
// Each map's first stage is its reference ("same as" checks and the history line); its last is a repeat.
static const Stage STAGES[]={
    {"A  lab, 960x540 / 320 light (default)",   1, 300,true, true, true, true, 0,true, true,true},
    {"   lab, 1280x720",                        2, 300,true, true, true, true, 0,true, true,true},
    {"   lab, 640x360",                         0, 300,true, true, true, true, 0,true, true,true},
    {"   lab, no shadows",                      1, 300,false,true, true, true, 0,true, true,true},
    {"   lab, no line of sight",                1, 300,true, false,true, true, 0,true, true,true},
    {"   lab, no bloom",                        1, 300,true, true, false,true, 0,true, true,true},
    {"   lab, no normal-lit sprites",           1, 300,true, true, true, false,0,true, true,true},
    {"   lab, no wall shadows",                 1, 300,true, true, true, true, 0,true, true,true, false,true},
    {"   lab, tiles not smoothed",              1, 300,true, true, true, true, 0,true, true,true, false,false,true},
    {"   lab, no wall outlines",                1, 300,true, true, true, true, 0,true, true,true, false,false,false,true},
    {"   lab, no fires (different run)",        1, 300,true, true, true, true, 0,true, true,false},
    {"   lab, 600 zombies (different run)",     1, 600,true, true, true, true, 0,true, true,true},
    {"A  lab, default (repeat)",                1, 300,true, true, true, true, 0,true, true,true},
    {"H  houses, 960x540 (default)",            1, 0,  true, true, true, true, 0,true, true,false, false,false,false,false,"houses"},
    {"   houses, 1280x720",                     2, 0,  true, true, true, true, 0,true, true,false, false,false,false,false,"houses"},
    {"   houses, 640x360",                      0, 0,  true, true, true, true, 0,true, true,false, false,false,false,false,"houses"},
    {"H  houses, default (repeat)",             1, 0,  true, true, true, true, 0,true, true,false, false,false,false,false,"houses"},
    {"S  street, 960x540 (default)",            1, 0,  true, true, true, true, 0,true, true,false, false,false,false,false,"street"},
    {"S  street, default (repeat)",             1, 0,  true, true, true, true, 0,true, true,false, false,false,false,false,"street"},
};
#define NSTAGES ((int)(sizeof(STAGES)/sizeof(STAGES[0])))
static const Stage *ST=STAGES; static int NST=NSTAGES;
static bool sameMap(const char *a,const char *b){ return (!a&&!b)||(a&&b&&!strcmp(a,b)); }
static int stageBase(int i){ int b=i; while(b>0&&sameMap(ST[b-1].map,ST[i].map)) b--; return b; }   // first stage on this map
static int benchFramesN=1620;   /* 27 s of game time (BENCH_FRAMES_TEST env shortens it for testing) */
#define BENCH_FRAMES benchFramesN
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
static void buildRoute(void);
// Switch to another map (NULL = the Light Lab) and set it up as at the start of play.
static const char *curMap=NULL, *preMap=NULL;
static void useLevelRoute(void){ if(levelMode){ routeN=nLvRoute; for(int i=0;i<nLvRoute;i++) route[i]=lvRoute[i]; } }
static void loadMap(const char *lvl){
    if(sameMap(lvl,curMap)) return;
    for(int i=0;i<nStatic;i++){ free(lights[i].poly); lights[i].poly=NULL; }
    doorsClear(); memset(ovl,0,sizeof ovl); memset(ovlT,0,sizeof ovlT); memset(ovl0,0,sizeof ovl0); memset(ovlT0,0,sizeof ovlT0);
    levelMode=false; levelArg=lvl; mapDirty=false; memset(deco,0,sizeof deco);
    initWorld(); memcpy(tmap0,tmap,sizeof tmap); aoDirty=true;
    Tune keep=T; T=TUNE_DEF; resetActors(); if(!levelMode) buildRoute(); else useLevelRoute(); T=keep; resetActors();
    curMap=lvl; printf("Map: now %s\n",lvl?lvl:"Light Lab");
}
static void applyStage(int i){ loadMap(ST[i].map); S.ao=!ST[i].noAO; SetTextureFilter(texTiles,ST[i].pointTiles?TEXTURE_FILTER_POINT:TEXTURE_FILTER_BILINEAR); benchNoOutline=ST[i].noOutline; const Stage *s=&ST[i]; int old=S.resIdx; bool oh=S.halfLight; S.resIdx=s->res; nz=s->zombies; S.shadows=s->shadows; S.los=s->los; S.bloom=s->bloom; S.normals=s->normals; S.lightsMode=s->lmode; S.halfLight=s->half; S.batch=s->batch; benchFire=s->fire; S.fastFinal=!s->classic; if(old!=S.resIdx||oh!=S.halfLight) makeTargets(); T=TUNE_DEF; resetActors(); routeIdx=0; vrs=0x1234567u;
    bSum=bSim=bBuild=bSwap=bGL=bGS=bGB=bGF=0; bFrames=bProbes=0; nbw=0; }
static int cmpd(const void *a,const void *b){ float x=*(const float*)a,y=*(const float*)b; return (x<y)-(x>y); }
static float readTemp(void){ FILE *f=fopen("/sys/class/thermal/thermal_zone0/temp","r"); if(!f) return -1; int v=0; int ok=fscanf(f,"%d",&v); fclose(f); return ok==1? v/1000.0f : -1; }
#define COOL_MAX 90.0f
static int benchCools=0; static float benchCoolTotal=0;
static bool benchCooling=false; static float benchCoolT, benchBaseTemp, stageStartTemp, benchTempNow;
static void finishBench(void);
static bool stageWanted(int i){ const char *o=getenv("BENCH_ONLY"); return !o||strstr(ST[i].name,o); }   // testing: only stages whose name contains this
static void startBench(void){ preMap=curMap; memset(SR,0,sizeof SR); benchCools=0; benchCoolTotal=0; preBench=S; preNz=nz; benchOn=true; benchStage=0; while(benchStage<NST-1&&!stageWanted(benchStage)) benchStage++; forceAI=true; menuOpen=false; SDL_GL_SetSwapInterval(0); benchBaseTemp=readTemp(); stageStartTemp=benchBaseTemp; benchCooling=false; applyStage(benchStage); }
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
            ST[benchStage].name,r->fps,r->ms,r->low,r->sim,r->build,r->swap,r->gl,r->gs,r->gb,r->gf,r->print); fflush(stdout);
        while(++benchStage<NST&&!stageWanted(benchStage)){} if(benchStage>=NST) finishBench();
        else { benchTempNow=readTemp();
            if(benchBaseTemp>0 && benchTempNow>benchBaseTemp+3.0f){ benchCooling=true; benchCoolT=0; SDL_GL_SetSwapInterval(1); }
            else { stageStartTemp=benchTempNow; applyStage(benchStage); } }
    }
}
// One line per map per finished run in bench_history.txt, compared with that map's last run: more than 5% slower
// (fps or 1% low, default setting, average of the reference stage and its repeat) is flagged.
static char benchVerdict[3][160]; static int nVerdict;
static void benchHistory(FILE *out){
    nVerdict=0; char path[1024]; snprintf(path,sizeof path,"%sbench_history.txt",GetApplicationDirectory());
    for(int i=0;i<NST;i++){ if(stageBase(i)!=i) continue; int rep=i; while(rep+1<NST&&sameMap(ST[rep+1].map,ST[i].map)) rep++;
        StageRes *a=&SR[i], *b=&SR[rep]; if(!a->frames||!b->frames||nVerdict>=3) continue;
        double fps=(a->fps+b->fps)*0.5, low=(a->low+b->low)*0.5; const char *kind= ST[i].map? ST[i].map : "lab";
        char line[256]; double lf=0, ll=0; char lrev[32]="", ldate[48]="";
        FILE *h=fopen(path,"r"); if(h){ while(fgets(line,sizeof line,h)){ char k[64],d[32],t[16],r[32]; double x,y;
                if(sscanf(line,"%31s %15s %63s %31s %lf %lf",d,t,k,r,&x,&y)==6 && !strcmp(k,kind)){ lf=x; ll=y; snprintf(lrev,sizeof lrev,"%s",r); snprintf(ldate,sizeof ldate,"%s %s",d,t); } } fclose(h); }
        char *v=benchVerdict[nVerdict++];
        if(lf>0){ double df=(fps/lf-1)*100, dl=(low/ll-1)*100; snprintf(v,160,"%-7s %5.1f fps, 1%% low %5.1f   vs last run (%s, code %s): %+.1f%% / %+.1f%%  %s",
                    kind,fps,low,ldate,lrev,df,dl,(df<-5||dl<-5)?"SLOWER: CHECK":"ok"); }
        else snprintf(v,160,"%-7s %5.1f fps, 1%% low %5.1f   (first run on this map: saved for next time)",kind,fps,low);
        fprintf(out,"%s\n",v);
        time_t now=time(NULL); struct tm *tm=localtime(&now); char ds[32]; strftime(ds,sizeof ds,"%Y-%m-%d %H:%M",tm);
        h=fopen(path,"a"); if(h){ fprintf(h,"%s %-12s %-10s %6.1f %6.1f   (fps, 1%% low at the default setting)\n",ds,kind,GIT_REV,fps,low); fclose(h); } }
}
static void finishBench(void){
    benchOn=false; benchCooling=false; showBench=true; S=preBench; nz=preNz; benchNoOutline=false; SetTextureFilter(texTiles,TEXTURE_FILTER_BILINEAR);
    makeTargets(); SDL_GL_SetSwapInterval(S.vsync?1:0); forceAI=false;
    char path[1024]; snprintf(path,sizeof path,"%sbench.txt",GetApplicationDirectory()); FILE *f=fopen(path,"w");
    if(f){
        if(benchStage<NST) fprintf(f,"(stopped early)\n");
        fprintf(f,"DEAD TIDE benchmark, code %s\nGL: %s\n",GIT_REV,glRenderer());
        fprintf(f,"Frame-locked replay: every stage draws the same %d frames (%d counted, first %d are warm-up), one game step per frame.\n"
                  "Light Lab: players on a fixed route, nearest barrels set off at frames 180 and 900. Levels: the CPU players follow the\n"
                  "level's benchmark route through its doors and windows, with the level's own zombies. Vsync off.\n",BENCH_FRAMES,BENCH_FRAMES-BENCH_WARM,BENCH_WARM);
        if(benchBaseTemp>0) fprintf(f,"Cooldown only when needed (more than 3C above the starting %.1fC, max %.0fs): %d cooldowns, %.0fs total.\n",benchBaseTemp,COOL_MAX,benchCools,benchCoolTotal);
        fprintf(f,"\n%-40s %6s %7s %6s | %5s %6s %5s | %13s %6s %6s %6s | %-9s %s\n","Stage","fps","ms","1%low","sim","build","swap","GPU: light+LOS","scene","bloom","final","temp","run");
        for(int i=0;i<NST;i++){ StageRes *r=&SR[i]; if(!r->frames) continue;
            if(i>0&&!sameMap(ST[i].map,ST[i-1].map)) fprintf(f,"\n");
            int base=stageBase(i); bool shouldMatch=strstr(ST[i].name,"different run")==NULL;
            const char *same= !shouldMatch?"differs (expected)": i==base?"reference": (r->print==SR[base].print?"same run":"DIFFERENT");
            char tmp[24]=""; if(r->t1>0) snprintf(tmp,sizeof tmp,"%2.0f->%2.0fC",r->t0,r->t1);
            fprintf(f,"%-40s %6.1f %7.2f %6.1f | %5.2f %6.2f %5.2f | %13.2f %6.2f %6.2f %6.2f | %-9s %s\n",ST[i].name,r->fps,r->ms,r->low,r->sim,r->build,r->swap,r->gl,r->gs,r->gb,r->gf,tmp,same); }
        fprintf(f,"\nAt the default setting (reference and repeat averaged), against the last run on each map:\n");
        benchHistory(f);
        fprintf(f,"\nColumns (ms): sim = game logic; build = CPU time preparing the frame (can include waiting on the GPU);\n"
                  "swap = time inside the buffer swap. GPU columns come from 1 in %d frames where the GPU is made to finish\n"
                  "after each pass (those frames aren't in the fps figures): light+LOS buffers, main scene, bloom, final upscale + HUD.\n",PROBE_EVERY);
        fclose(f); printf("Wrote %s\n",path); }
    loadMap(preMap);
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
