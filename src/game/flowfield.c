// DEAD TIDE: flowfield (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ flow fields
static unsigned short distP[MH][MW], distA[MH][MW], distB[MH][MW];
static void bfs(unsigned short d[MH][MW],Vector2 *src,int ns){
    static int q[MW*MH]; int qh=0,qt=0;
    for(int y=0;y<MH;y++) for(int x=0;x<MW;x++) d[y][x]=65535;
    bool zb=(d==distP);   // the zombies' field: through windows too
    for(int i=0;i<ns;i++){ int x=(int)(src[i].x/TS), y=(int)(src[i].y/TS); if(!walkable(tileAt(x,y),zb)) continue; if(d[y][x]){ d[y][x]=0; q[qt++]=y*MW+x; } }
    static const int dx[4]={1,-1,0,0}, dy[4]={0,0,1,-1};
    while(qh<qt){ int c=q[qh++], x=c%MW, y=c/MW;
        for(int k=0;k<4;k++){ int nx=x+dx[k], ny=y+dy[k]; if(!walkable(tileAt(nx,ny),zb)) continue;
            if(d[ny][nx]==65535){ d[ny][nx]=d[y][x]+1; q[qt++]=ny*MW+nx; } } }
}
static bool stepField(unsigned short d[MH][MW],Vector2 p,Vector2 *dir){
    bool zb=(d==distP); int x=(int)(p.x/TS), y=(int)(p.y/TS); if(!walkable(tileAt(x,y),zb)) return false;
    int best=d[y][x]; if(best==65535) return false; int bx=x,by=y;
    for(int j=-1;j<=1;j++) for(int i=-1;i<=1;i++){ if(!i&&!j) continue; int nx=x+i, ny=y+j;
        if(!walkable(tileAt(nx,ny),zb)) continue; if(i&&j&&(!walkable(tileAt(x+i,y),zb)||!walkable(tileAt(x,y+j),zb))) continue;
        if(d[ny][nx]<best){ best=d[ny][nx]; bx=nx; by=ny; } }
    if(bx==x&&by==y) return false;
    Vector2 t=tc(bx,by); Vector2 v={t.x-p.x,t.y-p.y}; float l=lenv(v); if(l<0.01f) return false;
    dir->x=v.x/l; dir->y=v.y/l; return true;
}
