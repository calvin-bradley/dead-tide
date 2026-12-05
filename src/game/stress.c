// DEAD TIDE: stress (part of the unity build, included by src/main.c)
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
    makeTargets(); T=TUNE_DEF; resetActors(); routeIdx=0; SDL_GL_SetSwapInterval(0);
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
    if(frameNo>=BENCH_FRAMES){ T=TUNE_DEF; resetActors(); routeIdx=0; stressLoops++; }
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
