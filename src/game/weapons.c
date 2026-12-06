// DEAD TIDE: weapons and inventory (part of the unity build, included by src/main.c)
// Weapon numbers live in weapons.txt next to the game (written on first run, reloads when saved, like tune.txt).
// The benchmark always uses the built-in values below, so editing weapons.txt never changes a benchmark run.
// The order matters: 0 rifle and 1 pistol are what the two players start with in the Light Lab and benchmark.
enum { W_RIFLE, W_PISTOL, W_SHOTGUN, W_KNIFE, NWEAP };
enum { AM_NONE, AM_PISTOL, AM_SHELLS, AM_RIFLE, NAMMO };
enum { SL_MELEE, SL_SIDE, SL_LONG, NSLOT };
typedef struct { char name[16]; int slot, ammo, mag, carry, delay, reload, pellets; float dmg, spread, range, noise, melee, mreach; char shot[24]; } Weapon;
static const Weapon WEAP_DEF[NWEAP]={
//   name       slot     ammo       mag carry delay reload pellets dmg   spread range noise melee reach  sound
    {"rifle",   SL_LONG, AM_RIFLE,   30, 120,  7,   96,    1,     1.0f, 0.035f,360, 260,  1.0f, 22,   "rifle_shot"},
    {"pistol",  SL_SIDE, AM_PISTOL,  12,  60, 13,   84,    1,     1.0f, 0.035f,360, 260,  0.5f, 20,   "pistol_shot"},
    {"shotgun", SL_LONG, AM_SHELLS,   6,  30, 42,  100,    7,     0.7f, 0.20f, 200, 340,  1.0f, 22,   "shotgun_shot"},
    {"knife",   SL_MELEE,AM_NONE,     0,   0, 22,    0,    0,     0.0f, 0.0f,    0,   0,  2.0f, 20,   "-"},
};
static Weapon W[NWEAP];
static const char *AMMO_NAME[NAMMO]={"","pistol ammo","shells","rifle ammo"};
static const char *ART_NAME[NWEAP]={"rifle","handgun","shotgun","knife"};
static const float TIPX[NWEAP]={20.5f,15.0f,20.0f,8.0f}, TIPY[NWEAP]={3.0f,3.5f,3.0f,3.0f};   // muzzle, from the body centre
#define MAG(w)    (W[w].mag)
#define ROF(w)    (W[w].delay)
#define RELOAD(w) (W[w].reload)

static const char *weapPath(void){ static char p[1024]; snprintf(p,sizeof p,"%sweapons.txt",GetApplicationDirectory()); return p; }
static long weapStamp=-1;
static void weapWriteDefaults(void){
    FILE *f=fopen(weapPath(),"w"); if(!f) return;
    fprintf(f,"# DEAD TIDE weapons. Save while the game runs and it reloads. Delete this file to get the defaults back.\n"
              "# mag = rounds per magazine, carry = most spare rounds you can hold, delay = ticks between shots (60 ticks = 1 s),\n"
              "# reload = ticks, pellets = bullets per shot, dmg = damage per bullet (a walker has 3 health, a runner 2),\n"
              "# spread = random aim error in radians, range = pixels (a tile is 16), noise = pixels zombies hear a shot from,\n"
              "# melee = damage of a melee hit with it (knife from behind on an unaware zombie always kills), reach = melee reach.\n"
              "# slot and ammo type are fixed in the code.\n\n"
              "%-8s %4s %5s %5s %6s %7s %6s %6s %6s %6s %6s\n","#name","mag","carry","delay","reload","pellets","dmg","spread","range","noise","melee");
    for(int i=0;i<NWEAP;i++){ const Weapon *w=&WEAP_DEF[i];
        fprintf(f,"%-8s %4d %5d %5d %6d %7d %6g %6g %6g %6g %6g\n",w->name,w->mag,w->carry,w->delay,w->reload,w->pellets,w->dmg,w->spread,w->range,w->noise,w->melee); }
    fclose(f);
}
static void weapLoad(void){
    memcpy(W,WEAP_DEF,sizeof W); FILE *f=fopen(weapPath(),"r"); if(!f) return; char line[256]; int n=0;
    while(fgets(line,sizeof line,f)){ if(line[0]=='#') continue; char nm[32]; Weapon t; float pel;
        if(sscanf(line,"%31s %d %d %d %d %f %f %f %f %f %f",nm,&t.mag,&t.carry,&t.delay,&t.reload,&pel,&t.dmg,&t.spread,&t.range,&t.noise,&t.melee)!=11) continue;
        for(int i=0;i<NWEAP;i++) if(!strcmp(nm,W[i].name)){ Weapon *w=&W[i]; w->mag=t.mag; w->carry=t.carry; w->delay=t.delay<1?1:t.delay; w->reload=t.reload<1?1:t.reload;
                w->pellets=(int)pel; w->dmg=t.dmg; w->spread=t.spread; w->range=t.range; w->noise=t.noise; w->melee=t.melee; n++; } }
    fclose(f); W[W_KNIFE].mag=0; W[W_KNIFE].pellets=0;
    printf("weapons.txt: %d weapons loaded\n",n);
}
static void weapInit(void){ memcpy(W,WEAP_DEF,sizeof W); if(!FileExists(weapPath())) weapWriteDefaults(); weapLoad(); weapStamp=GetFileModTime(weapPath()); }
static void weapTick(bool replay){
    static bool wasReplay=false; if(replay!=wasReplay){ wasReplay=replay; if(replay) memcpy(W,WEAP_DEF,sizeof W); else weapLoad(); }
    static int poll=0; if(!replay&&++poll>=30){ poll=0; long s=GetFileModTime(weapPath()); if(s!=weapStamp){ weapStamp=s; weapLoad(); } }
}

// ---- inventory: one weapon per slot (melee, sidearm, long gun), spare ammo per type, medkits, armour
static int curWeapon(const Player *P){ return P->inv[P->slot]; }
static bool hasWeapon(const Player *P,int w){ return P->inv[W[w].slot]==w; }
static int ammoCap(int am){ int c=0; for(int i=0;i<NWEAP;i++) if(W[i].ammo==am&&W[i].carry>c) c=W[i].carry; return c; }
static void giveAmmo(Player *P,int am,int n){ if(am<=0) return; P->spare[am]+=n; int c=ammoCap(am); if(P->spare[am]>c) P->spare[am]=c; }
// Switch to a slot that holds a weapon. dir +1/-1 cycles, or pass the slot with dir 0.
static void switchSlot(Player *P,int to){
    if(to<0||to>=NSLOT||P->inv[to]<0||to==P->slot) return;
    P->slot=to; P->weapon=P->inv[to]; P->reload=0; P->switchT=14; P->cd=P->cd>10?P->cd:10; sfxAt("weapon_switch",P->p);
}
static void cycleSlot(Player *P,int dir){ for(int k=1;k<=NSLOT;k++){ int s=((P->slot+dir*k)%NSLOT+NSLOT)%NSLOT; if(P->inv[s]>=0){ switchSlot(P,s); return; } } }
// Picking up a gun: it goes in its slot (swapping out what was there), with a full magazine; a second copy is just ammo.
static void giveWeapon(Player *P,int w){
    int s=W[w].slot; if(P->inv[s]==w){ giveAmmo(P,W[w].ammo,W[w].mag); return; }
    P->inv[s]=w; P->mag[w]=W[w].mag; switchSlot(P,s);
}
static void startLoadout(Player *P,int idx){
    for(int s=0;s<NSLOT;s++) P->inv[s]=-1; memset(P->mag,0,sizeof P->mag); memset(P->spare,0,sizeof P->spare);
    P->inv[SL_MELEE]=W_KNIFE;
    P->inv[W[idx].slot]=idx; P->mag[idx]=W[idx].mag; P->slot=W[idx].slot; P->weapon=idx;   // P1 rifle, P2 pistol, as always
    if(idx!=W_PISTOL){ P->inv[SL_SIDE]=W_PISTOL; P->mag[W_PISTOL]=W[W_PISTOL].mag; }
    giveAmmo(P,AM_PISTOL,24); giveAmmo(P,W[idx].ammo,W[idx].mag*2);
    P->medkits=1; P->armourKind=0; P->armour=0;
}
// Outside levels (Light Lab, benchmark, stress test) spare ammo never runs out.
static bool infiniteAmmo(void);
