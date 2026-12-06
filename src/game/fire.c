// DEAD TIDE: fire (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ fire
#define MAXFIRE 48
typedef struct { Vector2 p; float life, maxLife, size; int kind, tx, ty, n; bool on; Vector2 poly[600]; } Fire;
enum { FK_CRATE, FK_FUEL };
static Fire fires[MAXFIRE]; static int nFiresActive;
typedef struct { int tx,ty; float t; bool on; } Fuse; static Fuse fuses[32];
static void doorTick(void); static void doorsReset(void); static bool tryVault(Player *P); static void lampGlass(Vector2 p); static void breakGlassAt(int tx,int ty,Vector2 at); static void doorsBlast(Vector2 p,float r);
static void aoMark(int tx,int ty);
static void rebuildAround(int tx,int ty){
    aoMark(tx,ty);
    buildSegments(); static Vector2 tmp[6000]; Vector2 c=tc(tx,ty);
    for(int i=0;i<nStatic;i++){ Light *L=&lights[i]; if(fabsf(L->p.x-c.x)>L->r+24||fabsf(L->p.y-c.y)>L->r+24) continue;
        int n=visPoly(L->p,L->r,4,tmp,6000); free(L->poly); L->poly=(Vector2*)malloc(sizeof(Vector2)*n); memcpy(L->poly,tmp,sizeof(Vector2)*n); L->npoly=n; }
    for(int i=0;i<MAXFIRE;i++) if(fires[i].on) fires[i].n=visPoly(fires[i].p,170,3,fires[i].poly,600);
    mapDirty=true;
}
static Fire *addFire(Vector2 p,int kind,float life,float size,int tx,int ty){
    for(int i=0;i<MAXFIRE;i++) if(!fires[i].on){ Fire *F=&fires[i]; F->on=true; F->p=p; F->kind=kind; F->life=F->maxLife=life; F->size=size; F->tx=tx; F->ty=ty;
        F->n=visPoly(p,170,3,F->poly,600); return F; }
    return NULL;
}
static bool crateBurning(int tx,int ty){ for(int i=0;i<MAXFIRE;i++) if(fires[i].on&&fires[i].kind==FK_CRATE&&fires[i].tx==tx&&fires[i].ty==ty) return true; return false; }
static void igniteCrate(int tx,int ty){ if(tileAt(tx,ty)!=T_CRATE||crateBurning(tx,ty)) return; sfxAt("fire_ignite",tc(tx,ty)); addFire(tc(tx,ty),FK_CRATE,frange(12,17),9,tx,ty); }
static void igniteZombie(Zombie *z){ if(z->dead||z->burn>0) return; z->burn=frange(3.5f,5.0f); z->aware=1; }
static void startFuse(int tx,int ty,float t){ for(int i=0;i<32;i++) if(fuses[i].on&&fuses[i].tx==tx&&fuses[i].ty==ty){ if(fuses[i].t>t) fuses[i].t=t; return; }
    for(int i=0;i<32;i++) if(!fuses[i].on){ fuses[i]=(Fuse){tx,ty,t,true}; return; } }
static float shake;
static void addFlash(Vector2 p,float r,Vector3 col,float inten,int life){
    for(int i=0;i<MAXFL;i++) if(flashes[i].life<=0){ Flash *f=&flashes[i]; f->p=p; f->r=r; f->col=col; f->inten=inten; f->life=f->maxLife=life; f->n=S.shadows?visPoly(p,r,3,f->poly,FLPOLY):0; return; }
}
static void explode(int tx,int ty){
    doorsBlast(tc(tx,ty),70); sfxAt("explosion",tc(tx,ty));
    if(levelMode){ Vector2 c=tc(tx,ty); bool changed=false;
        for(int i=0;i<nStatic;i++){ Light *L=&lights[i]; float dx=L->p.x-c.x, dy=L->p.y-c.y; if(!L->broke&&dx*dx+dy*dy<150*150&&clearLine(c,L->p)){ L->broke=20+(int)(rnd()%40); if(L->kind==LK_LAMP||L->kind==LK_NEON){ lampGlass(L->p); sfxAt("light_pop",L->p); } } }
        for(int j=-3;j<=3;j++) for(int i=-3;i<=3;i++){ int x=tx+i, y=ty+j, t=tileAt(x,y); if(i*i+j*j>9) continue;
            if(t==T_TABLE||t==T_COUNTER||t==T_BARREL||t==T_CAB){ tmap[y][x]=T_FLOOR; deco[y][x]=1; changed=true; } }
        if(changed) rebuildAround(tx,ty); }
    Vector2 p=tc(tx,ty); tmap[ty][tx]=T_FLOOR; mapDirty=true;
    addStamp(ST_SCORCH,p,frange(0,360),60,0,WHITE);
    addFlash(p,280,(Vector3){1.0f,0.7f,0.35f},2.6f,26); shake=fmaxf(shake,7);
    flameBurst(p,22,50,16);
    for(int i=0;i<26;i++){ float a=frange(-PI,PI); addFx(FX_SMOKE,v2(p.x+cosf(a)*frange(0,18),p.y+sinf(a)*frange(0,18)),v2(cosf(a)*frange(0.2f,0.9f),sinf(a)*frange(0.2f,0.9f)),frange(2.5f,4.5f),frange(18,30)); }
    for(int i=0;i<40;i++){ float a=frange(-PI,PI), s=frange(1,4); addFx(FX_EMBER,p,v2(cosf(a)*s,sinf(a)*s),frange(0.6f,1.6f),frange(1.5f,3)); }
    for(int k=0;k<4;k++) for(int t=0;t<8;t++){ float a=frange(-PI,PI), r=frange(8,36); Vector2 q={p.x+cosf(a)*r,p.y+sinf(a)*r};
        if(!solidPx(q.x,q.y)&&clearLine(p,q)){ addFire(q,FK_FUEL,frange(7,12),frange(4,6),-1,-1); break; } }
    for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead) continue; float dx=z->p.x-p.x, dy=z->p.y-p.y, d=sqrtf(dx*dx+dy*dy);
        if(d<50&&clearLine(p,z->p)){ splat(z->p,8); addStamp(ST_BURNTCORPSE,z->p,frange(0,360),1,z->var,WHITE); z->dead=90; }
        else if(d<95&&clearLine(p,z->p)){ igniteZombie(z); if(d>0.1f){ z->p.x+=dx/d*6; z->p.y+=dy/d*6; } z->aware=1; } }
    for(int j=-5;j<=5;j++) for(int i=-5;i<=5;i++){ int x=tx+i, y=ty+j; float d=sqrtf((float)(i*i+j*j))*TS;
        if(tileAt(x,y)==T_XBARREL && d<80) startFuse(x,y,frange(0.15f,0.4f));
        if(tileAt(x,y)==T_CRATE && d<60) igniteCrate(x,y); }
    for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead||z->aware) continue; float dx=z->p.x-p.x, dy=z->p.y-p.y; if(dx*dx+dy*dy<400*400) z->aware=1; }
}
static void hitBarrel(int tx,int ty){ sfxAt("barrel_hit",tc(tx,ty)); if(++xhits[ty][tx]>=2) startFuse(tx,ty,frange(1.0f,1.6f)); else flameBurst(tc(tx,ty),3,4,6); }

static void updateFire(void){
    nFiresActive=0;
    for(int i=0;i<32;i++) if(fuses[i].on){ Fuse *u=&fuses[i]; u->t-=STEP; Vector2 p=tc(u->tx,u->ty);
        if(frameNo%2==0) addFx(FX_FLAME,v2(p.x+frange(-3,3),p.y+frange(-3,3)),v2(frange(-0.6f,0.6f),frange(-0.6f,0.6f)),frange(0.2f,0.45f),frange(5,9));
        if(u->t<=0){ u->on=false; if(tileAt(u->tx,u->ty)==T_XBARREL) explode(u->tx,u->ty); } }
    for(int i=0;i<MAXFIRE;i++){ Fire *F=&fires[i]; if(!F->on) continue; nFiresActive++;
        F->life-=STEP; float k=clampf(F->life/F->maxLife*3,0,1), sz=F->size*(F->kind==FK_CRATE?1.0f:k);
        int rate = F->kind==FK_CRATE?2:1;
        for(int r=0;r<rate;r++) addFx(FX_FLAME,v2(F->p.x+frange(-sz*0.7f,sz*0.7f),F->p.y+frange(-sz*0.7f,sz*0.7f)),v2(frange(-0.15f,0.15f),frange(-0.15f,0.15f)),frange(0.35f,0.7f),frange(sz*0.8f,sz*1.4f));
        if(frameNo%7==i%7) addFx(FX_SMOKE,v2(F->p.x+frange(-4,4),F->p.y+frange(-4,4)),v2(frange(-0.2f,0.3f),frange(-0.3f,0.2f)),frange(2,3.5f),frange(10,16));
        if(frameNo%11==i%11) addFx(FX_EMBER,F->p,v2(frange(-1,1),frange(-1,1)),frange(0.8f,1.6f),frange(1,2));
        if(frameNo%15==i%15){
            for(int z=0;z<nz;z++){ Zombie *q=&zs[z]; if(q->dead) continue; float dx=q->p.x-F->p.x, dy=q->p.y-F->p.y; if(dx*dx+dy*dy<(sz+8)*(sz+8)) igniteZombie(q); }
            if(F->kind==FK_CRATE) for(int j=-1;j<=1;j++) for(int x=-1;x<=1;x++) if(rnd()%6==0) igniteCrate(F->tx+x,F->ty+j);
            int fx2=(int)(F->p.x/TS), fy=(int)(F->p.y/TS); for(int j=-1;j<=1;j++) for(int x=-1;x<=1;x++){ if(tileAt(fx2+x,fy+j)==T_XBARREL && rnd()%5==0) startFuse(fx2+x,fy+j,frange(0.6f,1.2f)); if(F->kind==FK_FUEL&&rnd()%8==0) igniteCrate(fx2+x,fy+j); }
        }
        if(F->life<=0){ F->on=false;
            if(F->kind==FK_CRATE&&tileAt(F->tx,F->ty)==T_CRATE){ tmap[F->ty][F->tx]=T_FLOOR; deco[F->ty][F->tx]=1; addStamp(ST_SCORCH,F->p,frange(0,360),34,0,WHITE); rebuildAround(F->tx,F->ty);
                for(int s=0;s<10;s++) addFx(FX_SMOKE,F->p,v2(frange(-0.4f,0.4f),frange(-0.4f,0.4f)),frange(2,4),frange(12,20)); }
            else addStamp(ST_SCORCH,F->p,frange(0,360),F->size*3.2f,0,WHITE); }
    }
}

// Reloading takes spare rounds (outside levels there's always enough).
static void startReload(Player *P){
    int w=P->weapon; if(W[w].ammo==AM_NONE||P->reload>0||P->mag[w]>=W[w].mag) return;
    if(!infiniteAmmo()&&P->spare[W[w].ammo]<=0) return;
    P->reload=RELOAD(w); P->healP=0; sfxAt("reload",P->p);
}
static void finishReload(Player *P){
    int w=P->weapon, need=W[w].mag-P->mag[w]; if(need<=0) return;
    if(!infiniteAmmo()){ int *sp=&P->spare[W[w].ammo]; if(need>*sp) need=*sp; *sp-=need; }
    P->mag[w]+=need;
}
static void fire(Player *P){
    int w=P->weapon;
    if(P->reload>0||P->meleeT>0||P->switchT>0) return;
    if(W[w].ammo==AM_NONE){ startMelee(P); return; }            // the knife: fire swings it
    if(P->mag[w]<=0){ if(!infiniteAmmo()&&P->spare[W[w].ammo]<=0){ sfxAt("dry_fire",P->p); P->cd=24; return; } startReload(P); return; }
    P->mag[w]--; P->shootT=6; if(P->mag[w]<=0) startReload(P);
    sfxAt(W[w].shot,P->p);
    Vector2 d={cosf(P->aim),sinf(P->aim)};
    Vector2 tip={P->p.x+d.x*TIPX[w]-d.y*TIPY[w],P->p.y+d.y*TIPX[w]+d.x*TIPY[w]};
    { Vector2 b; if(firstBlock(P->p,tip,&b)) tip=b; }   // barrel through a thin wall: the shot hits the wall
    int np=W[w].pellets<1?1:W[w].pellets;
    for(int pel=0;pel<np;pel++){
    float a=P->aim+frange(-W[w].spread,W[w].spread); d=v2(cosf(a),sinf(a));
    Vector2 hitp=tip; Zombie *hz=NULL; int bx=-1,by=-1;
    for(float t=0;t<W[w].range;t+=3){ Vector2 q={tip.x+d.x*t,tip.y+d.y*t}; hitp=q;
        int qx=(int)floorf(q.x/TS), qy=(int)floorf(q.y/TS);
        if(tileAt(qx,qy)==T_XBARREL){ bx=qx; by=qy; break; }
        if(tileAt(qx,qy)==T_GLASS && solidPx(q.x,q.y)) breakGlassAt(qx,qy,q);   // bullets go through and smash it
        if(occlPx(q.x,q.y)) break;
        int cx=(int)(q.x/TS), cy=(int)(q.y/TS); bool got=false;
        for(int j=-1;j<=1&&!got;j++) for(int i=-1;i<=1&&!got;i++){ int x=cx+i,y=cy+j; if(x<0||y<0||x>=MW||y>=MH) continue;
            for(int k=zhead[y*MW+x];k>=0;k=znext[k]){ Zombie *z=&zs[k]; if(z->dead) continue; Vector2 dd={z->p.x-q.x,z->p.y-q.y}; if(dd.x*dd.x+dd.y*dd.y<64){ hz=z; got=true; break; } } }
        if(got) break; }
    for(int i=0;i<MAXTR;i++) if(tracers[i].life<=0){ tracers[i].a=tip; tracers[i].b=hitp; tracers[i].life=3; break; }
    if(levelMode) for(int i=0;i<nStatic;i++){ Light *L=&lights[i]; if(L->broke||(L->kind!=LK_LAMP&&L->kind!=LK_NEON)) continue;   // shoot out the lights
        Vector2 ab={hitp.x-tip.x,hitp.y-tip.y}; float l2=ab.x*ab.x+ab.y*ab.y; if(l2<1) continue;
        float t=clampf(((L->p.x-tip.x)*ab.x+(L->p.y-tip.y)*ab.y)/l2,0,1); float ex=tip.x+ab.x*t-L->p.x, ey=tip.y+ab.y*t-L->p.y;
        if(ex*ex+ey*ey<16){ L->broke=40; lampGlass(L->p); sfxAt("light_pop",L->p); break; } }
    if(bx>=0) hitBarrel(bx,by);
    else if(hz){
        hz->hp-=W[w].dmg; hz->hit=4; hz->p.x+=d.x*T.knockback; hz->p.y+=d.y*T.knockback;
        for(int k=0,c=0;k<MAXP&&c<6;k++) if(parts[k].life<=0){ parts[k].p=hitp; float s=frange(0.5f,2.2f), aa=a+frange(-0.6f,0.6f); parts[k].v=v2(cosf(aa)*s,sinf(aa)*s); parts[k].life=(int)frange(6,16); c++; }
        if(hz->hp<=0.001f) killZombie(hz); else sfxAt("bullet_flesh",hz->p);
    } else if(pel<2){ addStamp(ST_HOLE,hitp,0,1,0,(Color){30,30,30,255}); sfxAt("bullet_wall",hitp); }
    }
    addFlash(tip,140,(Vector3){1.0f,0.8f,0.45f},1.2f,3);
    float nr=W[w].noise; for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead||z->aware) continue; float dx=z->p.x-P->p.x, dy=z->p.y-P->p.y; if(dx*dx+dy*dy<nr*nr) z->aware=1; }
    P->cd=ROF(w);
}

static int aiWaitT;
// Footsteps: the sound follows the floor (and crunches on broken glass).
static void footstep(Vector2 p){
    int tx=(int)(p.x/TS), ty=(int)(p.y/TS); if(tx<0||ty<0||tx>=MW||ty>=MH) return;
    static const char *SURF[]={"carpet","tile","wood","hard","tile","carpet","carpet","wood","tile","tile","hard","hard","hard","hard","hard","hard","hard","hard",
        "grass","hard","hard","hard","gravel","grass","grass","wood","carpet","tile","metal","tile","tile","hard","grass","grass"};
    int f=ftype[ty][tx]; char ev[24]; snprintf(ev,sizeof ev,"step_%s",f<(int)(sizeof SURF/sizeof SURF[0])?SURF[f]:"hard");
    sfxPlay(ev,&p,0.8f);
    for(int k=0;k<2;k++) if(ovl[k][ty][tx]==CELL_MARK+28){ sfxPlay("step_glass",&p,0.8f); break; }
}
static void resetActors(void){
    aiWaitT=0;
    rs=0x9E3779B9u; simT=0; frameNo=0;
    memset(fires,0,sizeof fires); memset(fuses,0,sizeof fuses); memset(fx,0,sizeof fx); memset(xhits,0,sizeof xhits); memset(deco,0,sizeof deco); shake=0;
    if(mapDirty){ memcpy(tmap,tmap0,sizeof tmap); buildSegments(); aoDirty=true; static Vector2 tmp[6000];
        for(int i=0;i<nStatic;i++){ Light *L=&lights[i]; int n=visPoly(L->p,L->r,4,tmp,6000); free(L->poly); L->poly=(Vector2*)malloc(sizeof(Vector2)*n); memcpy(L->poly,tmp,sizeof(Vector2)*n); L->npoly=n; }
        mapDirty=false; }
    memset(parts,0,sizeof parts); memset(tracers,0,sizeof tracers); for(int i=0;i<MAXFL;i++) flashes[i].life=0; nstamps=0;
    for(int i=0;i<nStatic;i++){ lights[i].timer=0; lights[i].on=true; lights[i].broke=0; }
    for(int cy=0;cy<DCY;cy++) for(int cx=0;cx<DCX;cx++) if(rtDec[cy][cx].id&&decUsed[cy][cx]){ BeginTextureMode(rtDec[cy][cx]); ClearBackground(BLANK); EndTextureMode(); decUsed[cy][cx]=false; }
    stampWait=0;
    int best=0; for(int i=1;i<nrooms;i++) if(rooms[i].w*rooms[i].h>rooms[best].w*rooms[best].h) best=i;
    Room *R=&rooms[best];
    if(levelMode) nz=lvZombies;
    doorsReset();
    lvExitT=0;
    for(int i=0;i<2;i++){ memset(&pl[i],0,sizeof(Player)); int bx=R->x+R->w/2+i*2-1, by=R->y+R->h/2; bool found=levelMode;
        if(levelMode) pl[i].p=lvStart[i];
        for(int rr=0;rr<12&&!found;rr++) for(int j=-rr;j<=rr&&!found;j++) for(int k=-rr;k<=rr&&!found;k++) if(tileAt(bx+k,by+j)==T_FLOOR && !(i==1&&bx+k==(int)(pl[0].p.x/TS)&&by+j==(int)(pl[0].p.y/TS))){ pl[i].p=tc(bx+k,by+j); found=true; }
        if(!found) pl[i].p=randomFloorFar(0);
        pl[i].torch=true; pl[i].pad=-1; pl[i].ai=true; pl[i].aimT=0; pl[i].target=-1; }
    for(int i=0;i<2;i++){ startLoadout(&pl[i],i); pl[i].hp=pl[i].maxHp=100; pl[i].selfRevives=(int)T.self_revives; }
    gameOverT=0; revFrame[0]=revFrame[1]=-10;
    pl[0].col=(Color){224,180,35,255}; pl[1].col=(Color){47,163,160,255};
    for(int i=0;i<MAXZ;i++) spawnZombie(&zs[i]);

    Vector2 s2[2]={pl[0].p,pl[1].p}; bfs(distP,s2,2);
    for(int i=0;i<MW*MH;i++) zhead[i]=-1;   // the zombie grid is empty until the first sim step
    // Everything the AI reads before its first refresh must be rebuilt here, or the previous stage leaks in.
    { Vector2 a=pl[0].p; bfs(distB,&a,1); bfs(distA,&a,1); }
    { Vector2 mid={(pl[0].p.x+pl[1].p.x)*0.5f,(pl[0].p.y+pl[1].p.y)*0.5f}; simCam.x=clampf(mid.x-VW/2,0,WORLD_W-VW); simCam.y=clampf(mid.y-VH/2,0,WORLD_H-VH); }
}

static Zombie *nearestVisibleZombie(Vector2 p,float range){
    Zombie *best=NULL; float bd=range*range;
    for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead) continue; float dx=z->p.x-p.x, dy=z->p.y-p.y, d2=dx*dx+dy*dy; if(d2<bd && clearLine(p,z->p)){ bd=d2; best=z; } }
    return best;
}

static void movePlayer(Player *P,Vector2 mv,float speed){
    float l=lenv(mv); if(l>1){ mv.x/=l; mv.y/=l; }
    float r=6; if(levelMode) unstick(&P->p,r);
    float nx=P->p.x+mv.x*speed, ny=P->p.y+mv.y*speed;
    if(boxFree(nx,P->p.y,r)) P->p.x=nx;
    if(boxFree(P->p.x,ny,r)) P->p.y=ny;
}

static float angDiff(float a,float b){ float d=fmodf(b-a+3*PI,2*PI)-PI; return d; }

// Button taps are caught every drawn frame and held for the next game step: at high frame rates some frames
// have no game step, and a tap on one of those would otherwise be lost.
static bool latchJump[2], latchTorch[2], latchReload[2], latchMelee[2]; static int latchCycle[2], latchSlot[2]={-1,-1};
static void latchInputs(void){
    for(int i=0;i<2;i++){ Player *P=&pl[i]; if(P->ai) continue;
        if(P->pad>=0){ int k=P->pad; if(PRESSED(k,b)) latchJump[i]=true; if(PRESSED(k,y)) latchTorch[i]=true;
            if(PRESSED(k,x)) latchReload[i]=true; if(PRESSED(k,lb)) latchMelee[i]=true;
            if(PRESSED(k,rb)||PRESSED(k,right)) latchCycle[i]=1; if(PRESSED(k,left)) latchCycle[i]=-1; }
        else if(i==0&&kbHuman){ if(IsKeyPressed(KEY_SPACE)) latchJump[i]=true; if(IsKeyPressed(KEY_F)) latchTorch[i]=true;
            if(IsKeyPressed(KEY_R)) latchReload[i]=true; if(IsKeyPressed(KEY_V)||IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) latchMelee[i]=true;
            if(IsKeyPressed(KEY_Q)) latchCycle[i]=1; float wh=GetMouseWheelMove(); if(wh>0.5f) latchCycle[i]=-1; else if(wh<-0.5f) latchCycle[i]=1;
            if(IsKeyPressed(KEY_ONE)) latchSlot[i]=SL_MELEE; if(IsKeyPressed(KEY_TWO)) latchSlot[i]=SL_SIDE; if(IsKeyPressed(KEY_THREE)) latchSlot[i]=SL_LONG; } }
}
static void updatePlayer(int idx,float scale,Vector2 mouseWorld){
    Player *P=&pl[idx]; if(P->cd>0) P->cd--;
    if(P->jumpCD>0) P->jumpCD--; if(P->switchT>0) P->switchT--; if(P->hurtT>0) P->hurtT--;
    meleeTick(P);
    if(P->out){ P->moving=false; P->useNow=false; return; }
    if(P->vaultT==1) sfxAt("land",P->p);
    if(P->vaultT>0){ P->vaultT--; float k=1-P->vaultT/(float)(P->vaultDur?P->vaultDur:22); k=k*k*(3-2*k);   // vaulting a window or jumping
        P->p=v2(P->vaultFrom.x+(P->vaultTo.x-P->vaultFrom.x)*k,P->vaultFrom.y+(P->vaultTo.y-P->vaultFrom.y)*k); P->moving=true;
        P->useNow=false; P->useHeld=true; return; }
    Vector2 mv={0,0}; bool wantFire=false; float aimTo=P->aim; bool aimSet=false; bool useDown=false, jumpNow=false;
    bool wantHeal=false, wantReload=false, wantMelee=false; int cycle=0, toSlot=-1;
    int pi=P->pad;
    if(!P->ai){
        if(pi>=0){ PadState *s=&padNow[pi];
            if(fabsf(s->lx)>0.2f||fabsf(s->ly)>0.2f) mv=v2(s->lx,s->ly);
            if(fabsf(s->rx)>0.25f||fabsf(s->ry)>0.25f){ aimTo=atan2f(s->ry,s->rx); aimSet=true; }   // right stick aims only; the trigger fires
            else if(lenv(mv)>0.2f){ aimTo=atan2f(mv.y,mv.x); aimSet=true; }
            if(s->rt>0.3f) wantFire=true;
            useDown=s->a; wantHeal=s->down;
        } else if(idx==0 && kbHuman){
            if(IsKeyDown(KEY_W)) mv.y-=1; if(IsKeyDown(KEY_S)) mv.y+=1; if(IsKeyDown(KEY_A)) mv.x-=1; if(IsKeyDown(KEY_D)) mv.x+=1;
            aimTo=atan2f(mouseWorld.y-P->p.y,mouseWorld.x-P->p.x); aimSet=true;
            if(IsMouseButtonDown(MOUSE_BUTTON_LEFT)) wantFire=true;

            useDown=IsKeyDown(KEY_E); wantHeal=IsKeyDown(KEY_H);
        }
        if(latchReload[idx]){ wantReload=true; latchReload[idx]=false; } if(latchMelee[idx]){ wantMelee=true; latchMelee[idx]=false; }
        if(latchCycle[idx]){ cycle=latchCycle[idx]; latchCycle[idx]=0; } if(latchSlot[idx]>=0){ toSlot=latchSlot[idx]; latchSlot[idx]=-1; }
        if(menuOpen){ mv=v2(0,0); wantFire=false; useDown=false; wantHeal=wantReload=wantMelee=false; cycle=0; toSlot=-1; }
        P->useNow = useDown && !P->useHeld; P->useHeld = useDown;
        if(latchTorch[idx]){ P->torch=!P->torch; latchTorch[idx]=false; sfxAt("torch_click",P->p); }
        if(latchJump[idx]){ jumpNow=true; latchJump[idx]=false; }

    } else {
        // AI: P1 roams between rooms, P2 follows P1. Both shoot what they can see.
        if(idx==0 || pl[0].ai==false || true){
            if(idx==0){
                if(replayMode && routeN>0){ if(P->target!=routeIdx){ P->target=routeIdx; aiTargets[0]=route[routeIdx]; Vector2 s=aiTargets[0]; bfs(distA,&s,1); } P->retarget=1000; }
                if(levelMode && (P->target<0||P->retarget<=0)){ P->target=0; aiTargets[0]= lvHasExit? v2(lvExit.x+lvExit.width/2,lvExit.y+lvExit.height/2) : randomFloorFar(0);
                    Vector2 s=aiTargets[0]; bfs(distA,&s,1); P->retarget=60*30; }
                if(P->target<0||P->retarget<=0){ int r=rnd()%nrooms; P->target=r; aiTargets[0]=tc(rooms[r].x+rooms[r].w/2,rooms[r].y+rooms[r].h/2);
                    Vector2 s=aiTargets[0]; bfs(distA,&s,1); P->retarget=60*14; }
                P->retarget--; Vector2 d; Vector2 dv={aiTargets[0].x-P->p.x,aiTargets[0].y-P->p.y};
                int pd=distB[(int)(pl[1].p.y/TS)][(int)(pl[1].p.x/TS)]; bool wait = pl[1].ai && pd!=65535 && pd>7;
                if(levelMode){ if(wait){ if(++aiWaitT>240) wait=false; if(aiWaitT>360) aiWaitT=0; } else aiWaitT=0; }   // levels: don't wait forever
                if(lenv(dv)<20){ if(replayMode&&routeN>0){ routeIdx=(routeIdx+1)%routeN; if(getenv("ROUTEDBG")) printf("route stop %d reached at frame %d\n",routeIdx,frameNo); } else P->retarget=0; } else if(wait){} else if(stepField(distA,P->p,&d)) mv=v2(d.x*0.8f,d.y*0.8f); else P->retarget=0;
            } else {
                if(frameNo%20==0){ Vector2 s=pl[0].p; bfs(distB,&s,1); }
                Vector2 dv={pl[0].p.x-P->p.x,pl[0].p.y-P->p.y}; Vector2 d;
                if(lenv(dv)>34 && stepField(distB,P->p,&d)) mv=v2(d.x*0.85f,d.y*0.85f);
            }
        }
        if(frameNo%6==idx*3){ Zombie *z=nearestVisibleZombie(P->p,210); P->aimT = z? atan2f(z->p.y-P->p.y,z->p.x-P->p.x) : (lenv(mv)>0.1f? atan2f(mv.y,mv.x):P->aim); P->fireHeld = z?1:0;
            // smart AI: shoot an explosive barrel when a crowd is standing next to it
            int px=(int)(P->p.x/TS), py=(int)(P->p.y/TS);
            for(int j=-11;j<=11;j++) for(int i=-11;i<=11;i++){ int x=px+i,y=py+j; if(tileAt(x,y)!=T_XBARREL) continue; Vector2 b=tc(x,y);
                float dd=lenv(v2(b.x-P->p.x,b.y-P->p.y)); if(dd<70||dd>200||!clearLine(P->p,b)) continue; int cnt=0;
                for(int k=0;k<nz;k++){ Zombie *q=&zs[k]; if(q->dead||!q->aware) continue; float dx=q->p.x-b.x, dy=q->p.y-b.y; if(dx*dx+dy*dy<48*48) cnt++; }
                if(cnt>=3){ P->aimT=atan2f(b.y-P->p.y,b.x-P->p.x); P->fireHeld=1; } } }
        aimTo=P->aimT; aimSet=true; if(P->fireHeld>0 && fabsf(angDiff(P->aim,aimTo))<0.12f) wantFire=true;
        if(damageOn()) aiCombat(idx,&mv,&useDown,&wantHeal,&wantMelee,&wantFire,&cycle);
    }
    bool busy=reviveTick(idx,useDown);
    if(busy){ P->useNow=false; P->useHeld=false; jumpNow=false; }
    healTick(P,wantHeal&&!busy);
    if(cycle&&!P->downed) cycleSlot(P,cycle); if(toSlot>=0&&!P->downed) switchSlot(P,toSlot);
    if(wantReload) startReload(P);
    if(wantMelee) startMelee(P);
    if(P->downed&&W[P->weapon].slot!=SL_SIDE) wantFire=false;   // on the floor: pistol only
    if(P->healP>0) wantFire=false;
    if(aimSet){ float d=angDiff(P->aim,aimTo); float mx=P->ai?0.12f:0.6f; P->aim+=clampf(d,-mx,mx); }
    if(menuOpen||P->downed) jumpNow=false;
        if(P->ai&&getenv("AUTOJUMP")&&frameNo%50==0) jumpNow=true;   // test hook
        if(jumpNow && P->jumpCD<=0 && P->vaultT==0 && tryVault(P)) jumpNow=false;   // next to a smashed window: vault instead
        if(jumpNow && P->jumpCD<=0 && lenv(mv)<=0.2f){ P->vaultFrom=P->vaultTo=P->p; P->vaultDur=P->vaultT=16; P->jumpCD=24; jumpNow=false; sfxPlay("jump",&P->p,0.6f); }   // standing still: hop on the spot
        if(jumpNow && P->jumpCD<=0){ Vector2 d=v2(mv.x/lenv(mv),mv.y/lenv(mv));   // moving: jump the way you're going
            // as far as it can go (up to 30) over floor and low stuff, landing somewhere clear; never through walls
            float best=0; Vector2 bd=d;
            static const float tryA[7]={0,0.25f,-0.25f,0.5f,-0.5f,0.8f,-0.8f};   // straight on first, then a little either side
            for(int k=0;k<7&&best<12;k++){ float ca=cosf(tryA[k]), sa=sinf(tryA[k]); Vector2 dd={d.x*ca-d.y*sa,d.x*sa+d.y*ca}; float got=0;
                for(float s=0;s<=30;s+=1.5f){ Vector2 q={P->p.x+dd.x*s,P->p.y+dd.y*s};
                    if(solidPx(q.x,q.y)&&!isLow(tileAt((int)floorf(q.x/TS),(int)floorf(q.y/TS)))) break;   // walls, doors, glass: can't go over
                    if(s>=6&&boxFree(q.x,q.y,6)) got=s; }
                if(got>best+4||(k==0&&got>0)){ best=got; bd=dd; } }
            d=bd;
            P->vaultFrom=P->p; P->vaultTo=v2(P->p.x+d.x*best,P->p.y+d.y*best); sfxAt("jump",P->p); P->vaultDur=P->vaultT=18; P->jumpCD=34; }
    if(P->ai&&levelMode){ if(lenv(mv)>0.3f){ float dx=P->p.x-P->aiPrev.x, dy=P->p.y-P->aiPrev.y; if(dx*dx+dy*dy<0.02f) P->stuckT++; else if(P->stuckT<40) P->stuckT=0; }
        P->aiPrev=P->p; if(P->stuckT>40){ float s=(P->stuckT/60)%2?1:-1; mv=v2(-mv.y*s+mv.x*0.3f,mv.x*s+mv.y*0.3f); if(++P->stuckT>100) P->stuckT=0; } }
    float spd=T.player_speed*scale*armourSpeed(P->armourKind)*(P->downed?T.downed_speed:1)*(P->healP>0?0.5f:1)*(P->meleeT>0?0.7f:1);
    Vector2 before=P->p; movePlayer(P,mv,spd);
    Vector2 dv={P->p.x-before.x,P->p.y-before.y}; float sp=lenv(dv); P->moving=sp>0.2f;
    if(P->moving){ float ta=atan2f(dv.y,dv.x); P->moveAng+=clampf(angDiff(P->moveAng,ta),-0.25f,0.25f);
        int before=(int)(P->feetT/5); P->feetT+=sp*0.09f; if((int)(P->feetT/5)!=before&&P->vaultT==0) footstep(P->p); } else P->moveAng=P->aim;
    P->animT+=P->moving?0.25f:0.15f; if(P->shootT>0) P->shootT--;
    if(P->reload>0){ if(--P->reload==0) finishReload(P); }
    else if(wantFire && P->cd<=0) fire(P);
}

static void updateZombies(void){
    for(int i=0;i<MW*MH;i++) zhead[i]=-1;
    for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead) continue; int x=(int)(z->p.x/TS), y=(int)(z->p.y/TS); if(x<0||y<0||x>=MW||y>=MH) continue; znext[i]=zhead[y*MW+x]; zhead[y*MW+x]=i; }
    nzActive=0;
    for(int i=0;i<nz;i++){ Zombie *z=&zs[i];
        if(z->dead){ if(levelMode){ if(z->dead>1) z->dead--; } else if(--z->dead==0) spawnZombie(z); continue; }   // levels: no respawns
        nzActive++; if(z->hit>0) z->hit--;
        if(z->burn>0){ z->burn-=STEP; if(frameNo%2==(i&1)) addFx(FX_FLAME,v2(z->p.x+frange(-5,5),z->p.y+frange(-5,5)),v2(frange(-0.3f,0.3f),frange(-0.3f,0.3f)),frange(0.25f,0.5f),frange(5,9));
            if(frameNo%9==i%9) addFx(FX_SMOKE,z->p,v2(frange(-0.2f,0.2f),frange(-0.2f,0.2f)),frange(1.2f,2.2f),frange(6,10));
            if(z->burn<=0){ addStamp(ST_BURNTCORPSE,z->p,z->ang*RAD2DEG,1,z->var,WHITE); addStamp(ST_SCORCH,z->p,frange(0,360),22,0,WHITE); z->dead=90; z->burn=0; continue; } }
        Vector2 dir; Player *np=&pl[0]; Vector2 d0={pl[0].p.x-z->p.x,pl[0].p.y-z->p.y}, d1={pl[1].p.x-z->p.x,pl[1].p.y-z->p.y};
        Vector2 dn=d0; if(!pl[1].out&&(pl[0].out||lenv(d1)<lenv(d0))){ np=&pl[1]; dn=d1; } float dl=lenv(dn);
        if(!z->aware){ if(dl<110 || (dl<300 && ((i+frameNo)%20==0) && clearLine(z->p,np->p))){ z->aware=1;
                static int lastAlert; if(frameNo-lastAlert>20||frameNo<lastAlert){ lastAlert=frameNo; sfxAt("zombie_alert",z->p); } } }
        else if(dl>650) z->aware=0;
        if(z->aware && dl<20){ int ev=(int)T.zombie_hit_every; if(ev<10) ev=10;
            if(z->attackT%ev==ev/2 && dl<22 && clearLine(z->p,np->p)) hurtPlayer(np,T.zombie_damage);   // the swing lands half way through
            if(z->attackT++%ev==0) sfxAt("zombie_attack",z->p); } else z->attackT=0;
        if(z->aware && dl<24){ dir=v2(dn.x/dl,dn.y/dl); }
        else if(z->aware && stepField(distP,z->p,&dir)){}
        else { if(rnd()%120==0) z->wander=frange(-PI,PI); dir=v2(cosf(z->wander)*0.35f,sinf(z->wander)*0.35f); }
        float sp=z->speed*(z->hit?T.hit_slow:1.0f)*(z->burn>0?T.burn_speed:1.0f);
        Vector2 v={dir.x*sp,dir.y*sp};
        int cx=(int)(z->p.x/TS), cy=(int)(z->p.y/TS);
        for(int j=-1;j<=1;j++) for(int k=-1;k<=1;k++){ int x=cx+k,y=cy+j; if(x<0||y<0||x>=MW||y>=MH) continue;
            for(int o=zhead[y*MW+x];o>=0;o=znext[o]){ if(o==i) continue; Zombie *w=&zs[o]; float dx=z->p.x-w->p.x, dy=z->p.y-w->p.y, d2=dx*dx+dy*dy;
                if(d2<196&&d2>0.001f){ float d=sqrtf(d2), f=(14.0f-d)*0.13f; v.x+=dx/d*f; v.y+=dy/d*f;
                    if(z->burn>0&&w->burn<=0&&d2<120&&rnd()%180==0) igniteZombie(w); } } }
        if(dl<15&&dl>0.01f){ v.x-=dn.x/dl*(15-dl)*0.3f; v.y-=dn.y/dl*(15-dl)*0.3f; }
        float r=5.5f; if(levelMode) unstick(&z->p,r);
        float nx=z->p.x+v.x, ny=z->p.y+v.y;
        if(boxFree(nx,z->p.y,r)) z->p.x=nx;
        if(boxFree(z->p.x,ny,r)) z->p.y=ny;
        if(lenv(dir)>0.1f){ float ta=atan2f(dir.y,dir.x); z->ang+=clampf(angDiff(z->ang,ta),-0.08f,0.08f); }
        z->anim+=sp*0.22f;
    }
}

static void simStep(Vector2 mouseWorld){
    simT+=STEP; frameNo++;
    if(frameNo%15==0){ Vector2 s[2]={pl[pl[0].out?1:0].p,pl[pl[1].out?0:1].p}; bfs(distP,s,2); }
    for(int i=0;i<2;i++) updatePlayer(i,1.0f,mouseWorld);
    gameOverCheck();
    if(getenv("LABDBG")&&frameNo%60==0) printf("f%d P1 %.0f,%.0f  P2 %.0f,%.0f d=%d\n",frameNo,pl[0].p.x,pl[0].p.y,pl[1].p.x,pl[1].p.y,(int)distB[(int)(pl[1].p.y/TS)][(int)(pl[1].p.x/TS)]);
    updateZombies();
    doorTick();
    if(frameNo%25==0&&nz>0){ Zombie *z=&zs[(frameNo*7919u)%(unsigned)nz];   /* no rnd(): sound must not change the game */        // now and then, one nearby zombie groans
        if(!z->dead&&(z->aware||frameNo%75==0)) sfxAt(z->aware?"zombie_groan":"zombie_idle",z->p); }
    if(frameNo%18==0) for(int i=0;i<MAXFIRE;i++){ int k=(i+frameNo)%MAXFIRE; if(fires[k].on){ sfxAt("fire_crackle",fires[k].p); break; } }
    for(int i=0;i<MAXP;i++) if(parts[i].life>0){ parts[i].p.x+=parts[i].v.x; parts[i].p.y+=parts[i].v.y; parts[i].v.x*=0.85f; parts[i].v.y*=0.85f;
        if(--parts[i].life==0 && !solidPx(parts[i].p.x,parts[i].p.y)){ unsigned char r=(unsigned char)frange(60,95); addStamp(ST_DROP,parts[i].p,0,frange(0.5f,1.2f),0,(Color){r,(unsigned char)(r/8),(unsigned char)(r/8),255}); } }
    for(int i=0;i<MAXTR;i++) if(tracers[i].life>0) tracers[i].life--;
    for(int i=0;i<MAXFL;i++) if(flashes[i].life>0) flashes[i].life--;
    if(replayMode && benchFire && (frameNo==180||frameNo==900)){ int n=0; int px=(int)(pl[0].p.x/TS), py=(int)(pl[0].p.y/TS);
        for(int r=1;r<16&&n<3;r++) for(int j=-r;j<=r&&n<3;j++) for(int i=-r;i<=r&&n<3;i++){ if(abs(i)!=r&&abs(j)!=r) continue; if(tileAt(px+i,py+j)==T_XBARREL){ startFuse(px+i,py+j,0.2f+n*0.5f); n++; } }
        int c=0; for(int r=1;r<16&&c<2;r++) for(int j=-r;j<=r&&c<2;j++) for(int i=-r;i<=r&&c<2;i++){ if(abs(i)!=r&&abs(j)!=r) continue; if(tileAt(px+i,py+j)==T_CRATE){ igniteCrate(px+i,py+j); c++; } } }
    updateFire(); updateFx(); shake*=0.88f;
    for(int i=0;i<nStatic;i++) if(lights[i].kind==LK_FIRE && frameNo%2==0 && simSees(lights[i].p,lights[i].r)) addFx(FX_FLAME,v2(lights[i].p.x+frange(-3,3),lights[i].p.y+frange(-3,3)),v2(frange(-0.1f,0.1f),frange(-0.1f,0.1f)),frange(0.3f,0.55f),frange(6,10));
    // static light flicker
    for(int i=0;i<nStatic;i++){ Light *L=&lights[i]; float t=simT+L->phase, f=1;
        switch(L->flick){
        case FL_BULB: L->timer-=STEP; if(L->timer<=0){ L->on=!L->on; L->timer = L->on? frange(0.3f,4.0f) : frange(0.04f,0.25f); } f=L->on?1.0f:0.08f; break;
        case FL_NEON: f=0.88f+0.12f*sinf(t*60); if(fmodf(t,7.3f)<0.12f) f*=0.2f; break;
        case FL_FIRE: f=0.72f+0.14f*sinf(t*9.1f)+0.09f*sinf(t*23.7f+1.3f)+0.06f*sinf(t*41.0f); break;
        case FL_SCREEN: f=0.85f+0.15f*sinf(t*5.0f)*sinf(t*1.7f); break; }
        if(L->broke){ if(L->broke>1){ L->broke--; f= rnd()%3==0? 1.3f: 0.04f;
                if(rnd()%4==0) addFx(FX_EMBER,L->p,v2(frange(-1.5f,1.5f),frange(-1.5f,1.5f)),frange(0.3f,0.8f),frange(0.8f,1.6f)); }   // sparks as it dies
            else f=0; }
        L->cur=L->inten*f; }
}
