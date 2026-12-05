// DEAD TIDE: textures (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ textures
static Texture2D texTiles, texSpr, texNrm;
static void px(Image *im,int x,int y,Color c){ if(x<0||y<0||x>=im->width||y>=im->height) return; ((Color*)im->data)[y*im->width+x]=c; }
static Color shade(Color c,float f){ Color r={(unsigned char)clampf(c.r*f,0,255),(unsigned char)clampf(c.g*f,0,255),(unsigned char)clampf(c.b*f,0,255),c.a}; return r; }

static void genTiles(void){
    Image im=GenImageColor(256,32,BLANK);
    for(int v=0;v<4;v++) for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // carpet
        Color c={34,18,52,255}; c=shade(c,0.85f+0.3f*hn(x,y,v));
        float h=hn(x/2,y/2,v+7);
        if(h>0.9f){ int k=(int)(hn(x/2,y/2,v+9)*3); Color cc[3]={{40,130,150,255},{150,50,100,255},{160,135,50,255}}; c=shade(cc[k],0.8f+0.2f*hn(x,y,3)); }
        px(&im,v*16+x,y,c); }
    for(int v=0;v<2;v++) for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // tiles
        bool g=(x%8==0)||(y%8==0); int sq=((x/8)+(y/8)+v)&1;
        Color c = g?(Color){80,86,84,255}:(sq?(Color){190,195,186,255}:(Color){162,170,164,255});
        c=shade(c,0.9f+0.12f*hn(x,y,v+20)); if(hn(x,y,v+30)>0.93f) c=shade(c,0.7f);
        px(&im,64+v*16+x,y,c); }
    for(int v=0;v<2;v++) for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // wood
        int pk=y/4; Color c={112,76,46,255}; c=shade(c,0.8f+0.35f*hn(pk,v,40));
        c=shade(c,0.9f+0.15f*hn(x/3,y,41+v)); if(y%4==3) c=(Color){58,38,24,255};
        if(x==((pk*7+v*5)%16)) c=shade(c,0.55f);
        px(&im,96+v*16+x,y,c); }
    for(int v=0;v<2;v++) for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // concrete
        Color c={92,92,96,255}; c=shade(c,0.85f+0.25f*hn(x,y,v+50)); if(hn(x/2,y,v+51)>0.95f) c=shade(c,0.6f);
        px(&im,128+v*16+x,y,c); }
    for(int v=0;v<2;v++) for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // wall top / wall with front face
        Color c={84,86,100,255}; c=shade(c,0.9f+0.15f*hn(x,y,60)); if(x==0||y==0) c=shade(c,1.12f);
        if(v==1&&y>=10){ c=(Color){96,84,86,255}; if(y==10) c=(Color){30,30,38,255}; else if((y-11)%3==2||((x+((y-11)/3)*4)%8==0)) c=(Color){70,60,62,255}; c=shade(c,0.92f+0.1f*hn(x,y,61)); }
        px(&im,160+x,v*16+y,c); }
    for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // cabinet
        Color c={26,22,36,255}; if(x==0||y==0) c=(Color){54,48,70,255}; if(x==15||y==15) c=(Color){14,12,20,255};
        if(y>=12&&y<15&&x>1&&x<14) c=(Color){48,44,60,255};
        if(y==13&&(x==4||x==7||x==10)) c=(x==4)?(Color){220,60,60,255}:(x==7?(Color){60,120,230,255}:(Color){230,200,60,255});
        px(&im,176+x,y,c); }
    for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // crate
        Color c={126,90,50,255}; c=shade(c,0.85f+0.2f*hn(x,y,70));
        if(x<2||y<2||x>13||y>13) c=(Color){82,56,30,255}; if(abs(x-y)<=1||abs(x+y-15)<=1) c=(Color){100,70,38,255};
        px(&im,192+x,y,c); }
    for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // counter
        Color c={150,156,162,255}; c=shade(c,0.92f+0.1f*hn(x,y,80)); if(x==0||x==15||y==0||y==15) c=(Color){96,100,108,255};
        if(x>4&&x<11&&y>4&&y<11) c=(Color){120,126,134,255}; px(&im,208+x,y,c); }
    for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // table (with alpha)
        if(y<2||y>13) continue; Color c={98,62,36,255}; c=shade(c,0.85f+0.25f*hn(x/4,y,90)); if(y==2||y==13) c=(Color){64,40,22,255};
        px(&im,224+x,y,c); }
    for(int y=0;y<16;y++) for(int x=0;x<16;x++){ // barrel
        float d=sqrtf((x-7.5f)*(x-7.5f)+(y-7.5f)*(y-7.5f)); if(d>6.8f) continue;
        Color c = d>5.6f?(Color){72,42,26,255}:(Color){28,18,14,255}; if(d>5.6f) c=shade(c,0.8f+0.4f*hn(x,y,95));
        px(&im,240+x,y,c); }
    texTiles=LoadTextureFromImage(im); UnloadImage(im); SetTextureFilter(texTiles,TEXTURE_FILTER_POINT);
}

// sprite height-field painter: draws an ellipse into height+albedo buffers
static float hb[16*16]; static Color cb[16*16];
static void hEll(float cx,float cy,float rx,float ry,float base,float amp,Color c,float noise,int seed){
    for(int y=0;y<16;y++) for(int x=0;x<16;x++){
        float dx=(x+0.5f-cx)/rx, dy=(y+0.5f-cy)/ry, q=1-dx*dx-dy*dy; if(q<=0) continue;
        float h=base+amp*sqrtf(q); if(h<=hb[y*16+x]) continue;
        hb[y*16+x]=h; cb[y*16+x]=shade(c,1.0f-noise+noise*2*hn(x,y,seed)); }
}
static void flushSprite(Image *alb,Image *nrm,int ox,int oy){
    for(int y=0;y<16;y++) for(int x=0;x<16;x++){ if(hb[y*16+x]>0) continue; bool edge=false;
        for(int j=-1;j<=1;j++) for(int i=-1;i<=1;i++){ int xx=x+i,yy=y+j; if(xx>=0&&yy>=0&&xx<16&&yy<16&&hb[yy*16+xx]>0.0001f&&(i==0||j==0)) edge=true; }
        if(edge){ px(alb,ox+x,oy+y,(Color){14,12,14,255}); px(nrm,ox+x,oy+y,(Color){128,128,255,255}); } }
    for(int y=0;y<16;y++) for(int x=0;x<16;x++){
        float h=hb[y*16+x]; if(h<=0) continue;
        #define H(i,j) ((i)<0||(j)<0||(i)>15||(j)>15?0:hb[(j)*16+(i)])
        float gx=(H(x+1,y)-H(x-1,y))*0.5f, gy=(H(x,y+1)-H(x,y-1))*0.5f;
        float nx=-gx*2.2f, ny=-gy*2.2f, nzz=1; float l=sqrtf(nx*nx+ny*ny+nzz*nzz); nx/=l; ny/=l; nzz/=l;
        px(alb,ox+x,oy+y,cb[y*16+x]);
        Color n={(unsigned char)(nx*127+128),(unsigned char)(ny*127+128),(unsigned char)(nzz*127+128),255}; px(nrm,ox+x,oy+y,n);
    }
}
static void genSprites(void){
    Image alb=GenImageColor(64,96,BLANK), nrm=GenImageColor(64,96,BLANK);
    Color shirts[4]={{70,84,52,255},{104,48,52,255},{50,62,96,255},{150,140,120,255}};
    Color skin={138,150,102,255}, skinD={96,108,72,255};
    for(int v=0;v<4;v++) for(int f=0;f<4;f++){ // zombies, facing +x
        memset(hb,0,sizeof hb); float sw=(f==1)?1.2f:(f==3?-1.2f:0);
        hEll(9+sw,4.2f,4.0f,1.6f,0.25f,0.35f,skin,0.1f,v*7+f);   // left arm
        hEll(9-sw,11.8f,4.0f,1.6f,0.25f,0.35f,skin,0.1f,v*7+f+1); // right arm
        hEll(6.6f,8,3.6f,6.0f,0.2f,0.6f,shirts[v],0.15f,v*3);     // shoulders
        hEll(7.8f,8,3.0f,3.0f,0.7f,0.5f,skin,0.12f,v);           // head
        hEll(6.6f,8,1.6f,2.4f,0.95f,0.2f,skinD,0.1f,v+40);         // hair/back of head
        for(int k=0;k<3;k++){ int bx=3+(int)(hn(v,k,f*0+5)*6), by=4+(int)(hn(k,v,6)*8); if(hb[by*16+bx]>0&&hb[by*16+bx]<0.8f) cb[by*16+bx]=(Color){92,18,20,255}; }
        flushSprite(&alb,&nrm,f*16,v*16);
    }
    Color jk[2]={{224,180,35,255},{47,163,160,255}};
    for(int p=0;p<2;p++) for(int f=0;f<2;f++){ // players
        memset(hb,0,sizeof hb); Color sk={217,180,143,255};
        for(int x=8;x<16;x++) for(int y=9;y<11;y++){ hb[y*16+x]=0.9f; cb[y*16+x]=(Color){24,26,30,255}; } // gun
        hEll(10,4.5f,3.0f,1.5f,0.3f,0.3f,jk[p],0.08f,p);
        hEll(9.5f,10.5f,2.6f,1.5f,0.3f,0.3f,sk,0.05f,p+1);
        hEll(6.4f,8,3.4f,5.8f,0.2f,0.6f,jk[p],0.08f,p+3);
        hEll(7.6f,8,2.9f,2.9f,0.7f,0.5f,sk,0.06f,p+4);
        hEll(6.6f,8,2.0f,2.6f,0.95f,0.25f,(Color){58,42,30,255},0.1f,p+5);
        if(f==1) for(int x=14;x<16;x++) for(int y=9;y<11;y++){ hb[y*16+x]=1; cb[y*16+x]=(Color){255,240,190,255}; }
        flushSprite(&alb,&nrm,p*32+f*16,64);
    }
    for(int v=0;v<4;v++){ // dead bodies (albedo only use)
        memset(hb,0,sizeof hb);
        hEll(6,8,5.5f,3.4f,0.2f,0.5f,shirts[v],0.15f,v+60);
        hEll(12.5f,8.5f,2.6f,2.6f,0.5f,0.4f,skin,0.12f,v+61);
        hEll(6,3,3.6f,1.4f,0.2f,0.3f,skin,0.1f,v+62); hEll(4,13,3.6f,1.4f,0.2f,0.3f,skin,0.1f,v+63);
        for(int k=0;k<4;k++){ int bx=3+(int)(hn(v,k,66)*8), by=6+(int)(hn(k,v,67)*4); if(hb[by*16+bx]>0) cb[by*16+bx]=(Color){92,18,20,255}; }
        flushSprite(&alb,&nrm,v*16,80);
    }
    texSpr=LoadTextureFromImage(alb); texNrm=LoadTextureFromImage(nrm);
    SetTextureFilter(texSpr,TEXTURE_FILTER_POINT); SetTextureFilter(texNrm,TEXTURE_FILTER_POINT);
    UnloadImage(alb); UnloadImage(nrm);
}
