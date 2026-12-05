// DEAD TIDE: state (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ game state
static Vector2 cam; static float simT; static int frameNo;
static bool forceAI=false, menuOpen=false; static int menuSel=0;
static bool kbHuman=false;
static Vector2 aiTargets[2];

static const char *levelArg=NULL;   // --level NAME, otherwise the generated Light Lab map (the benchmark map)
static void initWorld(void){
    ms=1234567u; nrooms=0; nStatic=0;
    if(!(levelArg && loadLevel(levelArg))){
        for(int y=0;y<MH;y++) for(int x=0;x<MW;x++){ tmap[y][x]=T_WALL; ftype[y][x]=F_CONCRETE; fvar[y][x]=0; }
        nStatic=0; bsp(1,1,MW-2,MH-2,0);
        for(int i=0;i<nrooms;i++) furnish(&rooms[i]);
    }
    buildSegments();
    int total=0;
    static Vector2 tmp[6000];
    for(int i=0;i<nStatic;i++){ Light *L=&lights[i];
        int n=visPoly(L->p,L->r,4,tmp,6000); L->poly=(Vector2*)malloc(sizeof(Vector2)*n); memcpy(L->poly,tmp,sizeof(Vector2)*n); L->npoly=n; total+=n; }
    printf("Map: %d rooms, %d wall segments, %d static lights (%d shadow verts)\n",nrooms,nsegs,nStatic,total);
}


#define DS 2.0f   /* decal layer pixels per world unit */
