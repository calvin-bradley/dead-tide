// DEAD TIDE: level (loads assets/levels/NAME.lvl, made from a Tiled map by tools/level.py)
//
// .lvl format, plain text:
//   DTLEVEL 1 / name ... / size W H
//   H rows of W cells "Sffv": S solid (. floor  # wall  A arcade  C crate  N counter  T table  B barrel  X explosive barrel  W thin wall),
//                            ff floor type in hex (tools/tile_forge.py FLOORS), v variant 0-7
//   door kind x y len axis locked key oneway  (oneway: 0 both ways, 1 opens toward down/right, -1 toward up/left)
//     (kind 0 swing, 1 use, 2 window, 3 roller shutter, 4 up-and-over; axis 1 across, 2 up-down; key "-" = none)
//   route n x y                         (benchmark route, already in order)
//   pickup x y item                     (item: crowbar, or a key name)
//   mark x y cell turn  (a marking tile: atlas cell, quarter turns clockwise + 4 if mirrored)
//   player N x y | light x y radius r g b intensity flicker | zombies x y w h count | exit x y w h
// Positions and sizes are in game units (16 per tile).

#define MAXZA 64
typedef struct { Rectangle r; int count; } ZArea;
static bool levelMode=false; static char levelName[64];
static Vector2 lvStart[2]; static bool lvHasStart[2];
static ZArea zAreas[MAXZA]; static int nzAreas, lvZombies;
static Rectangle lvExit; static bool lvHasExit;
static Vector2 lvRoute[48]; static int nLvRoute;   // benchmark route (Tiled 'route' points, in order)
static float lvExitT;            // seconds since a player reached the exit (0 = not yet)

static void doorsClear(void); static void addDoor(int kind,int x,int y,int len,int axis,bool locked,const char *key,int oneway); static void addPickup(Vector2 p,const char *item);
static bool loadLevel(const char *name){
    char path[1024]; snprintf(path,sizeof path,"%sassets/levels/%s.lvl",GetApplicationDirectory(),name);
    FILE *f=fopen(path,"r"); if(!f){ printf("Level: can't open %s\n",path); return false; }
    char line[8192]; int W=0,H=0,row=0; nzAreas=0; nLvRoute=0; lvZombies=0; lvHasExit=false; lvHasStart[0]=lvHasStart[1]=false;
    snprintf(levelName,sizeof levelName,"%s",name);
    for(int y=0;y<MH;y++) for(int x=0;x<MW;x++){ tmap[y][x]=T_WALL; ftype[y][x]=F_CONCRETE; fvar[y][x]=0; }
    memset(ovl,0,sizeof ovl); memset(ovlT,0,sizeof ovlT); doorsClear();
    if(!fgets(line,sizeof line,f)||strncmp(line,"DTLEVEL 2",9)){ printf("Level: %s is not a version 2 level file (run ./build.sh levels)\n",path); fclose(f); return false; }
    while(fgets(line,sizeof line,f)){
        float a,b,c,d,e,g,h,k; int n,fl;
        if(!strncmp(line,"name ",5)){ char *nl=strchr(line,'\n'); if(nl)*nl=0; snprintf(levelName,sizeof levelName,"%.63s",line+5); }
        else if(sscanf(line,"size %d %d",&W,&H)==2){ if(W>MW||H>MH){ printf("Level: %dx%d is bigger than %dx%d\n",W,H,MW,MH); fclose(f); return false; } }
        else if(row<H && W>0 && strlen(line)>=(size_t)(W*5-1) && isxdigit((unsigned char)line[1]) && isxdigit((unsigned char)line[2])){
            for(int x=0;x<W;x++){ const char *cl=line+x*5; int t=T_FLOOR;
                switch(cl[0]){ case '#': t=T_WALL; break; case 'A': t=T_CAB; break; case 'C': t=T_CRATE; break; case 'N': t=T_COUNTER; break;
                               case 'T': t=T_TABLE; break; case 'B': t=T_BARREL; break; case 'X': t=T_XBARREL; break; case 'W': t=T_TWALL; break; }
                tmap[row][x]=(unsigned char)t;
                char hx[3]={cl[1],cl[2],0}; int ft=(int)strtol(hx,NULL,16); ftype[row][x]=(unsigned char)(ft<NFLOOR?ft:F_CONCRETE);
                fvar[row][x]=(unsigned char)((cl[3]-'0')&7); }
            row++; }
        else if(!strncmp(line,"mark ",5)){ int mx,my,mc,mt; if(sscanf(line+5,"%d %d %d %d",&mx,&my,&mc,&mt)==4 && mx>=0&&my>=0&&mx<MW&&my<MH){
                int k= ovl[0][my][mx]?1:0; ovl[k][my][mx]=(unsigned short)mc; ovlT[k][my][mx]=(unsigned char)mt; } }
        else if(!strncmp(line,"door ",5)){ int dk,dx,dy,dl,da,lk,ow=0; char key[32]="-";
            if(sscanf(line+5,"%d %d %d %d %d %d %31s %d",&dk,&dx,&dy,&dl,&da,&lk,key,&ow)>=6) addDoor(dk,dx,dy,dl,da,lk!=0,strcmp(key,"-")?key:"",ow); }
        else if(!strncmp(line,"route ",6)){ int o; if(sscanf(line+6,"%d %f %f",&o,&a,&b)==3&&nLvRoute<48) lvRoute[nLvRoute++]=v2(a,b); }
        else if(!strncmp(line,"pickup ",7)){ char it[32]; if(sscanf(line+7,"%f %f %31s",&a,&b,it)==3) addPickup(v2(a,b),it); }
        else if(sscanf(line,"player %d %f %f",&n,&a,&b)==3 && n>=1 && n<=2){ lvStart[n-1]=v2(a,b); lvHasStart[n-1]=true; }
        else if(sscanf(line,"light %f %f %f %f %f %f %f %d",&a,&b,&c,&d,&e,&g,&h,&fl)==8){
            addLight(v2(a,b),c,(Vector3){d,e,g},h, fl==2?LK_NEON: fl==4?LK_SCREEN: LK_LAMP, fl); }
        else if(sscanf(line,"zombies %f %f %f %f %d",&a,&b,&c,&d,&n)==5 && nzAreas<MAXZA){
            zAreas[nzAreas++]=(ZArea){{a,b,c,d},n}; lvZombies+=n; }
        else if(sscanf(line,"exit %f %f %f %f",&a,&b,&c,&k)==4){ lvExit=(Rectangle){a,b,c,k}; lvHasExit=true; }
    }
    fclose(f);
    memcpy(ovl0,ovl,sizeof ovl); memcpy(ovlT0,ovlT,sizeof ovlT);
    if(row!=H){ printf("Level: expected %d rows, got %d\n",H,row); return false; }
    if(!lvHasStart[1]){ lvStart[1]=v2(lvStart[0].x+24,lvStart[0].y); }
    if(lvZombies>MAXZ) lvZombies=MAXZ;
    levelMode=true;
    printf("Level: %s, %dx%d tiles, %d zombies in %d areas, exit %s\n",levelName,W,H,lvZombies,nzAreas,lvHasExit?"yes":"none");
    return true;
}

// Where zombie number i starts: areas are filled in order, by their counts.
static bool levelZombieSpot(int i,Vector2 *out){
    for(int a=0;a<nzAreas;a++){ if(i<zAreas[a].count){ Rectangle r=zAreas[a].r;
            for(int t=0;t<40;t++){ float x=frange(r.x,r.x+r.width), y=frange(r.y,r.y+r.height); if(tileAt((int)(x/TS),(int)(y/TS))==T_FLOOR){ *out=v2(x,y); return true; } }
            return false; }
        i-=zAreas[a].count; }
    return false;
}
