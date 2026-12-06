// DEAD TIDE: lights (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ lights
enum { LK_LAMP, LK_NEON, LK_SCREEN, LK_FIRE, LK_TORCH, LK_FLASH };
enum { FL_NONE, FL_BULB, FL_NEON, FL_FIRE, FL_SCREEN };
typedef struct {
    Vector2 p; float r; Vector3 col; float inten; int kind, flick; float phase, timer; bool on; int broke;   // broke: >1 sputtering out, 1 dead
    Vector2 dir; float cosO, cosI;
    Vector2 *poly; int npoly; float cur;
} Light;
static Light lights[MAXL]; static int nStatic, nLights;

typedef struct { Vector2 a,b; float nx,ny; } Seg;
static Seg segs[MAXSEG]; static int nsegs;
static int cellStart[GW*GH+1]; static int cellList[MAXSEG*8]; static int segStamp[MAXSEG], stampCur;

static void addLight(Vector2 p,float r,Vector3 col,float inten,int kind,int flick){
    if(nStatic>=MAXL-16) return;
    Light *L=&lights[nStatic++]; memset(L,0,sizeof(*L));
    L->p=p; L->r=r; L->col=col; L->inten=inten; L->kind=kind; L->flick=flick;
    L->phase=frange(0,100); L->on=true; L->cosO=-2; L->cosI=-1.5f; L->cur=inten;
}

static void bsp(int x,int y,int w,int h,int depth);
static void doorV(int sx,int y,int h){
    int dw = (mrnd()%4==0)?5:3; if(dw>h-2) dw=h-2;
    for(int t=0;t<80;t++){
        int d=y+(int)(mrnd()%(unsigned)(h-dw+1)); bool ok=true;
        for(int i=0;i<dw;i++) if(tmap[d+i][sx-1]!=T_FLOOR||tmap[d+i][sx+1]!=T_FLOOR) ok=false;
        if(ok){ for(int i=0;i<dw;i++){ tmap[d+i][sx]=T_FLOOR; ftype[d+i][sx]=ftype[d+i][sx-1]; } return; }
    }
    int d=y+h/2; for(int i=-1;i<=1;i++){ tmap[d+i][sx]=T_FLOOR; if(tmap[d+i][sx-1]!=T_FLOOR){tmap[d+i][sx-1]=T_FLOOR;} if(tmap[d+i][sx+1]!=T_FLOOR) tmap[d+i][sx+1]=T_FLOOR; }
}
static void doorH(int sy,int x,int w){
    int dw = (mrnd()%4==0)?5:3; if(dw>w-2) dw=w-2;
    for(int t=0;t<80;t++){
        int d=x+(int)(mrnd()%(unsigned)(w-dw+1)); bool ok=true;
        for(int i=0;i<dw;i++) if(tmap[sy-1][d+i]!=T_FLOOR||tmap[sy+1][d+i]!=T_FLOOR) ok=false;
        if(ok){ for(int i=0;i<dw;i++){ tmap[sy][d+i]=T_FLOOR; ftype[sy][d+i]=ftype[sy-1][d+i]; } return; }
    }
    int d=x+w/2; for(int i=-1;i<=1;i++){ tmap[sy][d+i]=T_FLOOR; tmap[sy-1][d+i]=T_FLOOR; tmap[sy+1][d+i]=T_FLOOR; }
}
static void bsp(int x,int y,int w,int h,int depth){
    bool canV=w>=20, canH=h>=14;
    bool stop = depth>=3 && w<30 && h<20 && (mrnd()%3==0);
    if(depth<7 && (canV||canH) && !stop){
        bool vert = canV && (!canH || w>h*1.3f || (w>=h*0.8f && (mrnd()&1)));
        if(vert){ int sx=x+7+(int)(mrnd()%(unsigned)(w-14)); bsp(x,y,sx-x,h,depth+1); bsp(sx+1,y,x+w-sx-1,h,depth+1); doorV(sx,y,h); }
        else    { int sy=y+5+(int)(mrnd()%(unsigned)(h-10)); bsp(x,y,w,sy-y,depth+1); bsp(x,sy+1,w,y+h-sy-1,depth+1); doorH(sy,x,w); }
        return;
    }
    int r=mrnd()%9, kind = r<3?F_CARPET:(r<5?F_TILE:(r<7?F_WOOD:F_CONCRETE));
    if(w*h>200 && mrnd()%2) kind=F_CARPET;
    for(int j=y;j<y+h;j++) for(int i=x;i<x+w;i++){ tmap[j][i]=T_FLOOR; ftype[j][i]=kind; fvar[j][i]=mrnd()%4; }
    if(nrooms<160){ Room R={x,y,w,h,kind}; rooms[nrooms++]=R; }
}
static bool clearAround(int x,int y){
    for(int j=-1;j<=1;j++) for(int i=-1;i<=1;i++) if(tileAt(x+i,y+j)!=T_FLOOR) return false;
    return true;
}
static Vector2 tc(int x,int y){ return v2((x+0.5f)*TS,(y+0.5f)*TS); }

static void lampsIn(Room *R,int n,Vector3 col,float r,float inten,int badPct){
    for(int k=0;k<n;k++) for(int t=0;t<40;t++){
        int x=R->x+1+(int)(mrnd()%(unsigned)(R->w-2)), y=R->y+1+(int)(mrnd()%(unsigned)(R->h-2));
        if(!clearAround(x,y)) continue;
        bool near=false; for(int l=0;l<nStatic;l++){ Vector2 d={lights[l].p.x-(x+0.5f)*TS, lights[l].p.y-(y+0.5f)*TS}; if(lights[l].kind==LK_LAMP && lenv(d)<5*TS) near=true; }
        if(near) continue;
        addLight(tc(x,y),r,col,inten,LK_LAMP,(int)(mrnd()%100)<badPct?FL_BULB:FL_NONE); break;
    }
}
static const Vector3 PAL[5]={{0.25f,0.85f,1.0f},{1.0f,0.3f,0.7f},{0.4f,1.0f,0.5f},{1.0f,0.75f,0.25f},{0.6f,0.45f,1.0f}};

static void furnish(Room *R){
    int x=R->x,y=R->y,w=R->w,h=R->h; bool dark = mrnd()%8==0;
    switch(R->kind){
    case F_CARPET:
        for(int cx=x+1;cx<x+w-1;cx+=3){
            if(tileAt(cx,y-1)==T_FLOOR||tileAt(cx-1,y)!=T_FLOOR&&cx==x) continue;
            if(tileAt(cx,y-1)!=T_WALL) continue;
            tmap[y][cx]=T_CAB;
            addLight(v2((cx+0.5f)*TS,(y+1)*TS+3),70,PAL[mrnd()%5],0.9f,LK_SCREEN,FL_SCREEN);
        }
        if(h>=10) for(int cx=x+3;cx<x+w-3;cx+=3){
            int yy=y+h/2; if(!clearAround(cx,yy)) continue;
            tmap[yy][cx]=T_CAB;
            addLight(v2((cx+0.5f)*TS,(yy+1)*TS+3),70,PAL[mrnd()%5],0.9f,LK_SCREEN,FL_SCREEN);
        }
        if(tileAt(x+w/2,y+h)==T_WALL && tileAt(x+w/2,y+h-1)==T_FLOOR)
            addLight(v2((x+w/2+0.5f)*TS,(y+h)*TS-3),160,(mrnd()&1)?PAL[0]:PAL[1],1.1f,LK_NEON,FL_NEON);
        if(!dark && mrnd()%2) lampsIn(R,1,(Vector3){1.0f,0.82f,0.6f},150,0.8f,40);
        if(mrnd()%2) for(int t=0;t<30;t++){ int tx=x+1+(int)(mrnd()%(unsigned)(w-2)), ty=y+1+(int)(mrnd()%(unsigned)(h-2)); if(clearAround(tx,ty)){ tmap[ty][tx]=T_XBARREL; break; } }
        break;
    case F_TILE:
        for(int j=y+1;j<y+h-1;j++) if(tileAt(x-1,j)==T_WALL) tmap[j][x]=T_COUNTER;
        if(!dark) lampsIn(R,1+(w*h)/90,(Vector3){0.75f,0.9f,1.0f},150,0.95f,45);
        break;
    case F_WOOD:
        for(int i=x+2;i<x+w-2;i++) if(tileAt(i,y-1)==T_WALL) tmap[y][i]=T_COUNTER;
        for(int k=0;k<(w*h)/30;k++){ int tx=x+2+(int)(mrnd()%(unsigned)(w-4>1?w-4:1)), ty=y+3+(int)(mrnd()%(unsigned)(h-5>1?h-5:1));
            if(clearAround(tx,ty)&&clearAround(tx+1,ty)){ tmap[ty][tx]=T_TABLE; tmap[ty][tx+1]=T_TABLE; } }
        if(!dark) lampsIn(R,2+(w*h)/120,(Vector3){1.0f,0.7f,0.42f},140,1.0f,15);
        for(int t=0;t<30;t++){ int tx=x+1+(int)(mrnd()%(unsigned)(w-2)), ty=y+1+(int)(mrnd()%(unsigned)(h-2)); if(clearAround(tx,ty)){ tmap[ty][tx]=T_XBARREL; break; } }
        for(int k=0;k<2;k++) for(int t=0;t<30;t++){ int tx=x+1+(int)(mrnd()%(unsigned)(w-2)), ty=y+1+(int)(mrnd()%(unsigned)(h-2)); if(clearAround(tx,ty)){ tmap[ty][tx]=T_CRATE; break; } }
        break;
    default:
        for(int k=0;k<(w*h)/16;k++){ int tx=x+2+(int)(mrnd()%(unsigned)(w-4>1?w-4:1)), ty=y+2+(int)(mrnd()%(unsigned)(h-4>1?h-4:1));
            if(clearAround(tx,ty)) tmap[ty][tx]=T_CRATE; }
        for(int k=0;k<1+(w*h)/60;k++) for(int t=0;t<30;t++){ int tx=x+2+(int)(mrnd()%(unsigned)(w-4>1?w-4:1)), ty=y+2+(int)(mrnd()%(unsigned)(h-4>1?h-4:1));
            if(clearAround(tx,ty)){ tmap[ty][tx]=T_XBARREL; break; } }
        for(int t=0;t<40;t++){ int tx=x+2+(int)(mrnd()%(unsigned)(w-4>1?w-4:1)), ty=y+2+(int)(mrnd()%(unsigned)(h-4>1?h-4:1));
            if(clearAround(tx,ty)){ tmap[ty][tx]=T_BARREL; addLight(tc(tx,ty),180,(Vector3){1.0f,0.5f,0.18f},1.3f,LK_FIRE,FL_FIRE); break; } }
        if(!dark && mrnd()%2) lampsIn(R,1,(Vector3){1.0f,0.85f,0.7f},130,0.7f,70);
        break;
    }
}

static void addSeg(float ax,float ay,float bx,float by,float nx,float ny){
    if(nsegs>=MAXSEG) return; segs[nsegs].a=v2(ax,ay); segs[nsegs].b=v2(bx,by); segs[nsegs].nx=nx; segs[nsegs].ny=ny; nsegs++; }
// Outline of each thin wall: every solid block edge that faces an open block (in this tile or the next).
static void thinWallSegments(void){
    const float B[4]={0,TW0,TW1,TS};
    static const int DX[4]={0,1,0,-1}, DY[4]={-1,0,1,0};
    for(int ty=0;ty<MH;ty++) for(int tx=0;tx<MW;tx++){ int tt=tmap[ty][tx]; if(!isStrip(tt)||tt==T_GLASS) continue;
        for(int j=0;j<3;j++) for(int i=0;i<3;i++){ if(!blockSolid(tx,ty,i,j)) continue;
            for(int d=0;d<4;d++){ int ni=i+DX[d], nj=j+DY[d], ntx=tx, nty=ty;
                if(ni<0){ ni=2; ntx--; } if(ni>2){ ni=0; ntx++; } if(nj<0){ nj=2; nty--; } if(nj>2){ nj=0; nty++; }
                if(blockSolid(ntx,nty,ni,nj)) continue;
                float x0=tx*TS+B[i], x1=tx*TS+B[i+1], y0=ty*TS+B[j], y1=ty*TS+B[j+1];
                if(d==0) addSeg(x0,y0,x1,y0,0,-1); else if(d==2) addSeg(x0,y1,x1,y1,0,1);
                else if(d==1) addSeg(x1,y0,x1,y1,1,0); else addSeg(x0,y0,x0,y1,-1,0); } } }
}
static void buildSegments(void){
    aoDirty=true;
    buildThinMask();
    nsegs=0;
    for(int y=0;y<=MH;y++){ int run=0; float sx=0;
        for(int x=0;x<=MW;x++){
            int code=0; if(x<MW){ bool a=occl(tileAt(x,y-1)), b=occl(tileAt(x,y)); code = a!=b ? (a?1:2) : 0; }
            if(code!=run){ if(run&&nsegs<MAXSEG){ segs[nsegs].a=v2(sx,y*TS); segs[nsegs].b=v2(x*TS,y*TS); segs[nsegs].nx=0; segs[nsegs].ny=run==1?1:-1; nsegs++; } run=code; sx=x*TS; }
        } }
    for(int x=0;x<=MW;x++){ int run=0; float sy=0;
        for(int y=0;y<=MH;y++){
            int code=0; if(y<MH){ bool a=occl(tileAt(x-1,y)), b=occl(tileAt(x,y)); code = a!=b ? (a?1:2) : 0; }
            if(code!=run){ if(run&&nsegs<MAXSEG){ segs[nsegs].a=v2(x*TS,sy); segs[nsegs].b=v2(x*TS,y*TS); segs[nsegs].nx=run==1?1:-1; segs[nsegs].ny=0; nsegs++; } run=code; sy=y*TS; }
        } }
    thinWallSegments();
    static int cnt[GW*GH]; memset(cnt,0,sizeof cnt);
    for(int pass=0;pass<2;pass++){
        if(pass==1){ cellStart[0]=0; for(int c=0;c<GW*GH;c++) cellStart[c+1]=cellStart[c]+cnt[c]; memset(cnt,0,sizeof cnt); }
        for(int s=0;s<nsegs;s++){
            int x0=(int)(fminf(segs[s].a.x,segs[s].b.x)/SG), x1=(int)(fmaxf(segs[s].a.x,segs[s].b.x)/SG);
            int y0=(int)(fminf(segs[s].a.y,segs[s].b.y)/SG), y1=(int)(fmaxf(segs[s].a.y,segs[s].b.y)/SG);
            for(int cy=y0;cy<=y1;cy++) for(int cx=x0;cx<=x1;cx++){ if(cx<0||cy<0||cx>=GW||cy>=GH) continue;
                int c=cy*GW+cx; if(pass==1) cellList[cellStart[c]+cnt[c]]=s; cnt[c]++; }
        }
    }
}

static int cmpf(const void *a,const void *b){ float x=*(const float*)a,y=*(const float*)b; return (x>y)-(x<y); }
// Visibility polygon from P within a square of half-size R. Rays that hit a wall go pen px into it,
// so the facing edge of a wall top picks up light.
typedef struct { float d; int id; } Cand;
static int cmpc(const void *a,const void *b){ float x=((const Cand*)a)->d,y=((const Cand*)b)->d; return (x>y)-(x<y); }
static int visPoly(Vector2 P,float R,float pen,Vector2 *out,int maxOut){
    static Cand cand[4096]; static Seg cs[4096]; static float cd[4096]; static float ang[20000]; int nc=0, na=0; stampCur++;
    int x0=(int)((P.x-R)/SG), x1=(int)((P.x+R)/SG), y0=(int)((P.y-R)/SG), y1=(int)((P.y+R)/SG);
    if(x0<0)x0=0; if(y0<0)y0=0; if(x1>=GW)x1=GW-1; if(y1>=GH)y1=GH-1;
    for(int cy=y0;cy<=y1;cy++) for(int cx=x0;cx<=x1;cx++){ int c=cy*GW+cx;
        for(int k=cellStart[c];k<cellStart[c+1];k++){ int id=cellList[k]; if(segStamp[id]==stampCur) continue; segStamp[id]=stampCur;
            Seg *g=&segs[id]; if((P.x-g->a.x)*g->nx+(P.y-g->a.y)*g->ny<=0) continue;   // back-facing: a front face is always hit first
            float qx=clampf(P.x,fminf(g->a.x,g->b.x),fmaxf(g->a.x,g->b.x)), qy=clampf(P.y,fminf(g->a.y,g->b.y),fmaxf(g->a.y,g->b.y));
            float d=sqrtf((qx-P.x)*(qx-P.x)+(qy-P.y)*(qy-P.y)); if(d>R*1.415f) continue;
            if(nc<4096){ cand[nc].d=d; cand[nc].id=id; nc++; } } }
    qsort(cand,nc,sizeof(Cand),cmpc);
    for(int i=0;i<nc;i++){ cs[i]=segs[cand[i].id]; cd[i]=cand[i].d; }
    for(int i=0;i<nc&&na<19900;i++){ Seg s=cs[i];
        for(int e=0;e<2;e++){ Vector2 q=e?s.b:s.a;
            if(fabsf(q.x-P.x)<=R&&fabsf(q.y-P.y)<=R){ float a=atan2f(q.y-P.y,q.x-P.x); ang[na++]=a-0.0003f; ang[na++]=a+0.0003f; } } }
    for(int k=0;k<48;k++) ang[na++]=-PI+k*(2*PI/48);
    qsort(ang,na,sizeof(float),cmpf);
    int m=0; for(int i=0;i<na;i++) if(m==0||ang[i]-ang[m-1]>0.00005f) ang[m++]=ang[i]; na=m;
    int n=0;
    for(int i=0;i<na&&n<maxOut;i++){
        float dx=cosf(ang[i]), dy=sinf(ang[i]);
        float tsq=R, t=tsq; bool hit=false;
        for(int j=0;j<nc;j++){ if(cd[j]>=t) break; Seg *g=&cs[j];
            float ex=g->b.x-g->a.x, ey=g->b.y-g->a.y, den=dx*ey-dy*ex; if(fabsf(den)<1e-9f) continue;
            float ax=g->a.x-P.x, ay=g->a.y-P.y, tt=(ax*ey-ay*ex)/den; if(tt<=0||tt>=t) continue;
            float u=(ax*dy-ay*dx)/den; if(u<0||u>1) continue; t=tt; hit=true; }
        if(hit) t+=pen; if(t>tsq) t=tsq;
        out[n++]=v2(P.x+dx*t,P.y+dy*t);
    }
    return n;
}
