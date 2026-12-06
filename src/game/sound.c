// DEAD TIDE: sound (positional sound effects and ambience, all from files listed in assets/sounds/sounds.txt)
//
// sounds.txt, one event per line:
//     event   file[,file...]   volume   pitch_wobble   voices   range
//   event         name the game asks for (rifle_shot, step_wood, zombie_groan...)
//   file          one or more files in assets/sounds (wav, ogg or mp3); a random one plays each time
//   volume        0 to 1
//   pitch_wobble  random pitch change each time, e.g. 0.05 = up to 5% up or down
//   voices        how many copies can play at once (the oldest is cut off)
//   range         how far away it can be heard, game units (a tile is 16); 0 = not positional (UI, ambience)
// Save the file while the game runs and it reloads. A missing file just stays silent.

#define MAXSFX 96
#define MAXVAR 6
#define MAXVOICE 8
typedef struct { char name[32]; int nvar; Sound s[MAXVAR][MAXVOICE]; int nvoice, next; float vol, wobble, range; } Sfx;
static Sfx sfx[MAXSFX]; static int nsfx;
static bool audioOk=false; static long sndStamp=-1;
static Music ambience; static bool ambOn=false;
static float sfxMaster=1.0f;

static const char *sndDir(void){ static char p[1024]; snprintf(p,sizeof p,"%sassets/sounds/",GetApplicationDirectory()); return p; }
static void sfxUnload(void){
    for(int i=0;i<nsfx;i++) for(int v=0;v<sfx[i].nvar;v++){ for(int k=1;k<sfx[i].nvoice;k++) UnloadSoundAlias(sfx[i].s[v][k]); UnloadSound(sfx[i].s[v][0]); }
    nsfx=0;
}
static void sfxLoad(void){
    if(!audioOk) return; sfxUnload();
    char path[1200]; snprintf(path,sizeof path,"%ssounds.txt",sndDir()); FILE *f=fopen(path,"r"); if(!f){ printf("Sound: no %s\n",path); return; }
    char line[512]; int bad=0;
    while(fgets(line,sizeof line,f)&&nsfx<MAXSFX){
        char *h=strchr(line,'#'); if(h) *h=0;
        char name[32], files[400]; float vol=1, wob=0.04f, range=500; int voices=3;
        int n=sscanf(line,"%31s %399s %f %f %d %f",name,files,&vol,&wob,&voices,&range); if(n<2) continue;
        Sfx *S=&sfx[nsfx]; memset(S,0,sizeof *S); snprintf(S->name,sizeof S->name,"%s",name);
        S->vol=vol; S->wobble=wob; S->range=range; S->nvoice= voices<1?1: voices>MAXVOICE?MAXVOICE: voices;
        for(char *tok=strtok(files,","); tok&&S->nvar<MAXVAR; tok=strtok(NULL,",")){
            char fp[1300]; snprintf(fp,sizeof fp,"%s%s",sndDir(),tok); if(!FileExists(fp)){ bad++; printf("Sound: missing %s\n",fp); continue; }
            Sound base=LoadSound(fp); if(!base.frameCount){ bad++; continue; }
            S->s[S->nvar][0]=base; for(int k=1;k<S->nvoice;k++) S->s[S->nvar][k]=LoadSoundAlias(base); S->nvar++; }
        if(S->nvar) nsfx++;
    }
    fclose(f); printf("Sound: %d events loaded%s\n",nsfx,bad?" (some files missing)":"");
}
static void soundInit(void){
    InitAudioDevice(); audioOk=IsAudioDeviceReady(); if(!audioOk){ printf("Sound: no audio device, running silent\n"); return; }
    sfxLoad(); char p[1200]; snprintf(p,sizeof p,"%ssounds.txt",sndDir()); sndStamp=GetFileModTime(p);
    snprintf(p,sizeof p,"%sambience_night.wav",sndDir());
    if(FileExists(p)){ ambience=LoadMusicStream(p); ambience.looping=true; SetMusicVolume(ambience,0.35f); PlayMusicStream(ambience); ambOn=true; }
}
static int sfxFind(const char *name){ for(int i=0;i<nsfx;i++) if(!strcmp(sfx[i].name,name)) return i; return -1; }
static Vector2 listener(void){ return v2(cam.x+VW*0.5f,cam.y+VH*0.5f); }

// Play an event at a spot in the world (pos NULL = not positional). vol scales the listed volume.
static void sfxPlay(const char *name,const Vector2 *pos,float vol){
    if(!audioOk||sfxMaster<=0) return; int i=sfxFind(name); if(i<0) return; Sfx *S=&sfx[i];
    float v=S->vol*vol*sfxMaster, pan=0.5f, pitch=1.0f+((rand()%2001)/1000.0f-1.0f)*S->wobble;
    if(pos&&S->range>0){ Vector2 L=listener(); float dx=pos->x-L.x, dy=pos->y-L.y, d=sqrtf(dx*dx+dy*dy);
        if(d>S->range) return; float k=1.0f-d/S->range; v*=k*k;
        pan=clampf(0.5f-dx/(VW*1.2f),0.1f,0.9f);                       // raylib: 0.5 is centre
        if(d>24&&!clearLine(L,*pos)){ v*=0.45f; pitch*=0.94f; } }       // behind a wall: muffled
    if(v<0.01f) return;
    int var=rand()%S->nvar; Sound s=S->s[var][S->next]; S->next=(S->next+1)%S->nvoice;
    SetSoundVolume(s,v); SetSoundPitch(s,pitch); SetSoundPan(s,pan); PlaySound(s);
}
static void sfxAt(const char *name,Vector2 p){ sfxPlay(name,&p,1.0f); }
static void sfxUI(const char *name){ sfxPlay(name,NULL,1.0f); }

// Once per frame: keep the ambience streaming, reload sounds.txt if it changed, the odd distant siren or dog.
static void soundTick(bool replay){
    if(!audioOk) return;
    if(ambOn){ SetMusicVolume(ambience,0.35f*sfxMaster); UpdateMusicStream(ambience); }
    static int poll=0; if(!replay&&++poll>=30){ poll=0; char p[1200]; snprintf(p,sizeof p,"%ssounds.txt",sndDir()); long s=GetFileModTime(p); if(s!=sndStamp){ sndStamp=s; sfxLoad(); } }
    static double nextFar=8; if(GetTime()>nextFar){ nextFar=GetTime()+12+rand()%25; sfxUI(rand()%3? "distant_siren":"distant_dog"); }
}
