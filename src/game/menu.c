// DEAD TIDE: menu (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ menu
enum { MI_SHADOWS, MI_LOS, MI_NORMALS, MI_BLOOM, MI_FAST, MI_GRAIN, MI_LIGHTS, MI_HALF, MI_BATCH, MI_RES, MI_ZOMBIES, MI_LASER, MI_HPBAR, MI_AO, MI_VOLUME, MI_VSYNC, MI_STATS, MI_BENCH, MI_STRESS, MI_QUIT, MI_COUNT };
static bool quitReq=false;
static void menuChange(int item,int dir){
    switch(item){
    case MI_SHADOWS: S.shadows=!S.shadows; break; case MI_LOS: S.los=!S.los; break; case MI_NORMALS: S.normals=!S.normals; break;
    case MI_BLOOM: S.bloom=!S.bloom; break; case MI_GRAIN: S.grain=!S.grain; break;
    case MI_LIGHTS: S.lightsMode=(S.lightsMode+3+(dir?dir:1))%3; break;
    case MI_HALF: S.halfLight=!S.halfLight; makeTargets(); break; case MI_BATCH: S.batch=!S.batch; break;
    case MI_RES: S.resIdx=(S.resIdx+3+(dir?dir:1))%3; makeTargets(); break;
    case MI_ZOMBIES: nz+= (dir?dir:1)*100; if(nz>1000) nz=dir?1000:0; if(nz<0) nz=0; break;
    case MI_VOLUME: { int v=(int)(sfxMaster*10+0.5f)+(dir?dir:1); if(v>10) v=dir?10:0; if(v<0) v=0; sfxMaster=v/10.0f; sfxUI("torch_click"); } break;
    case MI_VSYNC: S.vsync=!S.vsync; SDL_GL_SetSwapInterval(S.vsync?1:0); break;
    case MI_STATS: S.stats=!S.stats; break; case MI_FAST: S.fastFinal=!S.fastFinal; break; case MI_LASER: S.lasers=!S.lasers; break; case MI_HPBAR: S.hpBars=!S.hpBars; break; case MI_AO: S.ao=!S.ao; break;
    case MI_BENCH: if(!dir) startBench(); break;
    case MI_STRESS: if(!dir && !levelMode) startStress(); break;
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
    case MI_VSYNC: snprintf(buf,n,"Vsync: %s",onoff(S.vsync)); break; case MI_STATS: snprintf(buf,n,"Stats overlay: %s",onoff(S.stats)); break; case MI_AO: snprintf(buf,n,"Wall shadows: %s",onoff(S.ao)); break; case MI_VOLUME: snprintf(buf,n,"Sound volume: %d%s",(int)(sfxMaster*10+0.5f),audioOk?"":" (no audio device)"); break;
    case MI_BENCH: snprintf(buf,n,"Run benchmark (about 10 min)"); break; case MI_STRESS: snprintf(buf,n,levelMode?"Stress test: start without a level":"Run stress test (%.0f min)",stressMins); break; case MI_QUIT: snprintf(buf,n,"Quit"); break; }
}
