// DEAD TIDE: tune (live tuning from tune.txt, part of the unity build, included by src/main.c)
//
// Gameplay numbers live in the list below. On first run the game writes tune.txt next to the
// program with every value in it. Edit and save that file while the game is running and the
// new values apply within half a second. Delete tune.txt to get the defaults back.
// The benchmark and stress test always use the defaults, so their numbers stay comparable.
//
// To make a new number tunable: add one X(...) line here, then use T.name in the code.

#define TUNE_LIST(X) \
    X(player_speed,      1.25f, "walk speed, pixels per tick") \
    X(zombie_speed_min,  0.30f, "slowest walker") \
    X(zombie_speed_max,  0.55f, "fastest walker") \
    X(runner_speed_min,  0.95f, "slowest runner") \
    X(runner_speed_max,  1.15f, "fastest runner") \
    X(runner_one_in,     10,    "1 in this many zombies is a runner") \
    X(zombie_hp,         3,     "hits to kill a walker") \
    X(runner_hp,         2,     "hits to kill a runner") \
    X(hit_slow,          0.30f, "speed multiplier while a zombie is reeling from a hit") \
    X(burn_speed,        1.60f, "speed multiplier while a zombie is on fire") \
    X(knockback,         2,     "pixels a bullet pushes a zombie back") \
    X(rifle_mag,         30,    "rifle magazine size") \
    X(rifle_fire_delay,  7,     "ticks between rifle shots (60 ticks = 1 second)") \
    X(rifle_reload,      96,    "rifle reload time, ticks") \
    X(pistol_mag,        12,    "pistol magazine size") \
    X(pistol_fire_delay, 13,    "ticks between pistol shots") \
    X(pistol_reload,     84,    "pistol reload time, ticks") \
    X(wall_outline,      1.0f,  "dark outline round walls, game units wide (0 = off)") \
    X(wall_outline_dark, 0.9f,  "how dark the wall outline is, 0 to 1") \
    X(wall_rim,          0.1f,  "thin light edge just inside the outline, 0 (off) to 1") \
    X(wall_glow,         0.0f,  "light walls give off themselves (0 = lit like floors)") \
    X(wall_seen,         0.5f,  "how visible walls are outside line of sight, 0 to 1")

typedef struct {
#define X(n,d,h) float n;
    TUNE_LIST(X)
#undef X
} Tune;

static const Tune TUNE_DEF = {
#define X(n,d,h) (float)(d),
    TUNE_LIST(X)
#undef X
};
static Tune T, tuneFile;          // T is what the game reads; tuneFile is what tune.txt says
static long tuneStamp = -1;       // file time of the last load
static float tuneToastT = 0; static char tuneToast[96];

static const char *tunePath(void){ static char p[1024]; snprintf(p,sizeof p,"%stune.txt",GetApplicationDirectory()); return p; }

static void tuneWriteDefaults(void){
    FILE *f=fopen(tunePath(),"w"); if(!f) return;
    fprintf(f,"# DEAD TIDE live tuning. Save this file while the game runs and changes apply straight away.\n");
    fprintf(f,"# Delete this file to get the defaults back. Benchmark and stress test ignore it.\n\n");
#define X(n,d,h) fprintf(f,"%-18s = %g\t# %s\n",#n,(double)(float)(d),h);
    TUNE_LIST(X)
#undef X
    fclose(f);
}

static void tuneLoad(void){
    FILE *f=fopen(tunePath(),"r"); if(!f) return;
    Tune t=TUNE_DEF; char line[256]; int n=0, bad=0;
    while(fgets(line,sizeof line,f)){
        char *h=strchr(line,'#'); if(h) *h=0;
        char key[64]; float v;
        if(sscanf(line," %63[a-z_0-9] = %f",key,&v)!=2){ if(strspn(line," \t\r\n")!=strlen(line)) bad++; continue; }
        int hit=0;
#define X(nm,d,hh) if(!strcmp(key,#nm)){ t.nm=v; hit=1; }
        TUNE_LIST(X)
#undef X
        if(hit) n++; else { bad++; printf("tune.txt: unknown setting '%s'\n",key); }
    }
    fclose(f); tuneFile=t;
    snprintf(tuneToast,sizeof tuneToast,bad?"tune.txt loaded: %d values, %d lines not understood":"tune.txt loaded: %d values",n,bad);
    printf("%s\n",tuneToast); tuneToastT=3;
}

static void tuneInit(void){
    T=tuneFile=TUNE_DEF;
    if(!FileExists(tunePath())) tuneWriteDefaults();
    tuneLoad(); tuneStamp=GetFileModTime(tunePath()); tuneToastT=0;
}

// Once per frame. Replays (benchmark, stress test) always run on the defaults.
static void tuneTick(bool replay, float dt){
    static int poll=0;
    if(!replay && ++poll>=30){ poll=0; long s=GetFileModTime(tunePath()); if(s!=tuneStamp){ tuneStamp=s; tuneLoad(); } }
    T = replay? TUNE_DEF : tuneFile;
    if(tuneToastT>0) tuneToastT-=dt;
}

static void drawTuneToast(int sw,int sh){
    if(tuneToastT<=0) return;
    int fs=sh/36; if(fs<14) fs=14; int w=MeasureText(tuneToast,fs);
    unsigned char a=(unsigned char)(tuneToastT>1?255:255*tuneToastT);
    DrawRectangle(sw/2-w/2-10,sh-fs*3-6,w+20,fs+12,(Color){0,0,0,(unsigned char)(a*0.6f)});
    DrawText(tuneToast,sw/2-w/2,sh-fs*3,fs,(Color){224,180,35,a});
}
