// DEAD TIDE: art (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ art (loaded from assets/)
typedef struct { char name[40]; int frames, cols, cw, ch; float px, py; int ox, oy; } Anim;
static Anim anims[96]; static int nanims; static Texture2D texFx;
#define SPR 1.0f
static Anim *anim(const char *n){ for(int i=0;i<nanims;i++) if(!strcmp(anims[i].name,n)) return &anims[i]; return &anims[0]; }
static Anim *A_body[2][4][5], *A_feetWalk, *A_feetIdle, *A_zom[4], *A_corpse;
static bool loadArt(void){
    char dir[1024], path[1200]; snprintf(dir,sizeof dir,"%sassets/",GetApplicationDirectory());
    snprintf(path,sizeof path,"%ssprites.txt",dir); char *txt=LoadFileText(path); if(!txt){ printf("Missing %s\n",path); return false; }
    char *line=strtok(txt,"\n"); nanims=0;
    while(line&&nanims<96){ Anim *A=&anims[nanims]; if(sscanf(line,"%39s %d %d %d %d %f %f %d %d",A->name,&A->frames,&A->cols,&A->cw,&A->ch,&A->px,&A->py,&A->ox,&A->oy)==9) nanims++; line=strtok(NULL,"\n"); }
    UnloadFileText(txt);
    snprintf(path,sizeof path,"%stiles.png",dir); texTiles=LoadTexture(path); SetTextureFilter(texTiles,TEXTURE_FILTER_BILINEAR);
    snprintf(path,sizeof path,"%ssprites.png",dir); texSpr=LoadTexture(path); SetTextureFilter(texSpr,TEXTURE_FILTER_BILINEAR);
    snprintf(path,sizeof path,"%ssprites_n.png",dir); texNrm=LoadTexture(path); SetTextureFilter(texNrm,TEXTURE_FILTER_BILINEAR);
    snprintf(path,sizeof path,"%sfx.png",dir); texFx=LoadTexture(path); SetTextureFilter(texFx,TEXTURE_FILTER_BILINEAR);
    // body animations per player, weapon (weapons.c order) and action: idle, move, shoot, reload, melee.
    // The knife has no shoot or reload, so those fall back to idle.
    const char *AN[5]={"idle","move","shoot","reload","melee"};
    for(int p=0;p<2;p++) for(int w=0;w<4;w++) for(int a=0;a<5;a++){ char n[64]; snprintf(n,sizeof n,"p%d_%s_%s",p+1,ART_NAME[w],AN[a]);
        Anim *A=NULL; for(int k=0;k<nanims;k++) if(!strcmp(anims[k].name,n)) A=&anims[k];
        A_body[p][w][a]= A? A : a>0? A_body[p][w][0] : anim("p1_rifle_idle"); }
    A_feetWalk=anim("feet_walk"); A_feetIdle=anim("feet_idle"); A_corpse=anim("corpse");
    for(int v=0;v<4;v++){ char n[32]; snprintf(n,sizeof n,"zombie%d",v); A_zom[v]=anim(n); }
    printf("Art: %d animations, sprite atlas %dx%d\n",nanims,texSpr.width,texSpr.height);
    return texTiles.id&&texSpr.id&&texNrm.id&&texFx.id;
}
static void drawAnim(Anim *A,int f,Vector2 p,float ang,float scale,Color tint){
    f%=A->frames; if(f<0) f+=A->frames;
    Rectangle src={(float)(A->ox+(f%A->cols)*A->cw),(float)(A->oy+(f/A->cols)*A->ch),(float)A->cw,(float)A->ch};
    float k=0.5f*SPR*scale; Rectangle dst={p.x,p.y,A->cw*k,A->ch*k};
    DrawTexturePro(texSpr,src,dst,v2(A->px*k,A->py*k),ang*RAD2DEG,tint);
}
static Color rotTint(float a,float flash){ Color c={(unsigned char)(cosf(a)*127.5f+127.5f),(unsigned char)(sinf(a)*127.5f+127.5f),(unsigned char)(clampf(flash,0,1)*255),255}; return c; }
static void drawFx(int sx,int sy,int sw,int sh,Vector2 p,float size,float rotDeg,Color c){
    float k=size/(float)(sw>sh?sw:sh); DrawTexturePro(texFx,(Rectangle){(float)sx,(float)sy,(float)sw,(float)sh},(Rectangle){p.x,p.y,sw*k,sh*k},v2(sw*k*0.5f,sh*k*0.5f),rotDeg,c);
}
