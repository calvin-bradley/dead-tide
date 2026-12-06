// DEAD TIDE: ao (soft shadow where floors meet walls and big props: "ambient occlusion")
// A small greyscale picture of the whole map, 8 px per tile, blurred and drawn over the floor
// with a multiply blend. Rebuilt whenever the walls change (level load, a crate burning away).

#define AOS 8
#define AOW (MW*AOS)
#define AOH (MH*AOS)
static Texture2D texAO;
static float aoBuf[AOH][AOW], aoTmp[AOH][AOW];

static void boxBlur(float (*src)[AOW],float (*dst)[AOW],int r,bool horiz){
    float k=1.0f/(2*r+1);
    if(horiz) for(int y=0;y<AOH;y++){ float s=0; for(int i=-r;i<=r;i++) s+=src[y][i<0?0:i];
        for(int x=0;x<AOW;x++){ dst[y][x]=s*k; int a=x-r, b=x+r+1; s+=src[y][b<AOW?b:AOW-1]-src[y][a<0?0:a]; } }
    else for(int x=0;x<AOW;x++){ float s=0; for(int i=-r;i<=r;i++) s+=src[i<0?0:i][x];
        for(int y=0;y<AOH;y++){ dst[y][x]=s*k; int a=y-r, b=y+r+1; s+=src[b<AOH?b:AOH-1][x]-src[a<0?0:a][x]; } }
}

static unsigned char aoPx[AOH][AOW][4];
static float aoValue(int x,int y){ int t=tmap[y/AOS][x/AOS]; return t==T_WALL?1.0f: t==T_TWALL?(occlPx(x*(float)TS/AOS+0.5f,y*(float)TS/AOS+0.5f)?1.0f:0.0f): occl(t)?0.7f: 0.0f; }
static void aoWrite(int x0,int y0,int x1,int y1){   // solid spots stay 1: walls and props aren't darkened, only the floor round them
    for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++){ float v= aoValue(x,y)>0? 1.0f : 1.0f-0.6f*aoBuf[y][x]; unsigned char c=(unsigned char)(v*255); aoPx[y][x][0]=aoPx[y][x][1]=aoPx[y][x][2]=c; aoPx[y][x][3]=255; } }
static void buildAO(void){   // the whole map (level start, restart)
    for(int y=0;y<AOH;y++) for(int x=0;x<AOW;x++) aoBuf[y][x]=aoValue(x,y);
    for(int pass=0;pass<2;pass++){ boxBlur(aoBuf,aoTmp,5,true); boxBlur(aoTmp,aoBuf,5,false); }
    aoWrite(0,0,AOW,AOH);
    if(!texAO.id){ Image im={aoPx,AOW,AOH,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8}; texAO=LoadTextureFromImage(im); SetTextureFilter(texAO,TEXTURE_FILTER_BILINEAR); SetTextureWrap(texAO,TEXTURE_WRAP_CLAMP); }
    else UpdateTexture(texAO,aoPx);
    aoDirty=false;
}
// Just the patch round one changed tile (a crate burnt away, a door opened): the full rebuild stalled the Pi.
#define AOR 3                     /* tiles each side that get redone */
#define AOM 2                     /* extra margin read for the blur */
static void buildAOPatch(int tx,int ty){
    enum { N=(2*(AOR+AOM)+1)*AOS };
    static float m[N][N], t2[N][N]; int ox=(tx-AOR-AOM)*AOS, oy=(ty-AOR-AOM)*AOS;
    for(int y=0;y<N;y++) for(int x=0;x<N;x++){ int gx=ox+x, gy=oy+y; m[y][x]= (gx<0||gy<0||gx>=AOW||gy>=AOH)?1.0f:aoValue(gx,gy); }
    for(int pass=0;pass<2;pass++){
        for(int y=0;y<N;y++){ float s=0; for(int i=-5;i<=5;i++) s+=m[y][i<0?0:i]; for(int x=0;x<N;x++){ t2[y][x]=s/11; int a=x-5,b=x+6; s+=m[y][b<N?b:N-1]-m[y][a<0?0:a]; } }
        for(int x=0;x<N;x++){ float s=0; for(int i=-5;i<=5;i++) s+=t2[i<0?0:i][x]; for(int y=0;y<N;y++){ m[y][x]=s/11; int a=y-5,b=y+6; s+=t2[b<N?b:N-1][x]-t2[a<0?0:a][x]; } } }
    int x0=(tx-AOR)*AOS, y0=(ty-AOR)*AOS, x1=(tx+AOR+1)*AOS, y1=(ty+AOR+1)*AOS;
    if(x0<0)x0=0; if(y0<0)y0=0; if(x1>AOW)x1=AOW; if(y1>AOH)y1=AOH; if(x0>=x1||y0>=y1||!texAO.id) return;
    for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++) aoBuf[y][x]=m[y-oy][x-ox];
    aoWrite(x0,y0,x1,y1);
    static unsigned char rect[(2*AOR+1)*AOS*(2*AOR+1)*AOS*4]; int w=x1-x0, h=y1-y0;
    for(int y=0;y<h;y++) memcpy(rect+y*w*4,aoPx[y0+y][x0],w*4);
    UpdateTextureRec(texAO,(Rectangle){(float)x0,(float)y0,(float)w,(float)h},rect);
}
static int aoPatchX[16], aoPatchY[16], nAoPatch;
static void aoMark(int tx,int ty){ if(nAoPatch<16){ aoPatchX[nAoPatch]=tx; aoPatchY[nAoPatch]=ty; nAoPatch++; } else aoDirty=true; }
static void drawAO(void){
    if(!S.ao) return;
    if(aoDirty){ buildAO(); nAoPatch=0; }
    bool chk=nAoPatch&&getenv("AOCHECK");
    for(int i=0;i<nAoPatch;i++) buildAOPatch(aoPatchX[i],aoPatchY[i]); nAoPatch=0;
    if(chk){ static unsigned char cp[AOH][AOW][4]; memcpy(cp,aoPx,sizeof cp); buildAO(); int md=0;
        for(int y=0;y<AOH;y++) for(int x=0;x<AOW;x++){ int d=abs(cp[y][x][0]-aoPx[y][x][0]); if(d>md) md=d; } printf("AOCHECK max diff %d\n",md); }
    BeginBlendMode(BLEND_MULTIPLIED);
    DrawTexturePro(texAO,(Rectangle){0,0,AOW,AOH},(Rectangle){0,0,WORLD_W,WORLD_H},v2(0,0),0,WHITE);
    EndBlendMode();
}
