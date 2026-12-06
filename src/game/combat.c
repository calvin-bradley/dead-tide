// DEAD TIDE: combat (health, armour, melee, medkits, downed and revive, game over). Part of the unity build.
// Players only get hurt in levels. The Light Lab, benchmark and stress test keep everyone alive, so a benchmark
// run is the same every time.
static void makeNoise(Vector2 p,float r);
static void say(const char *m);
static int gameOverT;                     // ticks since everyone went down, 0 while the game's still on
static bool damageOn(void){ static int force=-1; if(force<0) force=getenv("COMBATTEST")!=NULL; return (levelMode||force) && !replayMode; }
static bool dbgC(void){ static int d=-1; if(d<0) d=getenv("COMBATDBG")!=NULL; return d; }
static bool infiniteAmmo(void){ return !levelMode || replayMode; }
static bool standing(const Player *P){ return !P->downed && !P->out; }

static float armourMax(int k){ return k==1?T.vest_armour: k==2?T.riot_armour: 0; }
static float armourAbsorb(int k){ return k==1?T.vest_absorb: k==2?T.riot_absorb: 0; }
static float armourSpeed(int k){ return k==1?T.vest_speed: k==2?T.riot_speed: 1; }
static const char *ARMOUR_NAME[3]={"","light vest","riot armour"};
// New armour is only taken if it would protect you more than what you're wearing now.
static bool giveArmour(Player *P,int k){
    if(armourMax(k)<=P->armour+0.5f) return false;
    P->armourKind=k; P->armour=armourMax(k); return true;
}

static void killZombie(Zombie *z){
    splat(z->p,9); addStamp(ST_CORPSE,z->p,z->ang*RAD2DEG,1,z->var,WHITE); z->dead=90; sfxAt("zombie_die",z->p);
}
// Damage a zombie. Returns true if it died.
static bool hurtZombie(Zombie *z,float dmg,Vector2 push){
    z->hp-=dmg; z->hit=4; z->p.x+=push.x; z->p.y+=push.y; z->aware=1;
    if(z->hp<=0.001f){ killZombie(z); return true; }
    return false;
}

static void downPlayer(Player *P){
    P->hp=0; P->downed=true; P->bleed=T.bleed_out; P->reviveP=P->healP=0; P->reload=0; P->meleeT=0; P->vaultT=0;
    if(P->inv[SL_SIDE]>=0){ P->slot=SL_SIDE; P->weapon=P->inv[SL_SIDE]; }   // down on the floor you can still use a pistol
    if(dbgC()) printf("f%d P%d down\n",frameNo,(int)(P-pl)+1);
    sfxAt("player_down",P->p); say(P==&pl[0]?"Player 1 is down!":"Player 2 is down!");
}
static void revivePlayer(Player *P){ if(dbgC()) printf("f%d P%d revived (self-revives left %d)\n",frameNo,(int)(P-pl)+1,P->selfRevives); P->downed=false; P->hp=T.revive_health; P->bleed=0; P->reviveP=0; P->hurtT=0; sfxAt("player_revive",P->p); }
static void hurtPlayer(Player *P,float dmg){
    if(!damageOn()||P->out||P->vaultT>0) return;
    P->hurtT=14;
    if(P->downed){ P->bleed-=T.downed_hit; sfxAt("player_hurt",P->p); return; }
    if(P->armourKind&&P->armour>0){ float a=dmg*armourAbsorb(P->armourKind); if(a>P->armour) a=P->armour; P->armour-=a; dmg-=a; sfxAt("armour_hit",P->p);
        if(P->armour<=0.5f){ P->armour=0; P->armourKind=0; say("Armour broken"); } }
    P->hp-=dmg; P->healP=0; if(dmg>0) sfxAt("player_hurt",P->p);
    for(int k=0,c=0;k<MAXP&&c<4;k++) if(parts[k].life<=0){ parts[k].p=P->p; float a=frange(0,2*PI), s=frange(0.4f,1.4f); parts[k].v=v2(cosf(a)*s,sinf(a)*s); parts[k].life=(int)frange(6,14); c++; }
    if(P->hp<=0) downPlayer(P);
}

// ---- melee: a short swing in front of you. The knife is silent and kills an unaware zombie outright;
// a gun butt hits several and shoves them back.
#define MELEE_T 16
static void startMelee(Player *P){
    if(P->meleeCD>0||P->meleeT>0||P->downed||P->out) return;
    P->meleeT=MELEE_T; P->meleeCD=(int)T.melee_cooldown; P->meleeHit=0; P->reload=0; P->healP=0; sfxAt("melee_swing",P->p);
}
static void meleeTick(Player *P){
    if(P->meleeCD>0) P->meleeCD--;
    if(P->meleeT<=0) return;
    if(--P->meleeT!=MELEE_T-6) return;           // the blow lands a few ticks into the swing
    int w=curWeapon(P); if(w<0) w=W_KNIFE; float reach=W[w].mreach+4; int maxHits= w==W_KNIFE?1:3;
    Vector2 d={cosf(P->aim),sinf(P->aim)};
    for(int pass=0;pass<maxHits;pass++){ Zombie *best=NULL; float bd=reach*reach;
        for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead||z->hit>4) continue; float dx=z->p.x-P->p.x, dy=z->p.y-P->p.y, d2=dx*dx+dy*dy;
            if(d2>=bd) continue; float l=sqrtf(d2); if(l>4&&(dx*d.x+dy*d.y)/l<0.45f) continue; if(!clearLine(P->p,z->p)) continue; best=z; bd=d2; }
        if(!best) break;
        bool stealth = w==W_KNIFE && !best->aware;
        float dmg = stealth? best->hp+1 : W[w].melee;
        bool died=hurtZombie(best,dmg,v2(d.x*(w==W_KNIFE?2:7),d.y*(w==W_KNIFE?2:7)));
        if(!died){ best->hit=10; sfxAt("melee_hit",best->p); }
        if(w!=W_KNIFE) makeNoise(P->p,90);
        P->meleeHit++; }
}

// ---- medkits: hold the button to use one (you slow down and can't shoot while you do)
static void healTick(Player *P,bool want){
    if(!want||P->medkits<=0||P->hp>=P->maxHp||!standing(P)){ P->healP=0; return; }
    P->healP+=STEP/T.medkit_time;
    if(P->healP>=1){ if(dbgC()) printf("f%d P%d medkit\n",frameNo,(int)(P-pl)+1); P->medkits--; P->hp=fminf(P->maxHp,P->hp+T.medkit_heal); P->healP=0; sfxAt("medkit",P->p); }
}

// ---- downed: crawl, shoot a pistol, bleed out. Your partner holds use next to you to get you up, or you
// use one of your own self-revives. Returns true while this player's use button is taken up by reviving.
static int revFrame[2];
static bool reviveTick(int idx,bool useDown){
    Player *P=&pl[idx], *Q=&pl[idx^1];
    if(P->out) return true;
    if(P->downed){
        P->bleed-=STEP;
        if(P->bleed<=0){ if(dbgC()) printf("f%d P%d bled out\n",frameNo,idx+1); P->out=true; P->downed=false; sfxAt("player_die",P->p); addStamp(ST_CORPSE,P->p,P->aim*RAD2DEG,1,0,(Color){140,140,150,255});
            say(idx==0?"Player 1 didn't make it":"Player 2 didn't make it"); return true; }
        if(useDown && P->selfRevives>0 && frameNo-revFrame[idx]>1){ P->reviveP+=STEP/T.self_revive_time; revFrame[idx]=frameNo;
            if(P->reviveP>=1){ P->selfRevives--; revivePlayer(P); } }
        else if(frameNo-revFrame[idx]>1) P->reviveP=0;
        return true; }
    if(Q->downed && useDown){ float dx=Q->p.x-P->p.x, dy=Q->p.y-P->p.y;
        if(dx*dx+dy*dy<22*22){ Q->reviveP+=STEP/T.revive_time; revFrame[idx^1]=frameNo; P->healP=0;
            if(Q->reviveP>=1) revivePlayer(Q);
            return true; } }
    return false;
}

// Game over once nobody is standing and nobody can get themselves back up.
static void gameOverCheck(void){
    if(!damageOn()){ gameOverT=0; return; }
    bool lost=true; for(int i=0;i<2;i++){ Player *P=&pl[i]; if(standing(P)||(P->downed&&P->selfRevives>0)) lost=false; }
    if(lost){ if(gameOverT==0){ sfxUI("game_over"); if(dbgC()) printf("f%d GAME OVER\n",frameNo); } gameOverT++; } else gameOverT=0;
}

// ---- HUD: a panel for each player in the bottom corners, prompts over heads, a red flash when you're hit
static void drawBar(int x,int y,int w,int h,float f,Color c){
    DrawRectangle(x-1,y-1,w+2,h+2,(Color){0,0,0,170}); DrawRectangle(x,y,(int)(w*clampf(f,0,1)),h,c);
}
static void drawCellRect(int cell,Rectangle d,Vector2 o,float rot,Color c);
static void drawPlayerPanel(int i,int sw,int sh){
    Player *P=&pl[i]; int fs=sh/38; if(fs<13) fs=13; int w=fs*13, h=fs*4+fs/2, m=fs;
    int x= i==0? m : sw-m-w, y=sh-m-h;
    Color pc= i==0? (Color){232,184,40,255} : (Color){70,150,235,255};
    DrawRectangle(x,y,w,h,(Color){0,0,0,120});
    DrawRectangle(x,y,4,h,pc);
    int tx=x+fs/2+4, ty=y+fs/4;
    if(P->out){ DrawText(i==0?"PLAYER 1  -  DEAD":"PLAYER 2  -  DEAD",tx,ty+fs,fs,(Color){200,60,60,255}); return; }
    char b[96];
    if(P->downed){ snprintf(b,sizeof b,"DOWN  %.0fs",P->bleed>0?P->bleed:0); DrawText(b,tx,ty,fs,(Color){255,80,70,255});
        drawBar(tx,ty+fs+2,w-fs-8,fs/2,P->bleed/T.bleed_out,(Color){200,40,40,255}); }
    else { DrawText(i==0?"P1":"P2",tx,ty,fs,pc);
        drawBar(tx+fs*2,ty+2,w-fs*3-8,fs/2,P->hp/P->maxHp,P->hp<30?(Color){230,60,50,255}:(Color){90,200,90,255});
        if(P->armourKind) drawBar(tx+fs*2,ty+fs/2+5,(int)((w-fs*3-8)*fminf(1,armourMax(P->armourKind)/T.riot_armour)),fs/4,P->armour/armourMax(P->armourKind),(Color){90,150,240,255}); }
    int wpn=curWeapon(P);
    if(wpn>=0){ if(W[wpn].ammo==AM_NONE) snprintf(b,sizeof b,"%s",W[wpn].name);
        else if(infiniteAmmo()) snprintf(b,sizeof b,"%s  %d",W[wpn].name,P->reload>0?0:P->mag[wpn]);
        else snprintf(b,sizeof b,"%s  %d / %d",W[wpn].name,P->reload>0?0:P->mag[wpn],P->spare[W[wpn].ammo]);
        bool low=W[wpn].ammo!=AM_NONE&&P->mag[wpn]==0&&P->spare[W[wpn].ammo]==0&&!infiniteAmmo();
        DrawText(b,tx,ty+fs+fs/2+2,fs,low?(Color){230,80,60,255}:RAYWHITE); }
    // slots: what you're carrying, the one in hand highlighted
    int sx=tx, sy=ty+fs*3-2, cs=fs+fs/2;
    for(int s=0;s<NSLOT;s++){ int ww=P->inv[s]; Color bg= s==P->slot?(Color){255,255,255,60}:(Color){0,0,0,90};
        DrawRectangle(sx,sy,cs,cs*2/3,bg);
        if(ww>=0) drawCellRect(CELL_GEAR+4+(ww==W_RIFLE?2:ww==W_PISTOL?0:ww==W_SHOTGUN?1:3),(Rectangle){sx+cs/2.0f,sy+cs/3.0f,cs*0.9f,cs*0.9f},v2(cs*0.45f,cs*0.45f),0,WHITE);
        sx+=cs+3; }
    sx+=fs/2; drawCellRect(CELL_GEAR,(Rectangle){sx+cs/3.0f,sy+cs/3.0f,cs*0.7f,cs*0.7f},v2(cs*0.35f,cs*0.35f),0,WHITE);
    snprintf(b,sizeof b,"%d",P->medkits); DrawText(b,sx+cs*2/3+2,sy,fs,RAYWHITE);
    if(levelMode){ snprintf(b,sizeof b,"get-ups %d",P->selfRevives); DrawText(b,x+w-MeasureText(b,fs*3/4)-6,sy+fs/6,fs*3/4,(Color){180,180,180,200}); }
}
static void overheadText(int i,const char *t,float prog,int sw,int sh,float up){
    float sc=(float)sw/VW; int fs=sh/40; if(fs<12) fs=12;
    Vector2 s={(pl[i].p.x-cam.x)*sc,(pl[i].p.y-cam.y)*sc-fs*up}; int w=MeasureText(t,fs);
    DrawRectangle((int)s.x-w/2-6,(int)s.y-4,w+12,fs+8,(Color){0,0,0,160}); DrawText(t,(int)s.x-w/2,(int)s.y,fs,RAYWHITE);
    if(prog>0){ DrawRectangle((int)s.x-w/2,(int)s.y+fs+6,w,4,(Color){60,60,60,200}); DrawRectangle((int)s.x-w/2,(int)s.y+fs+6,(int)(w*fminf(prog,1)),4,(Color){120,220,120,255}); }
}
static void drawCombatHud(int sw,int sh){
    if(replayMode) return;
    for(int i=0;i<2;i++){ Player *P=&pl[i], *Q=&pl[i^1];
        if(P->hurtT>0&&!P->ai){ unsigned char a=(unsigned char)(P->hurtT*9); int t=sh/7;
            DrawRectangleGradientV(0,0,sw,t,(Color){180,0,0,a},(Color){180,0,0,0}); DrawRectangleGradientV(0,sh-t,sw,t,(Color){180,0,0,0},(Color){180,0,0,a}); }
        const char *use= P->pad>=0? "A":"E", *heal= P->pad>=0? "Down":"H";
        char b[64];
        if(P->downed){ if(P->selfRevives>0&&!P->ai){ snprintf(b,sizeof b,"Hold %s: get up (%d left)",use,P->selfRevives); overheadText(i,b,P->reviveP,sw,sh,3.4f); }
            else overheadText(i,"DOWN",P->reviveP,sw,sh,3.4f); }
        else if(standing(P)&&Q->downed&&!P->ai){ float dx=Q->p.x-P->p.x, dy=Q->p.y-P->p.y; if(dx*dx+dy*dy<22*22){ snprintf(b,sizeof b,"Hold %s: revive",use); overheadText(i,b,Q->reviveP,sw,sh,3.4f); } }
        else if(P->healP>0){ overheadText(i,"Medkit",P->healP,sw,sh,3.4f); }
        else if(standing(P)&&!P->ai&&P->hp<35&&P->medkits>0&&levelMode&&(frameNo/40)%2){ snprintf(b,sizeof b,"Hold %s: medkit",heal); overheadText(i,b,0,sw,sh,3.4f); }
        if(levelMode) drawPlayerPanel(i,sw,sh); }
    if(gameOverT>0){ float k=fminf(1,gameOverT/90.0f); int big=sh/8, fs=sh/30;
        DrawRectangle(0,0,sw,sh,(Color){20,0,0,(unsigned char)(170*k)});
        const char *t="YOU DIED"; DrawText(t,sw/2-MeasureText(t,big)/2,sh/2-big,big,(Color){200,30,30,(unsigned char)(255*k)});
        if(gameOverT>90){ const char *r= (pl[0].ai&&pl[1].ai)? "restarting..." : "Press A or Enter to try again";
            DrawText(r,sw/2-MeasureText(r,fs)/2,sh/2+big/3,fs,(Color){230,230,230,255}); } }
}

// ---- CPU partner (levels only): melee what's in its face, get its partner up, patch itself up when it's quiet,
// change gun when one runs dry.
static unsigned short distR[MH][MW];
static void aiCombat(int idx,Vector2 *mv,bool *use,bool *heal,bool *melee,bool *fire,int *cycle){
    Player *P=&pl[idx], *Q=&pl[idx^1]; (void)cycle;
    if(P->downed){ float wait= standing(Q)&&!Q->ai? 8.0f: 1.5f; if(P->selfRevives>0 && T.bleed_out-P->bleed>wait) *use=true; return; }
    Zombie *nzb=NULL; float nd=1e9f;
    for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead) continue; float dx=z->p.x-P->p.x, dy=z->p.y-P->p.y, d2=dx*dx+dy*dy; if(d2<nd){ nd=d2; nzb=z; } }
    nd=sqrtf(nd);
    if(nzb&&nd<17&&P->meleeCD<=0&&P->reload==0){ P->aim=atan2f(nzb->p.y-P->p.y,nzb->p.x-P->p.x); *melee=true; }
    if(Q->downed){ float dx=Q->p.x-P->p.x, dy=Q->p.y-P->p.y, d=sqrtf(dx*dx+dy*dy);
        if(d<16){ *mv=v2(0,0); *use=true; }
        else { if(idx==1){ Vector2 dir; if(stepField(distB,P->p,&dir)) *mv=dir; else *mv=v2(dx/d,dy/d); }
            else { if(frameNo%20==0||distR[(int)(Q->p.y/TS)][(int)(Q->p.x/TS)]!=0){ Vector2 s=Q->p; bfs(distR,&s,1); }
                Vector2 dir; if(stepField(distR,P->p,&dir)) *mv=dir; else *mv=v2(dx/d,dy/d); P->retarget=0; } }
        return; }
    if(P->hp<45&&P->medkits>0&&nd>90){ *heal=true; *fire=false; *mv=v2(mv->x*0.3f,mv->y*0.3f); }
    int w=P->weapon;
    if(W[w].ammo!=AM_NONE&&P->mag[w]==0&&P->spare[W[w].ammo]==0&&P->reload==0){
        int to=SL_MELEE; for(int s=SL_LONG;s>=SL_SIDE;s--){ int g=P->inv[s]; if(g>=0&&(P->mag[g]>0||P->spare[W[g].ammo]>0)){ to=s; break; } }
        switchSlot(P,to); }
    else if(W[w].ammo==AM_NONE&&frameNo%60==idx*30){ for(int s=SL_LONG;s>=SL_SIDE;s--){ int g=P->inv[s]; if(g>=0&&(P->mag[g]>0||P->spare[W[g].ammo]>0)){ switchSlot(P,s); break; } } }
}
