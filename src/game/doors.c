// DEAD TIDE: doors (doors, windows, garage doors and pickups placed as objects in Tiled)
//
//   swing door   a real leaf on a hinge: walk into it and it swings away from you; it shoves zombies when you barge
//                it; it drifts shut when the doorway is clear and pushes whoever is in the way (unless they're
//                pinned against a wall, then it stops)
//   use door     same leaf, but only A / E moves it; can be locked (its key, or a crowbar held a few seconds);
//                zombies bash a shut one until it breaks
//   slide door   A / E slides it into the wall
//   auto door    glass shop doors that part in the middle when anyone comes near (zombies too); see-through;
//                bullets smash them, then it's an open gap
//   window       glass over a low sill: light and sight pass, people don't. A / E smashes it (or bullets, zombies,
//                explosions), then A / E vaults through; zombies climb in on their own
//   garage       roller shutter or up-and-over: A / E opens it slowly and noisily; locked like use doors
// While shut, a door's tiles are T_DOOR (or T_GLASS for windows, T_GARAGE) so they block light from the room lamps;
// once it moves they're T_FLOOR and the leaf itself does the blocking.

enum { DK_SWING, DK_USE, DK_GLASS, DK_ROLLER, DK_UPOVER, DK_SLIDE, DK_AUTO };
#define MAXDOOR 128
#define MAXPICK 128
#define LEAF_HALF 3.0f   /* same half-thickness as a shut door's footprint (TW0..TW1), so nobody ends up inside it */
typedef struct {
    int kind, x, y, len, axis;      // first tile, length in tiles, axis 1 across / 2 up-down
    bool locked0, locked, blocking, broken;
    char key[16];
    float ang, angVel, angTarget;   // swing/use doors: leaf angle, + swings toward the +across side
    float slide, open, target;      // slide/auto doors: 0 shut .. 1 open; garages use open/target
    int clearT, hp, noiseT, stableT;
    int oneway;                     // 0 both ways, +1 only swings toward +across, -1 only toward -across
} Door;
typedef struct { Vector2 p; char item[24]; bool taken; int rounds; } Pickup;   // rounds: a dropped gun's magazine (-1 full)
static Door doors[MAXDOOR]; static int ndoors;
static Pickup picks[MAXPICK]; static int npicks, npicks0;   // npicks0: placed in the level; the rest were dropped
static bool teamCrowbar; static char teamKeys[8][16]; static int nTeamKeys;
static char doorMsg[96]; static float doorMsgT;
static char prompt[2][64]; static float promptProg[2];
static unsigned char leafGrid[MH][MW];          // door number + 1 whose leaf can reach this tile
#define CELL_SHARDS (CELL_MARK+28)

static void makeNoise(Vector2 p,float r){
    for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead) continue; float dx=z->p.x-p.x, dy=z->p.y-p.y; if(dx*dx+dy*dy<r*r) z->aware=1; }
}
static void say(const char *m){ snprintf(doorMsg,sizeof doorMsg,"%s",m); doorMsgT=2.5f; }

// ---- geometry
static Vector2 dU(const Door *D){ return D->axis==1? v2(1,0):v2(0,1); }   // along the door line
static Vector2 dN(const Door *D){ return D->axis==1? v2(0,1):v2(1,0); }   // across it
static Vector2 doorHinge(const Door *D){ return D->axis==1? v2(D->x*TS, D->y*TS+TS*0.5f) : v2(D->x*TS+TS*0.5f, D->y*TS); }
static Vector2 doorCentre(const Door *D){ Vector2 h=doorHinge(D), u=dU(D); float L=D->len*TS*0.5f; return v2(h.x+u.x*L,h.y+u.y*L); }
static void doorLocal(const Door *D,Vector2 p,float *along,float *across){
    Vector2 h=doorHinge(D), u=dU(D), n=dN(D); Vector2 d={p.x-h.x,p.y-h.y}; *along=d.x*u.x+d.y*u.y; *across=d.x*n.x+d.y*n.y; }
static bool inDoorway(const Door *D,Vector2 p,float reach){ float a,c; doorLocal(D,p,&a,&c); return a>-2&&a<D->len*TS+2&&fabsf(c)<reach; }
static bool hasLeaf(const Door *D){ return D->kind==DK_SWING||D->kind==DK_USE||D->kind==DK_SLIDE||(D->kind==DK_AUTO&&!D->broken); }
// The leaf (or leaves) as segments. Returns how many (0-2).
static int doorLeaves(const Door *D,Vector2 *a,Vector2 *b){
    Vector2 h=doorHinge(D), u=dU(D), n=dN(D); float L=D->len*TS;
    if(D->kind==DK_SWING||D->kind==DK_USE){ float c=cosf(D->ang), s=sinf(D->ang);
        a[0]=h; b[0]=v2(h.x+L*(u.x*c+n.x*s), h.y+L*(u.y*c+n.y*s)); return 1; }
    if(D->kind==DK_SLIDE){ float s0=D->slide*L; if(s0>L-1) return 0; a[0]=v2(h.x+u.x*s0,h.y+u.y*s0); b[0]=v2(h.x+u.x*L,h.y+u.y*L); return 1; }
    if(D->kind==DK_AUTO&&!D->broken){ float hw=L*0.5f*(1-D->slide); if(hw<1) return 0;
        a[0]=h; b[0]=v2(h.x+u.x*hw,h.y+u.y*hw); a[1]=v2(h.x+u.x*(L-hw),h.y+u.y*(L-hw)); b[1]=v2(h.x+u.x*L,h.y+u.y*L); return 2; }
    return 0;
}
static float segDist(Vector2 p,Vector2 a,Vector2 b,Vector2 *closest){
    Vector2 ab={b.x-a.x,b.y-a.y}; float l2=ab.x*ab.x+ab.y*ab.y; float t= l2>0? ((p.x-a.x)*ab.x+(p.y-a.y)*ab.y)/l2 : 0; t=clampf(t,0,1);
    Vector2 c={a.x+ab.x*t,a.y+ab.y*t}; if(closest) *closest=c; return sqrtf((p.x-c.x)*(p.x-c.x)+(p.y-c.y)*(p.y-c.y)); }
// Rigid leaves block like walls (soft swing doors are pushed instead, in doorTick).
static bool leafAt(float x,float y){
    int tx=(int)floorf(x/TS), ty=(int)floorf(y/TS); if(tx<0||ty<0||tx>=MW||ty>=MH||!leafGrid[ty][tx]) return false;
    Door *D=&doors[leafGrid[ty][tx]-1]; if(D->kind==DK_SWING) return false;
    Vector2 a[2],b[2]; int n=doorLeaves(D,a,b);
    for(int k=0;k<n;k++) if(segDist(v2(x,y),a[k],b[k],NULL)<LEAF_HALF) return true;
    return false;
}

static void setBlocking(Door *D,bool b){
    if(D->blocking==b) return; D->blocking=b;
    if(getenv("DOORDBG")) printf("door %d (kind %d) %s at frame %d\n",(int)(D-doors),D->kind,b?"shut":"open",frameNo);
    { Vector2 c=doorCentre(D); switch(D->kind){ case DK_SWING: case DK_USE: sfxAt(b?"door_close":"door_open",c); break;
        case DK_SLIDE: case DK_AUTO: if(!b) sfxAt(D->kind==DK_AUTO?"door_auto":"door_slide",c); break; default: break; } }
    int t= !b?T_FLOOR: D->kind==DK_GLASS?T_GLASS: (D->kind==DK_ROLLER||D->kind==DK_UPOVER)?T_GARAGE: T_DOOR;
    for(int k=0;k<D->len;k++){ int x=D->x+(D->axis==1?k:0), y=D->y+(D->axis==2?k:0); tmap[y][x]=(unsigned char)t; }
    Vector2 c=doorCentre(D); rebuildAround((int)(c.x/TS),(int)(c.y/TS));
}
static bool teamHasKey(const char *k){ for(int i=0;i<nTeamKeys;i++) if(!strcmp(teamKeys[i],k)) return true; return false; }

static void addDoor(int kind,int x,int y,int len,int axis,bool locked,const char *key,int oneway){
    if(ndoors>=MAXDOOR||len<1) return; Door *D=&doors[ndoors]; memset(D,0,sizeof *D); D->oneway=oneway;
    D->kind=kind; D->x=x; D->y=y; D->len=len; D->axis=axis; D->locked0=locked; snprintf(D->key,sizeof D->key,"%s",key);
    for(int k=0;k<len;k++){ int tx=x+(axis==1?k:0), ty=y+(axis==2?k:0); if(tx<0||ty<0||tx>=MW||ty>=MH) continue;
        doorIdx[ty][tx]=(unsigned char)(ndoors+1); doorAxis[ty][tx]=(unsigned char)axis;
        doorSoft[ty][tx]= kind==DK_SWING; doorClear[ty][tx]= kind==DK_AUTO;
        tmap[ty][tx]= kind==DK_GLASS?T_GLASS: (kind==DK_ROLLER||kind==DK_UPOVER)?T_GARAGE: T_DOOR; }
    if(kind==DK_SWING||kind==DK_USE||kind==DK_SLIDE||kind==DK_AUTO){   // tiles the leaf can sweep
        for(int j=-len-1;j<=len+1;j++) for(int i=-len-1;i<=len+1;i++){ int tx=x+i, ty=y+j; if(tx>=0&&ty>=0&&tx<MW&&ty<MH&&!leafGrid[ty][tx]) leafGrid[ty][tx]=(unsigned char)(ndoors+1); } }
    ndoors++;
}
static Pickup *addDrop(Vector2 p,const char *item){ if(npicks>=MAXPICK) return NULL; Pickup *P=&picks[npicks++]; P->p=p; snprintf(P->item,sizeof P->item,"%.23s",item); P->taken=false; P->rounds=-1; return P; }
static void addPickup(Vector2 p,const char *item){ if(addDrop(p,item)) npicks0=npicks; }
// Gear pickups by name (anything else is a key): the icon is CELL_GEAR + this number.
static const char *GEAR[]={"medkit","ammo_pistol","shells","ammo_rifle","pistol","shotgun","rifle","knife","vest","riot_armour"};
#define NGEAR 10
static int gearKind(const char *it){ for(int i=0;i<NGEAR;i++) if(!strcmp(it,GEAR[i])) return i;
    if(!strcmp(it,"ammo_shells")) return 2; if(!strcmp(it,"riot")) return 9; return -1; }
static const int GEAR_WEAPON[NGEAR]={-1,-1,-1,-1,W_PISTOL,W_SHOTGUN,W_RIFLE,W_KNIFE,-1,-1};
static const char *WEAP_PICKUP[NWEAP]={"rifle","pistol","shotgun","knife"};
// Try to take gear. Ammo, medkits and armour are taken just by walking over them if you can use them;
// a gun that would replace the one you carry needs the use button (and you drop yours).
static bool takeGear(Pickup *K,int g,int pi){
    Player *P=&pl[pi]; char m[80];
    if(g==0){ if(P->medkits>=3) return false; P->medkits++; say("Picked up a medkit"); sfxAt("pickup_medkit",K->p); return true; }
    if(g<=3){ int am= g==1?AM_PISTOL: g==2?AM_SHELLS: AM_RIFLE; if(P->spare[am]>=ammoCap(am)) return false;
        giveAmmo(P,am, g==1?24: g==2?10: 30); snprintf(m,sizeof m,"Picked up %s",AMMO_NAME[am]); say(m); sfxAt("pickup_ammo",K->p); return true; }
    if(g>=8){ if(!giveArmour(P,g==8?1:2)) return false; snprintf(m,sizeof m,"Put on the %s",ARMOUR_NAME[P->armourKind]); say(m); sfxAt("pickup_armour",K->p); return true; }
    int w=GEAR_WEAPON[g], s=W[w].slot, rounds= K->rounds>=0? K->rounds : W[w].mag;
    if(P->inv[s]==w){ if(W[w].ammo==AM_NONE||P->spare[W[w].ammo]>=ammoCap(W[w].ammo)) return false;
        giveAmmo(P,W[w].ammo,rounds); snprintf(m,sizeof m,"Took the %s's ammo",W[w].name); say(m); sfxAt("pickup_ammo",K->p); return true; }
    if(P->inv[s]>=0){ if(P->ai) return false;
        snprintf(prompt[pi],sizeof prompt[pi],"%s: swap your %s for the %s",P->pad>=0?"A":"E",W[P->inv[s]].name,W[w].name);
        if(!P->useNow) return false; P->useNow=false;
        int old=P->inv[s]; Pickup *D=addDrop(P->p,WEAP_PICKUP[old]); if(D) D->rounds=P->mag[old]; }
    giveWeapon(P,w); P->mag[w]=rounds; snprintf(m,sizeof m,"Picked up the %s",W[w].name); say(m); sfxAt("pickup_weapon",K->p); return true;
}
static void doorsClear(void){ ndoors=npicks=npicks0=0; memset(doorIdx,0,sizeof doorIdx); memset(doorAxis,0,sizeof doorAxis); memset(doorSoft,0,sizeof doorSoft); memset(doorClear,0,sizeof doorClear); memset(leafGrid,0,sizeof leafGrid); }

// Back to how the level started (the tiles are restored from tmap0 by resetActors).
static void doorsReset(void){
    for(int i=0;i<ndoors;i++){ Door *D=&doors[i]; D->locked=D->locked0; D->blocking=true; D->broken=false;
        D->ang=D->angVel=D->angTarget=0; D->slide=D->open=D->target=0; D->clearT=D->noiseT=D->stableT=0;
        D->hp= D->kind==DK_GLASS?240: D->kind==DK_USE?900: D->kind==DK_AUTO?400: 0; }
    npicks=npicks0; for(int i=0;i<npicks;i++) picks[i].taken=false;
    teamCrowbar=false; nTeamKeys=0; doorMsgT=0;
    if(levelMode){ memcpy(ovl,ovl0,sizeof ovl); memcpy(ovlT,ovlT0,sizeof ovlT); }
}

static void shardsAt(int tx,int ty){   // a little broken glass on one tile
    if(tx<0||ty<0||tx>=MW||ty>=MH||tileAt(tx,ty)==T_WALL) return;
    int slot= ovl[1][ty][tx]? (ovl[0][ty][tx]?-1:0) : 1; if(slot<0) return;
    ovl[slot][ty][tx]=CELL_SHARDS; ovlT[slot][ty][tx]=(unsigned char)(rnd()%8); }
static void lampGlass(Vector2 p){ int tx=(int)(p.x/TS), ty=(int)(p.y/TS); shardsAt(tx,ty);
    for(int k=0;k<3;k++) shardsAt(tx+(int)(rnd()%3)-1,ty+(int)(rnd()%3)-1); }
static void scatterGlass(Door *D){   // broken glass on the floor, both sides
    for(int k=0;k<D->len;k++) for(int s=-1;s<=1;s+=2) for(int d=0;d<=2;d++){
        int tx=D->x+(D->axis==1?k:0)+(D->axis==2?s*d:0), ty=D->y+(D->axis==2?k:0)+(D->axis==1?s*d:0);
        if(tx<0||ty<0||tx>=MW||ty>=MH||tileAt(tx,ty)==T_WALL) continue; if(d==2&&rnd()%2) continue;
        int slot= ovl[1][ty][tx]? (ovl[0][ty][tx]?-1:0) : 1; if(slot<0) continue;
        ovl[slot][ty][tx]=CELL_SHARDS; ovlT[slot][ty][tx]=(unsigned char)(rnd()%8); }
}
static void breakGlass(Door *D,Vector2 at){
    if(D->broken) return;
    if(D->kind!=DK_GLASS&&D->kind!=DK_AUTO) return;
    D->broken=true; scatterGlass(D); sfxAt("glass_smash",doorCentre(D));
    if(getenv("DOORDBG")) printf("glass %d smashed at frame %d\n",(int)(D-doors),frameNo);
    if(D->kind==DK_AUTO){ D->blocking=false; setBlocking(D,false); D->blocking=false; }
    makeNoise(at,340);
}
static void breakGlassAt(int tx,int ty,Vector2 at){ if(tx<0||ty<0||tx>=MW||ty>=MH||!doorIdx[ty][tx]) return; breakGlass(&doors[doorIdx[ty][tx]-1],at); }
static void doorsBlast(Vector2 p,float r){
    for(int n=0;n<ndoors;n++){ Door *D=&doors[n]; Vector2 c=doorCentre(D); float dx=c.x-p.x, dy=c.y-p.y; if(dx*dx+dy*dy>r*r) continue;
        if(D->kind==DK_GLASS||D->kind==DK_AUTO) breakGlass(D,c);
        else if(D->kind==DK_USE){ D->broken=true; D->locked=false; D->angTarget= (dx*dN(D).x+dy*dN(D).y)>0?1.5f:-1.5f; }
        else if(D->kind==DK_SWING){ D->angVel+= (dx*dN(D).x+dy*dN(D).y)>0?0.35f:-0.35f; } }
}

// ---- moving things out of the way of a leaf. Returns false if they can't go (pinned against a wall).
static bool shove(Vector2 *p,float r,Vector2 a,Vector2 b,bool *hit){
    Vector2 c; float d=segDist(*p,a,b,&c); if(d>=r+LEAF_HALF) return true;
    *hit=true; Vector2 dir= d>0.01f? v2((p->x-c.x)/d,(p->y-c.y)/d) : v2(0,0); float m=r+LEAF_HALF-d+0.1f;
    Vector2 np={p->x+dir.x*m,p->y+dir.y*m};
    if(!boxFree(np.x,np.y,r*0.8f)) return false;
    *p=np; return true;
}

static void tryUse(Door *D,Player *P,int pi){
    const char *btn= P->pad>=0?"A":"E";
    if(D->kind==DK_GLASS){
        if(P->vaultT>0) return;
        if(D->broken) snprintf(prompt[pi],sizeof prompt[pi],"%s: vault through",P->pad>=0?"B":"Space");
        else { snprintf(prompt[pi],sizeof prompt[pi],"%s: smash the window",btn); if(P->useNow){ P->useNow=false; breakGlass(D,P->p); } }
        return; }
    if(D->kind==DK_AUTO) return;
    if(D->kind==DK_SWING){   // A slams an open swing door shut, or flings a shut one open away from you
        bool open=fabsf(D->ang)>0.3f; snprintf(prompt[pi],sizeof prompt[pi],"%s: %s",btn,open?"close":"open");
        if(P->useNow){ sfxAt(open?"door_slam":"door_open",doorCentre(D)); if(open) D->angVel=(D->ang>0?-1:1)*0.11f;
            else { float a,c; doorLocal(D,P->p,&a,&c); D->angVel=(D->oneway?D->oneway:(c<0?1:-1))*0.11f; } D->clearT=0; }
        return; }
    bool garage = D->kind==DK_ROLLER||D->kind==DK_UPOVER;
    if(D->locked){
        if(D->key[0]&&teamHasKey(D->key)){ snprintf(prompt[pi],sizeof prompt[pi],"%s: unlock (%s key)",btn,D->key);
            if(P->useNow){ D->locked=false; say("Unlocked"); sfxAt("door_unlock",P->p); } return; }
        if(teamCrowbar){
            snprintf(prompt[pi],sizeof prompt[pi],"Hold %s: force it with the crowbar",btn);
            if(P->useHeld){ P->useT+=STEP; promptProg[pi]=P->useT/(garage?4.0f:3.0f);
                if(++D->noiseT%30==0){ makeNoise(doorCentre(D),260); sfxAt("crowbar",doorCentre(D)); }
                if(promptProg[pi]>=1){ D->locked=false; P->useT=0; makeNoise(doorCentre(D),360); say("Forced open"); } }
            else P->useT=0;
            return; }
        if(D->key[0]) snprintf(prompt[pi],sizeof prompt[pi],"Locked: needs the %s key",D->key); else snprintf(prompt[pi],sizeof prompt[pi],"Locked");
        if(P->useNow) sfxAt("door_locked",doorCentre(D));
        return; }
    bool isOpen = D->kind==DK_USE? fabsf(D->angTarget)>0.5f : D->target>0.5f;
    snprintf(prompt[pi],sizeof prompt[pi],"%s: %s",btn,isOpen?"close":"open");
    if(!P->useNow) return;
    if(D->kind==DK_USE){ float a,c; doorLocal(D,P->p,&a,&c); D->angTarget= isOpen? 0 : D->oneway? D->oneway*1.5f : (c<0? 1.5f : -1.5f); }   // opens away from you (or its one way)
    else { D->target= isOpen?0:1; if(garage){ makeNoise(doorCentre(D),300); sfxAt(D->kind==DK_ROLLER?"garage_roll":"garage_upover",doorCentre(D)); } else sfxAt("door_slide",doorCentre(D)); }
}

// The jump button next to a smashed window vaults through it. Returns true if it did.
static bool tryVault(Player *P){
    for(int n=0;n<ndoors;n++){ Door *D=&doors[n]; if(D->kind!=DK_GLASS||!D->broken||!inDoorway(D,P->p,20)) continue;
        float a,c; doorLocal(D,P->p,&a,&c); Vector2 nn=dN(D); float dir= c<0? 1: -1;
        if(getenv("DOORDBG")) printf("vault from across %.1f at frame %d\n",c,frameNo);
        for(float to=12;to<=24;to+=2){ Vector2 q={P->p.x+nn.x*(dir*to-c),P->p.y+nn.y*(dir*to-c)};   // land clear of anything on the far side
            if(boxFree(q.x,q.y,6)){ P->vaultFrom=P->p; P->vaultTo=q; P->vaultDur=P->vaultT=22; makeNoise(P->p,120); sfxAt("vault",P->p); return true; } }
        return true; }   // a broken window but nowhere to land: don't jump into it either
    return false;
}
static void doorTick(void){
    if(!ndoors&&!npicks) return;
    for(int i=0;i<2;i++){ prompt[i][0]=0; promptProg[i]=0; }
    for(int k=0;k<npicks;k++){ Pickup *K=&picks[k]; if(K->taken) continue;
        int g=gearKind(K->item);
        for(int i=0;i<2;i++){ Vector2 d={pl[i].p.x-K->p.x,pl[i].p.y-K->p.y}; if(d.x*d.x+d.y*d.y>14*14||!standing(&pl[i])) continue;
            if(g>=0){ if(replayMode) continue; if(takeGear(K,g,i)){ K->taken=true; break; } continue; }   // the benchmark leaves gear alone
            K->taken=true; char m[64];
            if(!strcmp(K->item,"crowbar")){ teamCrowbar=true; say("Picked up a crowbar"); sfxAt("pickup_crowbar",K->p); }
            else { sfxAt("pickup_key",K->p); if(nTeamKeys<8) snprintf(teamKeys[nTeamKeys++],16,"%s",K->item); snprintf(m,sizeof m,"Picked up the %s key",K->item); say(m); }
            break; } }
    for(int n=0;n<ndoors;n++){ Door *D=&doors[n]; float L=D->len*TS;
        Vector2 hc=doorCentre(D); float reach=L+20;
        bool zPush=false; float zSide=0; int nearP=-1;
        for(int i=0;i<2;i++) if(inDoorway(D,pl[i].p,26)) nearP=i;
        // ---- leaves: swing doors are pushed around by whoever walks into them, everyone gets shoved out of a moving leaf
        if(D->kind==DK_SWING||D->kind==DK_USE){
            float before=D->ang;
            if(D->kind==DK_SWING){
                for(int e=-2;e<nz;e++){ Vector2 *p; Vector2 v; float r; bool isP=e<0;
                    if(isP){ Player *P=&pl[e+2]; p=&P->p; v=v2(P->p.x-P->pp.x,P->p.y-P->pp.y); r=6; }
                    else { Zombie *z=&zs[e]; if(z->dead) continue; p=&z->p; v=v2(z->p.x-z->pp.x,z->p.y-z->pp.y); r=5.5f; }
                    if(fabsf(p->x-hc.x)>reach||fabsf(p->y-hc.y)>reach) continue;
                    Vector2 a[2],b[2]; doorLeaves(D,a,b); Vector2 c; float d=segDist(*p,a[0],b[0],&c);
                    if(d>r+LEAF_HALF+1.5f) continue;
                    // which side of the leaf, and are they moving into it?
                    Vector2 ld={b[0].x-a[0].x,b[0].y-a[0].y}; float side=ld.x*(p->y-a[0].y)-ld.y*(p->x-a[0].x);
                    float lever=sqrtf((c.x-a[0].x)*(c.x-a[0].x)+(c.y-a[0].y)*(c.y-a[0].y))/L;
                    Vector2 toLeaf={c.x-p->x,c.y-p->y}; float into=v.x*toLeaf.x+v.y*toLeaf.y;
                    if(into>0.05f){ float push=(isP?0.05f:0.02f)*(0.4f+lever);
                        // positive angle turns the leaf toward +across; push it away from the side they're on
                        float sgn = D->axis==1? (side>0?-1:1) : (side>0?1:-1);
                        D->angVel+= sgn*push; D->clearT=0;
                        if(isP && fabsf(D->angVel)>0.06f){ makeNoise(hc,150); static int lastBang; if(frameNo-lastBang>20||frameNo<lastBang){ lastBang=frameNo; sfxAt("door_bang",hc); } } }
                    if(!isP) { zPush=true; zSide=side; } else D->clearT=0;
                }
                if(++D->clearT>150) D->angVel+= -D->ang*0.004f;          // drifts shut once nobody's touching it
                D->angVel*=0.88f;
            } else {   // use door: moves only toward its target
                float d=D->angTarget-D->ang; D->angVel= clampf(d*0.15f,-0.07f,0.07f);
            }
            D->ang+=D->angVel; if(D->ang>1.55f){ D->ang=1.55f; D->angVel=0; } if(D->ang<-1.55f){ D->ang=-1.55f; D->angVel=0; }
            if(D->oneway>0&&D->ang<0){ D->ang=0; D->angVel=0; } if(D->oneway<0&&D->ang>0){ D->ang=0; D->angVel=0; }   // one-way: stops at the frame
            // shove anyone the leaf moves into (swing doors: anyone overlapping it at all); if someone's pinned, the leaf stops
            if(D->kind==DK_SWING||fabsf(D->ang-before)>0.0001f){
                Vector2 a[2],b[2]; doorLeaves(D,a,b); bool stuck=false;
                for(int e=-2;e<nz&&!stuck;e++){ Vector2 *p; float r; bool hit=false;
                    if(e<0){ p=&pl[e+2].p; r=6; } else { if(zs[e].dead) continue; p=&zs[e].p; r=5.5f; }
                    if(fabsf(p->x-hc.x)>reach||fabsf(p->y-hc.y)>reach) continue;
                    if(!shove(p,r,a[0],b[0],&hit)) stuck=true;
                    else if(hit&&e>=0&&fabsf(D->angVel)>0.05f) zs[e].hit=30; }        // a barged door staggers zombies
                if(stuck){ D->ang=before; D->angVel=0; if(D->kind==DK_USE) D->angTarget=before; } }
            // zombies bash shut use doors
            if(D->kind==DK_USE && fabsf(D->ang)<0.05f){
                for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead||!z->aware) continue; if(inDoorway(D,z->p,12)){ zPush=true; zSide=0; break; } }
                if(zPush && !D->broken){ if(--D->hp<=0){ D->broken=true; sfxAt("door_break",hc); D->locked=false; float a,c; doorLocal(D,zs[0].p,&a,&c); D->angTarget=1.5f; makeNoise(hc,300); }
                    else if(D->hp%60==0){ makeNoise(hc,200); sfxAt("door_bash",hc); } } }
            // shut (and still) blocks the room lamps' light; moving or open, the leaf does the blocking
            bool shut=fabsf(D->ang)<0.06f&&fabsf(D->angVel)<0.01f;
            if(shut==D->blocking) D->stableT=0; else if(++D->stableT>12){ setBlocking(D,shut); D->stableT=0; }
        }
        else if(D->kind==DK_SLIDE||D->kind==DK_AUTO){
            if(D->kind==DK_AUTO&&!D->broken){ bool near=false;
                for(int i=0;i<2;i++) if(inDoorway(D,pl[i].p,30)) near=true;
                for(int i=0;i<nz&&!near;i++) if(!zs[i].dead&&zs[i].aware&&inDoorway(D,zs[i].p,26)) near=true;
                if(D->locked) near=false;
                if(near){ D->target=1; D->clearT=0; } else if(++D->clearT>50) D->target=0;
                for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead||!z->aware) continue; if(D->locked&&inDoorway(D,z->p,12)&&--D->hp<=0) breakGlass(D,hc); } }
            float before=D->slide;
            if(D->slide<D->target) D->slide=fminf(D->target,D->slide+0.04f); else if(D->slide>D->target) D->slide=fmaxf(D->target,D->slide-0.03f);
            if(D->slide<before){ // closing: stop and reopen if anyone's in the way
                Vector2 a[2],b[2]; int nl=doorLeaves(D,a,b); bool blocked=false;
                for(int e=-2;e<nz&&!blocked;e++){ Vector2 p; float r; if(e<0){ p=pl[e+2].p; r=6; } else { if(zs[e].dead) continue; p=zs[e].p; r=5.5f; }
                    if(fabsf(p.x-hc.x)>reach||fabsf(p.y-hc.y)>reach) continue;
                    for(int k=0;k<nl;k++) if(segDist(p,a[k],b[k],NULL)<r+LEAF_HALF) blocked=true; }
                if(blocked){ D->slide=before; D->target=1; } }
            if(!D->broken) { bool shut=D->slide<0.02f; if(shut!=D->blocking) setBlocking(D,shut); }
        }
        else if(D->kind==DK_GLASS){
            if(!D->broken){ for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead||!z->aware) continue; if(inDoorway(D,z->p,12)){ if(--D->hp<=0) breakGlass(D,hc); break; } } }
            else for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead||!z->aware) continue;
                if(inDoorway(D,z->p,12)){ if(++z->climbT>90){ float a,c; doorLocal(D,z->p,&a,&c); Vector2 nn=dN(D); float to=(c<0?12:-12)-c;
                        z->p.x+=nn.x*to; z->p.y+=nn.y*to; z->climbT=0;
                        if(getenv("DOORDBG")) printf("zombie %d climbed through window %d at frame %d\n",i,n,frameNo); } } }
        }
        else { // garages
            if(D->open<D->target) D->open=fminf(D->target,D->open+1.0f/180); else if(D->open>D->target) D->open=fmaxf(D->target,D->open-1.0f/240);
            bool shut=D->open<0.85f; if(shut&&!D->blocking){ bool occ=false; for(int i=0;i<2;i++) if(inDoorway(D,pl[i].p,9)) occ=true; for(int i=0;i<nz;i++) if(!zs[i].dead&&inDoorway(D,zs[i].p,9)) occ=true; if(occ){ D->target=1; shut=false; } }
            if(shut!=D->blocking) setBlocking(D,shut);
        }
        // use / A: the nearest door to each player (the CPU player just opens unlocked doors it walks into)
        for(int i=0;i<2;i++){ Player *P=&pl[i];
            bool nearLeaf=false; if(hasLeaf(D)){ Vector2 la[2],lb[2]; int nl=doorLeaves(D,la,lb); for(int k=0;k<nl;k++) if(segDist(P->p,la[k],lb[k],NULL)<20) nearLeaf=true; }
            if(i!=nearP&&!inDoorway(D,P->p,26)&&!nearLeaf) continue;
            if(P->ai&&getenv("AUTOUSE")&&i==0){ if(frameNo%40==0){ P->useNow=true; if(D->kind==DK_GLASS&&D->broken) tryVault(P); } if(!prompt[i][0]) tryUse(D,P,i); continue; }   // test hook
            if(P->ai&&D->kind==DK_GLASS){ if(inDoorway(D,P->p,14)&&P->vaultT==0&&frameNo%20==0){ if(D->broken) tryVault(P); else breakGlass(D,P->p); } continue; }
            if(P->ai&&D->kind==DK_SWING){ if(inDoorway(D,P->p,18)&&fabsf(D->ang)<1.3f){ float a,c; doorLocal(D,P->p,&a,&c); float dir=c<0?1:-1;
                    if(!D->oneway||dir==D->oneway) D->angVel+=dir*0.03f; } continue; }
            if(P->ai){ if(!D->locked&&inDoorway(D,P->p,14)){ if(D->kind==DK_USE&&fabsf(D->angTarget)<0.5f){ float a,c; doorLocal(D,P->p,&a,&c); D->angTarget=c<0?1.5f:-1.5f; }
                    if(D->kind==DK_SLIDE) D->target=1; } continue; }
            if(prompt[i][0]) continue;   // already talking about a nearer door this frame
            tryUse(D,P,i); }
        (void)zSide;
    }
    for(int i=0;i<2;i++){ pl[i].pp=pl[i].p; pl[i].useNow=false; }
    for(int i=0;i<nz;i++) zs[i].pp=zs[i].p;
    if(doorMsgT>0) doorMsgT-=STEP;
}

// ---- drawing (inside the lit props pass)
static void drawCellRect(int cell,Rectangle dst,Vector2 origin,float rot,Color tint){
    float sx=(cell%28)*36+2, sy=(cell/28)*36+2; DrawTexturePro(texTiles,(Rectangle){sx,sy,32,32},dst,origin,rot,tint); }
static void drawSegCell(int cell,Vector2 a,Vector2 b,float th){
    float dx=b.x-a.x, dy=b.y-a.y, l=sqrtf(dx*dx+dy*dy); if(l<0.5f) return;
    drawCellRect(cell,(Rectangle){a.x,a.y,l,th},v2(0,th*0.5f),atan2f(dy,dx)*RAD2DEG,WHITE); }
static void drawDoors(void){
    for(int n=0;n<ndoors;n++){ Door *D=&doors[n]; float L=D->len*TS; Vector2 h=doorHinge(D), u=dU(D);
        Vector2 e={h.x+u.x*L,h.y+u.y*L};
        Vector2 a[2],b[2]; int nl;
        switch(D->kind){
        case DK_SWING: case DK_USE: case DK_SLIDE:
            nl=doorLeaves(D,a,b); for(int k=0;k<nl;k++) drawSegCell(CELL_DOOR,a[k],b[k],3.5f);
            if(D->kind==DK_USE&&D->locked) drawCellRect(CELL_KEY,(Rectangle){(h.x+e.x)*0.5f,(h.y+e.y)*0.5f,5,5},v2(2.5f,2.5f),0,WHITE);
            break;
        case DK_AUTO:
            drawSegCell(CELL_FRAME,h,v2(h.x+u.x*2,h.y+u.y*2),6); drawSegCell(CELL_FRAME,v2(e.x-u.x*2,e.y-u.y*2),e,6);   // frame posts
            nl=doorLeaves(D,a,b); for(int k=0;k<nl;k++){ drawSegCell(CELL_FRAME,a[k],b[k],3.6f); drawSegCell(CELL_GLASS,a[k],b[k],2.4f); }
            break;
        case DK_GLASS:
            drawSegCell(CELL_WALL,h,e,6);                                    // the wall under the window
            drawSegCell(CELL_FRAME,h,e,4.2f);                                // white sill and frame
            drawSegCell(D->broken?CELL_GLASSB:CELL_GLASS,v2(h.x+u.x*2,h.y+u.y*2),v2(e.x-u.x*2,e.y-u.y*2),2.6f);
            drawSegCell(CELL_FRAME,h,v2(h.x+u.x*2,h.y+u.y*2),6.5f); drawSegCell(CELL_FRAME,v2(e.x-u.x*2,e.y-u.y*2),e,6.5f);   // frame posts
            for(int k=1;k<D->len;k++){ Vector2 m={h.x+u.x*k*TS,h.y+u.y*k*TS}; drawSegCell(CELL_FRAME,v2(m.x-u.x,m.y-u.y),v2(m.x+u.x,m.y+u.y),5); }   // mullions
            break;
        case DK_ROLLER: case DK_UPOVER: {
            if(D->open>=0.99f) break; float th=5*(1-D->open)+1;
            drawSegCell(D->kind==DK_ROLLER?CELL_ROLLER:CELL_UPOVER,h,e,th); break; }
        }
    }
    for(int k=0;k<npicks;k++){ Pickup *K=&picks[k]; if(K->taken) continue;
        float bob=sinf(simT*4+k)*1.0f;
        int g=gearKind(K->item);
        if(g>=0) drawCellRect(CELL_GEAR+g,(Rectangle){K->p.x,K->p.y+bob,12,12},v2(6,6),0,WHITE);
        else drawCellRect(!strcmp(K->item,"crowbar")?CELL_CROWBAR:CELL_KEY,(Rectangle){K->p.x,K->p.y+bob,12,12},v2(6,6),!strcmp(K->item,"crowbar")?35:0,WHITE); }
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
