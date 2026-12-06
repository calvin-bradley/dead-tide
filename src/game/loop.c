// DEAD TIDE: loop and main() (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ main
int main(int argc,char **argv){
#ifdef _WIN32
    { char lp[1200]; snprintf(lp,sizeof lp,"%slog.txt",GetApplicationDirectory()); freopen(lp,"w",stdout); setvbuf(stdout,NULL,_IONBF,0); }   // no console on Windows: log to a file
#endif
    int testFrames=0; const char *testShot="shot.png"; int winW=0, winH=0; bool windowed=false, benchArg=false;
    for(int i=1;i<argc;i++){
        if(!strcmp(argv[i],"--test")&&i+2<argc){ testFrames=atoi(argv[++i]); testShot=argv[++i]; forceAI=true; }
        else if(!strcmp(argv[i],"--windowed")&&i+2<argc){ windowed=true; winW=atoi(argv[++i]); winH=atoi(argv[++i]); }
        else if(!strcmp(argv[i],"--bench")){ benchArg=true; }
        else if(!strcmp(argv[i],"--stress")){ stressExit=true; if(i+1<argc&&atof(argv[i+1])>0) stressMins=(float)atof(argv[++i]); }
        else if(!strcmp(argv[i],"--auto")) forceAI=true;
        else if(!strcmp(argv[i],"--level")&&i+1<argc) levelArg=argv[++i];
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
    soundInit();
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
    tuneInit(); weapInit(); T=TUNE_DEF;   // route is built on the defaults, then the file values take over
    if(stressExit) levelArg=NULL;   // the stress test always uses the Light Lab map; the benchmark runs on a level if given one
    { const char *e=getenv("BENCH_FRAMES_TEST"); if(e&&atoi(e)>200) benchFramesN=atoi(e); }
    initWorld(); memcpy(tmap0,tmap,sizeof tmap); resetActors(); if(!levelMode) buildRoute(); else useLevelRoute(); T=tuneFile; resetActors(); curMap=levelMode?levelArg:NULL;
    if(benchArg){ benchExit=true; startBench(); }
    else if(stressExit) startStress();

    double acc=0, fpsT=0, logT=0; int fpsFrames=0; float fps=0, frameMs=0, cpuMs=0; double holdQuit=0;
    float ftHist[60]={0}; int fh=0;
    while(!WindowShouldClose() && !quitReq){
        double fstart=GetTime(); float dt=GetFrameTime(); if(dt>0.1f) dt=0.1f;
        static int loopN=0; if((loopN++)%60==0) scanPads();
        readPads(); latchInputs();
        // assign pads: first pad -> P1, second -> P2. Once the keyboard and mouse are used, they're P1 and the
        // first pad moves to P2 (one person on the keyboard, one on a pad).
        if(IsKeyDown(KEY_W)||IsKeyDown(KEY_A)||IsKeyDown(KEY_S)||IsKeyDown(KEY_D)||IsMouseButtonDown(MOUSE_BUTTON_LEFT)) kbHuman=true;
        if(kbHuman){ pl[0].pad=-1; pl[1].pad= npads>0? 0 : -1; }
        else for(int i=0;i<2;i++){ pl[i].pad = i<npads ? i : -1; }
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
            snprintf(b,sizeof b,"Cooling down before stage %d of %d",benchStage+1,NST); DrawText(b,GetScreenWidth()/2-MeasureText(b,fs)/2,GetScreenHeight()/2-fs*2,fs,(Color){224,180,35,255});
            if(benchTempNow>0) snprintf(b,sizeof b,"SoC %.1fC  (started at %.1fC)   %.0fs",benchTempNow,benchBaseTemp,benchCoolT); else snprintf(b,sizeof b,"%.0fs",benchCoolT);
            DrawText(b,GetScreenWidth()/2-MeasureText(b,fs*2/3)/2,GetScreenHeight()/2,fs*2/3,RAYWHITE);
            snprintf(b,sizeof b,"Last stage: %s  %.1f fps, 1%% low %.1f",ST[benchStage-1].name,SR[benchStage-1].fps,SR[benchStage-1].low); DrawText(b,GetScreenWidth()/2-MeasureText(b,fs/2)/2,GetScreenHeight()/2+fs*2,fs/2,(Color){160,160,160,255});
            EndDrawing(); WaitTime(0.02); continue; }
        double ts=GetTime();
        replayMode = benchOn||stressOn;
        tuneTick(replayMode,dt); weapTick(replayMode); levelTick(dt); soundTick(replayMode);
        if(replayMode){ simStep(mouseWorld); acc=0; }   // timedemo: exactly one game step per drawn frame
        else { acc+=dt; int steps=0; while(acc>=STEP && steps<4){ simStep(mouseWorld); acc-=STEP; steps++; } if(steps==4) acc=0; }
        tSimCPU=GetTime()-ts;
        probe = benchOn && frameNo>BENCH_WARM && frameNo%PROBE_EVERY==15;

        // camera: midpoint of both players, players kept on screen
        Vector2 mid={(pl[0].p.x+pl[1].p.x)*0.5f,(pl[0].p.y+pl[1].p.y)*0.5f};
        if(pl[0].out!=pl[1].out) mid=pl[pl[0].out?1:0].p;   // one player gone: follow the other
        simCam.x=clampf(mid.x-VW/2,0,WORLD_W-VW); simCam.y=clampf(mid.y-VH/2,0,WORLD_H-VH);
        { float zs2=IW/(float)VW; cam.x=floorf(simCam.x*zs2)/zs2; cam.y=floorf(simCam.y*zs2)/zs2; }
        for(int i=0;i<2;i++) if(!pl[i].out){ pl[i].p.x=clampf(pl[i].p.x,simCam.x+10,simCam.x+VW-10); pl[i].p.y=clampf(pl[i].p.y,simCam.y+10,simCam.y+VH-10); }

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
        if(benchOn){ char b[200]; snprintf(b,sizeof b,"BENCHMARK %d/%d: %s",benchStage+1,NST,ST[benchStage].name);
            int w=MeasureText(b,fs+2); DrawRectangle(sw/2-w/2-pad,sh-fs*3,w+pad*2,fs+pad,(Color){0,0,0,180}); DrawText(b,sw/2-w/2,sh-fs*3+pad/2,fs+2,(Color){255,220,90,255}); }
        if(showBench){ int lf=fs-8; if(lf<10) lf=10; int w=fs*34, h=(NST+8)*lf+pad*3, x=sw/2-w/2, y=sh/2-h/2; DrawRectangle(x,y,w,h,(Color){5,6,10,235}); DrawRectangleLines(x,y,w,h,(Color){224,180,35,255});
            DrawText("Benchmark results (also saved to bench.txt)",x+pad,y+pad,fs,(Color){224,180,35,255});
            int yy=y+pad+fs+lf/2;
            for(int i=0;i<NST;i++){ char b2[160]; if(!SR[i].frames) continue; int base=stageBase(i);
                if(i>0&&!sameMap(ST[i].map,ST[i-1].map)) yy+=lf/2;
                snprintf(b2,sizeof b2,"%-40s %6.1f fps  1%% low %5.1f   %s",ST[i].name,SR[i].fps,SR[i].low,
                    strstr(ST[i].name,"different")?"":i==base?"":(SR[i].print==SR[base].print?"same run":"DIFFERENT RUN"));
                DrawText(b2,x+pad,yy,lf,RAYWHITE); yy+=lf; }
            yy+=lf/2; for(int i=0;i<nVerdict;i++){ DrawText(benchVerdict[i],x+pad,yy,lf,strstr(benchVerdict[i],"SLOWER")?(Color){255,90,90,255}:(Color){120,255,140,255}); yy+=lf; }
            DrawText("Press A to close",x+pad,y+h-fs-pad/2,fs-6,(Color){170,170,170,255}); }
        if(menuOpen){ int w=fs*16, h=(MI_COUNT+2)*(fs+6)+pad, x=sw-w-pad, y=pad; DrawRectangle(x,y,w,h,(Color){5,6,10,225}); DrawRectangleLines(x,y,w,h,(Color){224,180,35,255});
            DrawText("LIGHT LAB OPTIONS",x+pad,y+pad/2,fs,(Color){224,180,35,255});
            for(int i=0;i<MI_COUNT;i++){ char b[96]; menuLabel(i,b,sizeof b); int yy=y+pad/2+(i+1)*(fs+6)+6;
                if(i==menuSel) DrawRectangle(x+4,yy-3,w-8,fs+4,(Color){224,180,35,60}); DrawText(b,x+pad,yy,fs-4,i==menuSel?(Color){255,230,150,255}:RAYWHITE); }
            DrawText("D-pad: move/change  A: select  B: close",x+pad,y+h-fs,fs-8,(Color){150,150,150,255}); }
        double prFinal=0; if(probe){ gpuSync(); prFinal=GetTime()-prT0; }
        if(stressOn) drawStressOverlay(sw,sh);
        drawCombatHud(sw,sh); drawLevelHud(sw,sh); drawTuneToast(sw,sh);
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
