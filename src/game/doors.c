// DEAD TIDE: doors (doors, windows, garage doors and pickups placed as objects in Tiled)
//
//   swing door   opens when anyone walks into it (away from them); a player opening it knocks zombies back;
//                swings shut a few seconds after the doorway is clear
//   use door     A / E to open and shut; can be locked (needs its key, or a crowbar held for a few seconds);
//                zombies bash a closed one until it breaks
//   window       glass: lets light and sight through, stops movement; bullets or zombies smash it (noise);
//                once smashed, players and zombies climb through by pushing against it for a moment
//   garage       roller shutter or up-and-over: A / E to open (slow, noisy); locked ones need the key or a crowbar
// A closed door's tiles are T_DOOR / T_GLASS / T_GARAGE; an open one's are T_FLOOR. Changing between the two
// rebuilds the wall outlines and nearby lights (rebuildAround).

enum { DK_SWING, DK_USE, DK_GLASS, DK_ROLLER, DK_UPOVER };
#define MAXDOOR 128
#define MAXPICK 32
typedef struct {
    int kind, x, y, len, axis;      // first tile, length in tiles, axis 1 across / 2 up-down
    bool locked0, locked, blocking, broken;
    char key[16];
    float open, target;             // 0 shut .. 1 open
    float side;                     // which way a swing door swung (+1 / -1 across the door line)
    int clearT, hp, noiseT;
} Door;
typedef struct { Vector2 p; char item[24]; bool taken; } Pickup;
static Door doors[MAXDOOR]; static int ndoors;
static Pickup picks[MAXPICK]; static int npicks;
static bool teamCrowbar; static char teamKeys[8][16]; static int nTeamKeys;
static char doorMsg[96]; static float doorMsgT;
static char prompt[2][64]; static float promptProg[2];

static void makeNoise(Vector2 p,float r){
    for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead) continue; float dx=z->p.x-p.x, dy=z->p.y-p.y; if(dx*dx+dy*dy<r*r) z->aware=1; }
}
static void say(const char *m){ snprintf(doorMsg,sizeof doorMsg,"%s",m); doorMsgT=2.5f; }

static Vector2 doorCentre(const Door *D){ float L=D->len*TS*0.5f;
    return D->axis==1? v2(D->x*TS+L, D->y*TS+TS*0.5f) : v2(D->x*TS+TS*0.5f, D->y*TS+L); }
// where p sits relative to the door: along (0..len*TS inside the span) and across (signed distance from the door line)
static void doorLocal(const Door *D,Vector2 p,float *along,float *across){
    if(D->axis==1){ *along=p.x-D->x*TS; *across=p.y-(D->y*TS+TS*0.5f); }
    else { *along=p.y-D->y*TS; *across=p.x-(D->x*TS+TS*0.5f); } }
static bool inDoorway(const Door *D,Vector2 p,float reach){ float a,c; doorLocal(D,p,&a,&c); return a>-2&&a<D->len*TS+2&&fabsf(c)<reach; }

static void setBlocking(Door *D,bool b){
    if(D->blocking==b) return; D->blocking=b;
    if(getenv("DOORDBG")) printf("door %d (kind %d) %s at frame %d\n",(int)(D-doors),D->kind,b?"shut":"open",frameNo);
    int t= !b?T_FLOOR: D->kind==DK_GLASS?T_GLASS: (D->kind==DK_ROLLER||D->kind==DK_UPOVER)?T_GARAGE: T_DOOR;
    for(int k=0;k<D->len;k++){ int x=D->x+(D->axis==1?k:0), y=D->y+(D->axis==2?k:0); tmap[y][x]=(unsigned char)t; }
    Vector2 c=doorCentre(D); rebuildAround((int)(c.x/TS),(int)(c.y/TS));
}
static bool teamHasKey(const char *k){ for(int i=0;i<nTeamKeys;i++) if(!strcmp(teamKeys[i],k)) return true; return false; }

static void addDoor(int kind,int x,int y,int len,int axis,bool locked,const char *key){
    if(ndoors>=MAXDOOR||len<1) return; Door *D=&doors[ndoors]; memset(D,0,sizeof *D);
    D->kind=kind; D->x=x; D->y=y; D->len=len; D->axis=axis; D->locked0=locked; snprintf(D->key,sizeof D->key,"%s",key);
    for(int k=0;k<len;k++){ int tx=x+(axis==1?k:0), ty=y+(axis==2?k:0); if(tx<0||ty<0||tx>=MW||ty>=MH) continue;
        doorIdx[ty][tx]=(unsigned char)(ndoors+1); doorAxis[ty][tx]=(unsigned char)axis;
        tmap[ty][tx]= kind==DK_GLASS?T_GLASS: (kind==DK_ROLLER||kind==DK_UPOVER)?T_GARAGE: T_DOOR; }
    ndoors++;
}
static void addPickup(Vector2 p,const char *item){ if(npicks>=MAXPICK) return; Pickup *P=&picks[npicks++]; P->p=p; snprintf(P->item,sizeof P->item,"%.23s",item); P->taken=false; }

// Back to how the level started (the tiles themselves are restored from tmap0 by resetActors).
static void doorsReset(void){
    for(int i=0;i<ndoors;i++){ Door *D=&doors[i]; D->locked=D->locked0; D->blocking=true; D->broken=false; D->open=D->target=0; D->side=1; D->clearT=0; D->noiseT=0;
        D->hp= D->kind==DK_GLASS?240: D->kind==DK_USE?900: 0; }
    for(int i=0;i<npicks;i++) picks[i].taken=false;
    teamCrowbar=false; nTeamKeys=0; doorMsgT=0;
}

static void breakGlass(Door *D,Vector2 at){
    if(D->kind!=DK_GLASS||D->broken) return; D->broken=true;
    if(getenv("DOORDBG")) printf("window %d smashed at frame %d\n",(int)(D-doors),frameNo);
    for(int k=0;k<D->len;k++){ Vector2 c=doorCentre(D); Vector2 p= D->axis==1? v2(D->x*TS+k*TS+8,c.y) : v2(c.x,D->y*TS+k*TS+8);
        for(int s=0;s<6;s++) addStamp(ST_HOLE,v2(p.x+frange(-8,8),p.y+frange(-8,8)),frange(0,360),0.6f,0,(Color){190,220,235,200}); }
    makeNoise(at,340);
}
static void breakGlassAt(int tx,int ty,Vector2 at){ if(tx<0||ty<0||tx>=MW||ty>=MH||!doorIdx[ty][tx]) return; breakGlass(&doors[doorIdx[ty][tx]-1],at); }

// Opening/closing finished? Then the doorway changes between blocking and open.
static bool occupied(const Door *D){
    for(int i=0;i<2;i++) if(inDoorway(D,pl[i].p,9)) return true;
    for(int i=0;i<nz;i++) if(!zs[i].dead&&inDoorway(D,zs[i].p,9)) return true;
    return false; }
static void doorSettle(Door *D){
    if(D->kind==DK_GLASS) return;
    bool b = D->kind==DK_SWING||D->kind==DK_USE ? D->open<0.35f : D->open<0.85f;
    if(b && !D->blocking && occupied(D)){ D->target=1; return; }   // never shut on someone standing in the doorway
    setBlocking(D,b);
}
static void doorsClear(void){ ndoors=npicks=0; memset(doorIdx,0,sizeof doorIdx); memset(doorAxis,0,sizeof doorAxis); }
// An explosion: windows smash, use doors are blown off, swing doors fly open.
static void doorsBlast(Vector2 p,float r){
    for(int n=0;n<ndoors;n++){ Door *D=&doors[n]; Vector2 c=doorCentre(D); float dx=c.x-p.x, dy=c.y-p.y; if(dx*dx+dy*dy>r*r) continue;
        if(D->kind==DK_GLASS) breakGlass(D,c);
        else if(D->kind==DK_USE){ D->broken=true; D->locked=false; D->target=1; }
        else if(D->kind==DK_SWING){ D->target=1; D->clearT=0; } }
}

static void tryUse(Door *D,Player *P,int pi){
    if(D->kind==DK_SWING||D->kind==DK_GLASS) return;
    bool garage = D->kind==DK_ROLLER||D->kind==DK_UPOVER;
    if(D->locked){
        if(D->key[0]&&teamHasKey(D->key)){ if(P->useNow){ D->locked=false; D->target=1; say("Unlocked"); if(garage) makeNoise(doorCentre(D),300); } return; }
        if(teamCrowbar){
            snprintf(prompt[pi],sizeof prompt[pi],"Hold %s: force it with the crowbar",P->pad>=0?"A":"E");
            if(P->useHeld){ P->useT+=STEP; promptProg[pi]=P->useT/(garage?4.0f:3.0f);
                if(++D->noiseT%30==0) makeNoise(doorCentre(D),260);
                if(promptProg[pi]>=1){ D->locked=false; D->target=1; P->useT=0; makeNoise(doorCentre(D),360); say("Forced open"); } }
            else P->useT=0;
            return; }
        if(D->key[0]) snprintf(prompt[pi],sizeof prompt[pi],"Locked: needs the %s key",D->key); else snprintf(prompt[pi],sizeof prompt[pi],"Locked");
        return; }
    snprintf(prompt[pi],sizeof prompt[pi],"%s: %s",P->pad>=0?"A":"E",D->target>0.5f?"close":"open");
    if(P->useNow){ D->target= D->target>0.5f?0:1; if(garage) makeNoise(doorCentre(D),300); }
}

static void doorTick(void){
    if(!ndoors&&!npicks) return;
    for(int i=0;i<2;i++){ prompt[i][0]=0; promptProg[i]=0; }
    // pickups
    for(int k=0;k<npicks;k++){ Pickup *K=&picks[k]; if(K->taken) continue;
        for(int i=0;i<2;i++){ Vector2 d={pl[i].p.x-K->p.x,pl[i].p.y-K->p.y}; if(d.x*d.x+d.y*d.y>14*14) continue;
            K->taken=true; char m[64]; if(getenv("DOORDBG")) printf("picked up %s at frame %d\n",K->item,frameNo);
            if(!strcmp(K->item,"crowbar")){ teamCrowbar=true; say("Picked up a crowbar"); }
            else { if(nTeamKeys<8) snprintf(teamKeys[nTeamKeys++],16,"%s",K->item); snprintf(m,sizeof m,"Picked up the %s key",K->item); say(m); }
            break; } }
    for(int n=0;n<ndoors;n++){ Door *D=&doors[n];
        float sp = D->kind==DK_ROLLER||D->kind==DK_UPOVER ? 1.0f/180 : 0.06f;
        // who is up against it?
        int pushP=-1; bool zPush=false; float zSide=0;
        for(int i=0;i<2;i++) if(inDoorway(D,pl[i].p,13)){ pushP=i; break; }
        for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead||!z->aware) continue; if(inDoorway(D,z->p,12)){ zPush=true; float a,c; doorLocal(D,z->p,&a,&c); zSide=c; break; } }
        switch(D->kind){
        case DK_SWING: {
            bool someone = pushP>=0||zPush;
            if(someone){
                float a,c; if(pushP>=0) doorLocal(D,pl[pushP].p,&a,&c); else c=zSide;
                if(D->open<0.05f) D->side= c<0? 1: -1;          // swing away from whoever pushed it
                D->target=1; D->clearT=0;
                if(pushP>=0 && D->open<0.05f){                 // shoved open by a player: knock back anything behind it
                    for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead) continue; float za,zc; doorLocal(D,z->p,&za,&zc);
                        if(za>-4&&za<D->len*TS+4&&zc*D->side>0&&zc*D->side<D->len*TS){ z->hit=40; if(D->axis==1) z->p.y+=D->side*8; else z->p.x+=D->side*8; } }
                    makeNoise(doorCentre(D),160); }
            }
            if(D->open>0.9f){ if(someone) D->clearT=0; else if(++D->clearT>180) D->target=0; }
            break; }
        case DK_USE:
            if(D->blocking && zPush && !D->broken){ if(--D->hp<=0){ D->broken=true; D->locked=false; D->target=1; D->side=zSide<0?1:-1; makeNoise(doorCentre(D),300); } else if(D->hp%60==0) makeNoise(doorCentre(D),200); }
            break;
        case DK_GLASS:
            if(!D->broken){ if(zPush && --D->hp<=0) breakGlass(D,doorCentre(D)); break; }
            // smashed: climb through by pushing against it
            for(int i=0;i<2;i++){ Player *P=&pl[i]; if(inDoorway(D,P->p,12)&&P->moving){ if(++P->climbT>40){ float a,c; doorLocal(D,P->p,&a,&c);
                        if(D->axis==1) P->p.y+= (c<0?1:-1)*(fabsf(c)+12); else P->p.x+= (c<0?1:-1)*(fabsf(c)+12); P->climbT=0; }
                    else promptProg[i]=P->climbT/40.0f, snprintf(prompt[i],sizeof prompt[i],"Climbing through"); } }
            for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead||!z->aware) continue; if(inDoorway(D,z->p,12)){ if(++z->climbT>90){ float a,c; doorLocal(D,z->p,&a,&c);
                        if(D->axis==1) z->p.y+= (c<0?1:-1)*(fabsf(c)+12); else z->p.x+= (c<0?1:-1)*(fabsf(c)+12); z->climbT=0;
                        if(getenv("DOORDBG")) printf("zombie %d climbed through window %d at frame %d\n",i,(int)(D-doors),frameNo); } } }
            break;
        }
        // use / A for players near enough (the CPU player just opens unlocked doors it walks into)
        for(int i=0;i<2;i++){ Player *P=&pl[i]; if(!inDoorway(D,P->p,26)) continue;
            if(P->ai){ if(D->kind==DK_USE&&!D->locked&&D->target<0.5f&&inDoorway(D,P->p,13)) D->target=1; continue; }
            tryUse(D,P,i); }
        if(D->open<D->target) D->open=fminf(D->target,D->open+sp); else if(D->open>D->target) D->open=fmaxf(D->target,D->open-sp*0.6f);
        doorSettle(D);
    }
    if(doorMsgT>0) doorMsgT-=STEP;
}

// ---- drawing (inside the lit props pass)
static void drawCellRect(int cell,Rectangle dst,Vector2 origin,float rot,Color tint){
    float sx=(cell%28)*36+2, sy=(cell/28)*36+2; DrawTexturePro(texTiles,(Rectangle){sx,sy,32,32},dst,origin,rot,tint); }
static void drawDoors(void){
    for(int n=0;n<ndoors;n++){ Door *D=&doors[n]; float L=D->len*TS; float base= D->axis==1?0:90;
        Vector2 h= D->axis==1? v2(D->x*TS, D->y*TS+TS*0.5f) : v2(D->x*TS+TS*0.5f, D->y*TS);   // hinge end
        switch(D->kind){
        case DK_SWING: case DK_USE:
            { float s= D->axis==1? D->side: -D->side;   // screen rotation that swings the leaf to that side
            if(D->broken&&D->kind==DK_USE){ drawCellRect(CELL_DOOR,(Rectangle){h.x,h.y,L*0.45f,3.5f},v2(0,1.75f),base+s*80,WHITE); break; }
            drawCellRect(CELL_DOOR,(Rectangle){h.x,h.y,L,3.5f},v2(0,1.75f),base+s*D->open*90,WHITE); break; }
        case DK_GLASS:
            drawCellRect(D->broken?CELL_GLASSB:CELL_GLASS,(Rectangle){h.x,h.y,L,3},v2(0,1.5f),base,WHITE); break;
        case DK_ROLLER: case DK_UPOVER: {
            if(D->open>=0.99f) break; float th=5*(1-D->open)+1;
            unsigned char a=(unsigned char)(255*(1-D->open*0.6f));
            drawCellRect(D->kind==DK_ROLLER?CELL_ROLLER:CELL_UPOVER,(Rectangle){h.x,h.y,L,th},v2(0,th*0.5f),base,(Color){255,255,255,a}); break; }
        }
    }
    for(int k=0;k<npicks;k++){ Pickup *K=&picks[k]; if(K->taken) continue;
        float bob=sinf(simT*4+k)*1.0f;
        drawCellRect(!strcmp(K->item,"crowbar")?CELL_CROWBAR:CELL_KEY,(Rectangle){K->p.x,K->p.y+bob,12,12},v2(6,6),!strcmp(K->item,"crowbar")?35:0,WHITE); }
}

// ---- HUD: prompts over the players' heads and pick-up messages
static void drawDoorHud(int sw,int sh){
    float sc=(float)sw/VW; int fs=sh/40; if(fs<12) fs=12;
    for(int i=0;i<2;i++){ if(!prompt[i][0]||pl[i].ai) continue;
        Vector2 s={(pl[i].p.x-cam.x)*sc,(pl[i].p.y-cam.y)*sc-fs*3.2f}; int w=MeasureText(prompt[i],fs);
        DrawRectangle((int)s.x-w/2-6,(int)s.y-4,w+12,fs+8,(Color){0,0,0,160});
        DrawText(prompt[i],(int)s.x-w/2,(int)s.y,fs,RAYWHITE);
        if(promptProg[i]>0){ DrawRectangle((int)s.x-w/2,(int)s.y+fs+6,w,4,(Color){60,60,60,200}); DrawRectangle((int)s.x-w/2,(int)s.y+fs+6,(int)(w*fminf(promptProg[i],1)),4,(Color){224,180,35,255}); } }
    if(doorMsgT>0){ int w=MeasureText(doorMsg,fs+4); DrawText(doorMsg,sw/2-w/2,sh-fs*6,fs+4,(Color){224,180,35,(unsigned char)(255*fminf(doorMsgT,1))}); }
}
