// DEAD TIDE: entities (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ entities
typedef struct { Vector2 p; float ang, speed, anim, hp; int var, hit, dead, runner; float wander; int aware; float burn; int attackT, climbT; Vector2 pp; } Zombie;
static Zombie zs[MAXZ]; static int nz=300, nzActive;
typedef struct { Vector2 p, vel; float aim, aimT; int cd, pad; bool ai, torch, human; Color col; int target; int retarget; float fireHeld; int weapon, ammo, reload, shootT; float animT, feetT, moveAng; bool moving; Vector2 aimPt; bool aimBarrel; float hp, maxHp;  bool useNow, useHeld; float useT; int climbT, vaultT, vaultDur, jumpCD, stuckT; Vector2 pp, vaultFrom, vaultTo, aiPrev;
    // inventory and health (weapons.c, combat.c)
    int inv[3], slot, mag[4], spare[4], medkits, armourKind; float armour;
    bool downed, out; float bleed, reviveP, healP; int selfRevives, meleeT, meleeCD, hurtT, switchT, meleeHit; } Player;
static Player pl[2];
typedef struct { Vector2 p,v; int life; } Part; static Part parts[MAXP]; static int nparts;
typedef struct { int kind; Vector2 p; float rot, size; int var; Color c; } Stamp; static Stamp stamps[MAXSTAMP]; static int nstamps;
typedef struct { Vector2 a,b; int life; } Tracer; static Tracer tracers[MAXTR];
typedef struct { Vector2 p; int life, maxLife; float r, inten; Vector3 col; int n; Vector2 poly[FLPOLY]; } Flash; static Flash flashes[MAXFL];
static int zhead[MW*MH], znext[MAXZ];

static void addStamp(int kind,Vector2 p,float rot,float size,int var,Color c){ if(nstamps<MAXSTAMP){ Stamp s={kind,p,rot,size,var,c}; stamps[nstamps++]=s; } }

static bool clearLine(Vector2 a,Vector2 b){
    Vector2 d={b.x-a.x,b.y-a.y}; float l=lenv(d); int n=(int)(l/4)+1;
    for(int i=1;i<n;i++){ float t=(float)i/n; if(occlPx(a.x+d.x*t,a.y+d.y*t)) return false; }
    return true;
}
static Vector2 randomFloorFar(float minD){
    for(int t=0;t<400;t++){ int x=1+rnd()%(MW-2), y=1+rnd()%(MH-2); if(tmap[y][x]!=T_FLOOR) continue;
        Vector2 p=tc(x,y); bool ok=true; for(int i=0;i<2;i++){ Vector2 d={p.x-pl[i].p.x,p.y-pl[i].p.y}; if(lenv(d)<minD) ok=false; }
        if(ok) return p; }
    return tc(MW/2,MH/2);
}
static void spawnZombie(Zombie *z){
    memset(z,0,sizeof *z);   // clears burn/attack state too, or a burning zombie would carry into the next stage
    if(!(levelMode && levelZombieSpot((int)(z-zs),&z->p))) z->p=randomFloorFar(320);
    z->ang=frange(-PI,PI); z->runner = rnd()%(unsigned)(T.runner_one_in<1?1:T.runner_one_in)==0;
    z->speed = z->runner? frange(T.runner_speed_min,T.runner_speed_max) : frange(T.zombie_speed_min,T.zombie_speed_max);
    z->hp = z->runner?(int)T.runner_hp:(int)T.zombie_hp; z->var=rnd()%4; z->hit=0; z->dead=0; z->anim=frange(0,4); z->wander=frange(-PI,PI); z->aware=0;
}
