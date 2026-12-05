// DEAD TIDE: particles (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ particles (flames, smoke, embers)
#define MAXFX 4000
typedef struct { Vector2 p,v; float life,max,size,rot,spin; unsigned char kind; } Fx;
enum { FX_FLAME, FX_SMOKE, FX_EMBER };
static Fx fx[MAXFX]; static int fxHead, fxLive;
static void addFx(int kind,Vector2 p,Vector2 v,float life,float size){
    Fx *f=&fx[fxHead]; fxHead=(fxHead+1)%MAXFX; f->kind=(unsigned char)kind; f->p=p; f->v=v; f->life=f->max=life; f->size=size; f->rot=frange(0,360); f->spin=frange(-3,3);
}
static void updateFx(void){
    fxLive=0;
    for(int i=0;i<MAXFX;i++){ Fx *f=&fx[i]; if(f->life<=0) continue; f->life-=STEP; fxLive++;
        f->p.x+=f->v.x; f->p.y+=f->v.y; f->rot+=f->spin;
        if(f->kind==FX_FLAME){ f->v.x*=0.93f; f->v.y*=0.93f; f->v.x+=frange(-0.05f,0.05f); f->v.y+=frange(-0.05f,0.05f)-0.01f; }
        else if(f->kind==FX_SMOKE){ f->v.x*=0.985f; f->v.y*=0.985f; f->v.x+=0.004f; f->size+=0.12f; }
        else { f->v.x*=0.97f; f->v.y*=0.97f; f->v.x+=frange(-0.08f,0.08f); f->v.y+=frange(-0.08f,0.08f); } }
}
static void flameBurst(Vector2 p,float rad,int n,float sz){
    for(int i=0;i<n;i++){ float a=frange(-PI,PI), r=frange(0,rad); addFx(FX_FLAME,v2(p.x+cosf(a)*r,p.y+sinf(a)*r),v2(cosf(a)*frange(0,0.4f),sinf(a)*frange(0,0.4f)),frange(0.25f,0.6f),frange(sz*0.6f,sz*1.3f)); }
}
static void drawFlames(void){
    BeginBlendMode(BLEND_ADDITIVE);
    for(int i=0;i<MAXFX;i++){ Fx *f=&fx[i]; if(f->life<=0) continue;
        if(f->p.x<cam.x-40||f->p.y<cam.y-40||f->p.x>cam.x+VW+40||f->p.y>cam.y+VH+40) continue;
        float t=1-f->life/f->max; Color c;
        if(f->kind==FX_FLAME){
            if(t<0.25f){ float k=t/0.25f; c=(Color){255,(unsigned char)(235-60*k),(unsigned char)(170-120*k),255}; }
            else { float k=(t-0.25f)/0.75f; c=(Color){(unsigned char)(255-120*k),(unsigned char)(175-145*k),(unsigned char)(50-40*k),(unsigned char)(255*(1-k))}; }
            float sz=f->size*(t<0.2f?0.6f+2*t:1.0f-(t-0.2f)*0.5f);
            drawFx(0,0,32,32,f->p,sz,0,c);
            if((i%3)==0) drawFx(32,0,32,48,f->p,sz*0.9f,f->rot*0.15f+180,(Color){255,(unsigned char)(c.g*0.9f),(unsigned char)(c.b*0.5f),(unsigned char)(c.a*0.6f)});
        } else if(f->kind==FX_EMBER){ c=(Color){255,(unsigned char)(200-120*t),60,(unsigned char)(255*(1-t))}; drawFx(0,0,32,32,f->p,f->size,0,c); }
    }
    EndBlendMode();
    for(int i=0;i<MAXFX;i++){ Fx *f=&fx[i]; if(f->life<=0||f->kind!=FX_SMOKE) continue;
        if(f->p.x<cam.x-60||f->p.y<cam.y-60||f->p.x>cam.x+VW+60||f->p.y>cam.y+VH+60) continue;
        float t=1-f->life/f->max; drawFx(64,0,64,64,f->p,f->size,f->rot,(Color){26,24,24,(unsigned char)(110*(1-t)*fminf(1,t*6))}); }
}
