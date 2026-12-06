// DEAD TIDE: levelplay (exit check and level HUD while playing a level; placeholder until the game state machine)

static void levelTick(float dt){
    if(!levelMode || replayMode) return;
    Rectangle ex={lvExit.x-10,lvExit.y-10,lvExit.width+20,lvExit.height+20};
    if(lvExitT==0 && lvHasExit && gameOverT==0){ for(int i=0;i<2;i++) if(standing(&pl[i])&&CheckCollisionPointRec(pl[i].p,ex)){ lvExitT=0.001f; printf("Level: exit reached after %.0f s\n",simT); break; } }
    if(lvExitT>0){ lvExitT+=dt; if(lvExitT>5){ resetActors(); } }   // for now: show the banner, then restart the level
    if(gameOverT>90){ bool again=IsKeyPressed(KEY_ENTER)||(pl[0].ai&&pl[1].ai&&gameOverT>300);
        for(int i=0;i<npads;i++) if(PRESSED(i,a)||PRESSED(i,start)) again=true;
        if(again) resetActors(); }
}

static void drawLevelHud(int sw,int sh){
    if(!levelMode) return;
    drawDoorHud(sw,sh);
    char b[128]; int fs=sh/30; if(fs<14) fs=14;
    snprintf(b,sizeof b,"%s   zombies %d",levelName,nzActive);
    DrawText(b,sw/2-MeasureText(b,fs)/2,fs/2,fs,(Color){220,220,220,200});
    if(lvExitT>0){
        const char *t="EXIT REACHED"; int big=sh/9;
        DrawRectangle(0,sh/2-big,sw,big*2,(Color){0,0,0,150});
        DrawText(t,sw/2-MeasureText(t,big)/2,sh/2-big/2-big/4,big,(Color){120,255,140,255});
        DrawText("restarting the level",sw/2-MeasureText("restarting the level",fs)/2,sh/2+big/2,fs,RAYWHITE);
    }
}
