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

static void buildAO(void){
    for(int y=0;y<AOH;y++) for(int x=0;x<AOW;x++){ int t=tmap[y/AOS][x/AOS]; aoBuf[y][x]= t==T_WALL?1.0f: t==T_TWALL?(occlPx(x*(float)TS/AOS+0.5f,y*(float)TS/AOS+0.5f)?1.0f:0.0f): occl(t)?0.7f: 0.0f; }
    for(int pass=0;pass<2;pass++){ boxBlur(aoBuf,aoTmp,5,true); boxBlur(aoTmp,aoBuf,5,false); }
    static unsigned char px[AOH][AOW][4];
    for(int y=0;y<AOH;y++) for(int x=0;x<AOW;x++){ float v=1.0f-0.6f*aoBuf[y][x]; unsigned char c=(unsigned char)(v*255); px[y][x][0]=px[y][x][1]=px[y][x][2]=c; px[y][x][3]=255; }
    if(!texAO.id){ Image im={px,AOW,AOH,1,PIXELFORMAT_UNCOMPRESSED_R8G8B8A8}; texAO=LoadTextureFromImage(im); SetTextureFilter(texAO,TEXTURE_FILTER_BILINEAR); SetTextureWrap(texAO,TEXTURE_WRAP_CLAMP); }
    else UpdateTexture(texAO,px);
    aoDirty=false;
}

static void drawAO(void){
    if(!S.ao) return;
    if(aoDirty) buildAO();
    BeginBlendMode(BLEND_MULTIPLIED);
    DrawTexturePro(texAO,(Rectangle){0,0,AOW,AOH},(Rectangle){0,0,WORLD_W,WORLD_H},v2(0,0),0,WHITE);
    EndBlendMode();
}
