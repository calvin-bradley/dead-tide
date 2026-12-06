// DEAD TIDE: levelplay (exit check and level HUD while playing a level; placeholder until the game state machine)

static void levelTick(float dt){
    if(!levelMode || replayMode) return;
    if(lvExitT==0 && lvHasExit && CheckCollisionPointRec(pl[0].p,(Rectangle){lvExit.x-10,lvExit.y-10,lvExit.width+20,lvExit.height+20})){ lvExitT=0.001f; printf("Level: exit reached after %.0f s\n",simT); }
    if(lvExitT>0){ lvExitT+=dt; if(lvExitT>5){ resetActors(); } }   // for now: show the banner, then restart the level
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
