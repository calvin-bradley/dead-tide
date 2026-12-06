// DEAD TIDE: render (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ rendering helpers
static void fan(Vector2 c,Vector2 *p,int n,Color col){
    rlCheckRenderBatchLimit(n*3+3);
    rlSetTexture(rlGetTextureIdDefault()); rlBegin(RL_TRIANGLES); rlColor4ub(col.r,col.g,col.b,col.a);
    for(int i=0;i<n;i++){ Vector2 a=p[i], b=p[(i+1)%n]; rlVertex2f(c.x,c.y); rlVertex2f(a.x,a.y); rlVertex2f(b.x,b.y); }
    rlEnd(); rlSetTexture(0);
}
static void quad(Vector2 c,float r){ Vector2 p[4]={{c.x-r,c.y-r},{c.x+r,c.y-r},{c.x+r,c.y+r},{c.x-r,c.y+r}}; fan(c,p,4,WHITE); }

static int litCount, shadowCount;
// Lights carry their own parameters per vertex (centre in texcoord, radius in z, colour in vertex colour),
// so every omni light goes into one batch. With batching off we flush after each light, like v0.1.
static void emitLight(Light *L,Vector2 *poly,int n){
    Vector2 sq[4]={{L->p.x-L->r,L->p.y-L->r},{L->p.x+L->r,L->p.y-L->r},{L->p.x+L->r,L->p.y+L->r},{L->p.x-L->r,L->p.y+L->r}};
    if(!(S.shadows&&n>0)){ poly=sq; n=4; } else shadowCount++;
    unsigned char cr=(unsigned char)clampf(L->col.x*L->cur*0.5f*255,0,255), cg=(unsigned char)clampf(L->col.y*L->cur*0.5f*255,0,255), cb2=(unsigned char)clampf(L->col.z*L->cur*0.5f*255,0,255);
    rlCheckRenderBatchLimit(n*3+3);
    rlSetTexture(rlGetTextureIdDefault()); rlBegin(RL_TRIANGLES); rlColor4ub(cr,cg,cb2,255);
    for(int i=0;i<n;i++){ Vector2 a=poly[i], b=poly[(i+1)%n];
        rlTexCoord2f(L->p.x,L->p.y); rlVertex3f(L->p.x,L->p.y,L->r);
        rlTexCoord2f(L->p.x,L->p.y); rlVertex3f(a.x,a.y,L->r);
        rlTexCoord2f(L->p.x,L->p.y); rlVertex3f(b.x,b.y,L->r); }
    rlEnd(); rlSetTexture(0); litCount++;
    if(!S.batch) rlDrawRenderBatchActive();
}
static void drawLight(Light *L,Vector2 *poly,int n){ if(L->cur<0.01f) return; emitLight(L,poly,n); }
static void drawCone(Light *L,Vector2 *poly,int n){
    if(L->cur<0.01f) return;
    float dir[2]={L->dir.x,L->dir.y};
    SetShaderValue(shCone,uC_dir,dir,SHADER_UNIFORM_VEC2); SetShaderValue(shCone,uC_cosO,&L->cosO,SHADER_UNIFORM_FLOAT); SetShaderValue(shCone,uC_cosI,&L->cosI,SHADER_UNIFORM_FLOAT);
    emitLight(L,poly,n); rlDrawRenderBatchActive();
}
static bool lightVisible(Light *L){ return L->p.x+L->r>cam.x && L->p.x-L->r<cam.x+VW && L->p.y+L->r>cam.y && L->p.y-L->r<cam.y+VH; }

static void bindLit(float losMin,float selfLit){
    float res[2]={(float)IW,(float)IH}; float lo=S.los?1.0f:0.0f;
    SetShaderValueTexture(shLit,uT_light,rtLight.texture); SetShaderValueTexture(shLit,uT_los,rtLos.texture);
    SetShaderValue(shLit,uT_res,res,SHADER_UNIFORM_VEC2); SetShaderValue(shLit,uT_losOn,&lo,SHADER_UNIFORM_FLOAT); SetShaderValue(shLit,uT_losMin,&losMin,SHADER_UNIFORM_FLOAT); SetShaderValue(shLit,uT_self,&selfLit,SHADER_UNIFORM_FLOAT);
}
static void drawTile(int cell,float x,float y){ float sx=(cell%28)*36+2, sy=(cell/28)*36+2; DrawTexturePro(texTiles,(Rectangle){sx,sy,32,32},(Rectangle){x,y,TS,TS},v2(0,0),0,WHITE); }
static void drawTileTurned(int cell,float x,float y,int turn){
    float sx=(cell%28)*36+2, sy=(cell/28)*36+2; float w=(turn&4)?-32.0f:32.0f;
    DrawTexturePro(texTiles,(Rectangle){sx,sy,w,32},(Rectangle){x+TS*0.5f,y+TS*0.5f,TS,TS},v2(TS*0.5f,TS*0.5f),(turn&3)*90.0f,WHITE); }
// Dark outline along every wall edge (thick and thin walls, not props), plus a faint light rim just inside it.
// Drawn from atlas cells during the wall pass, so it rides in the walls' batch (a separate pass cost ~0.5 ms on the Pi).
static void drawPart(int cell,Rectangle srcFrac,Rectangle dst);
static void drawWallOutlines(Rectangle view){
    float w=benchNoOutline?0:T.wall_outline; if(w<=0) return; const Rectangle mid={0.25f,0.25f,0.5f,0.5f};
    for(int i=0;i<nsegs;i++){ Seg *s=&segs[i];
        float x0=fminf(s->a.x,s->b.x), x1=fmaxf(s->a.x,s->b.x), y0=fminf(s->a.y,s->b.y), y1=fmaxf(s->a.y,s->b.y);
        if(x1<view.x-8||x0>view.x+view.width+8||y1<view.y-8||y0>view.y+view.height+8) continue;
        float mx=(x0+x1)*0.5f-s->nx*1.0f, my=(y0+y1)*0.5f-s->ny*1.0f;          // a point just inside the solid side
        int t=tileAt((int)floorf(mx/TS),(int)floorf(my/TS)); if(t!=T_WALL&&t!=T_TWALL) continue;
        if(s->ny!=0) drawPart(CELL_OUTLINE,mid,(Rectangle){x0-w*0.5f,y0-w*0.5f,x1-x0+w,w});
        else drawPart(CELL_OUTLINE,mid,(Rectangle){x0-w*0.5f,y0-w*0.5f,w,y1-y0+w});
        if(T.wall_rim>0){ float o=w*0.5f, k=0.8f;
            if(s->ny!=0){ float y=y0-s->ny*o-(s->ny>0?k:0); drawPart(CELL_RIM,mid,(Rectangle){x0,y,x1-x0,k}); }
            else { float x=x0-s->nx*o-(s->nx>0?k:0); drawPart(CELL_RIM,mid,(Rectangle){x,y0,k,y1-y0}); } } }
}
static int floorCell(int x,int y);
static void drawPart(int cell,Rectangle srcFrac,Rectangle dst){   // part of a cell, srcFrac in 0..1
    float sx=(cell%28)*36+2, sy=(cell/28)*36+2;
    DrawTexturePro(texTiles,(Rectangle){sx+srcFrac.x*32,sy+srcFrac.y*32,srcFrac.width*32,srcFrac.height*32},dst,v2(0,0),0,WHITE); }
// Floor under a thin wall: each quarter takes the floor of the room it faces, so floors change under the wall's middle.
static bool hasFloor(int x,int y){ int t=tileAt(x,y); return t!=T_WALL&&t!=T_TWALL&&x>=0&&y>=0&&x<MW&&y<MH; }
static void drawThinFloor(int tx,int ty){
    // Each quarter takes the floor of the room it faces: a wall running up/down splits left/right, one running
    // across splits top/bottom (same as doorways, so they line up), and corners take the inside of the corner.
    int m=twMask[ty][tx]; bool vert=(m&5)!=0, horiz=(m&10)!=0;
    for(int q=0;q<4;q++){ int dx=(q&1)?1:-1, dy=(q&2)?1:-1;
        int c[3][2];
        if(vert&&horiz){ c[0][0]=tx+dx; c[0][1]=ty+dy; c[1][0]=tx+dx; c[1][1]=ty; c[2][0]=tx; c[2][1]=ty+dy; }
        else if(vert){ c[0][0]=tx+dx; c[0][1]=ty; c[1][0]=tx+dx; c[1][1]=ty+dy; c[2][0]=tx; c[2][1]=ty+dy; }
        else { c[0][0]=tx; c[0][1]=ty+dy; c[1][0]=tx+dx; c[1][1]=ty+dy; c[2][0]=tx+dx; c[2][1]=ty; }
        int sx=tx, sy=ty; for(int k=0;k<3;k++) if(hasFloor(c[k][0],c[k][1])){ sx=c[k][0]; sy=c[k][1]; break; }
        float fx=(q&1)?0.5f:0, fy=(q&2)?0.5f:0;
        drawPart(floorCell(sx,sy),(Rectangle){fx,fy,0.5f,0.5f},(Rectangle){tx*TS+fx*TS,ty*TS+fy*TS,TS*0.5f,TS*0.5f}); }
}
// A doorway in a thin wall line, between rooms with different floors: split it along the wall line too,
// so the floor changes under the door, not at the tile edge. Returns false if this tile isn't one.
static bool nearThinWall(int x,int y,int dx,int dy){   // a thin wall within 4 tiles, running along this direction
    for(int k=1;k<=4;k++){ int px=x+dx*k, py=y+dy*k, t=tileAt(px,py);
        if(t==T_TWALL){ int m=twMask[py][px]; return dx? ((m&10)||!(m&5)) : ((m&5)||!(m&10)); }
        if(t!=T_FLOOR) return false; }
    return false; }
static bool drawDoorwayFloor(int x,int y){
    if(hasFloor(x,y-1)&&hasFloor(x,y+1)&&ftype[y-1][x]!=ftype[y+1][x]&&(nearThinWall(x,y,-1,0)||nearThinWall(x,y,1,0))){
        drawPart(floorCell(x,y-1),(Rectangle){0,0,1,0.5f},(Rectangle){x*TS,y*TS,TS,TS*0.5f});
        drawPart(floorCell(x,y+1),(Rectangle){0,0.5f,1,0.5f},(Rectangle){x*TS,y*TS+TS*0.5f,TS,TS*0.5f}); return true; }
    if(hasFloor(x-1,y)&&hasFloor(x+1,y)&&ftype[y][x-1]!=ftype[y][x+1]&&(nearThinWall(x,y,0,-1)||nearThinWall(x,y,0,1))){
        drawPart(floorCell(x-1,y),(Rectangle){0,0,0.5f,1},(Rectangle){x*TS,y*TS,TS*0.5f,TS});
        drawPart(floorCell(x+1,y),(Rectangle){0.5f,0,0.5f,1},(Rectangle){x*TS+TS*0.5f,y*TS,TS*0.5f,TS}); return true; }
    return false;
}
static void drawThinWall(int tx,int ty){
    const float B[4]={0,TW0,TW1,TS};
    for(int j=0;j<3;j++) for(int i=0;i<3;i++){ if(!blockSolid(tx,ty,i,j)) continue;
        Rectangle d={tx*TS+B[i],ty*TS+B[j],B[i+1]-B[i],B[j+1]-B[j]};
        bool openBelow = j<2 ? !blockSolid(tx,ty,i,j+1) : !blockSolid(tx,ty+1,i,0);
        Rectangle f={d.x/TS-floorf(d.x/TS),d.y/TS-floorf(d.y/TS),d.width/TS,d.height/TS};
        if(openBelow){ float h=d.height*0.55f;   // brick face on the bottom of a wall you look down at
            drawPart(CELL_WALL,f,(Rectangle){d.x,d.y,d.width,d.height-h});
            drawPart(CELL_FACE,(Rectangle){f.x,0.45f,f.width,0.55f},(Rectangle){d.x,d.y+d.height-h,d.width,h}); }
        else drawPart(CELL_WALL,f,d); }
}
static int floorCell(int x,int y){ int f=ftype[y][x]; if(f>=NFLOOR) f=F_CONCRETE; return f*8+(fvar[y][x]&7); }

static Vector2 torchPoly[2][3000], losPoly[2][5000]; static int torchN[2], losN[2];
static double tLightCPU, tSimCPU;

static void renderWorld(void){
    Camera2D c2={0}; c2.target=v2(cam.x+vfr(-shake,shake)*0.5f,cam.y+vfr(-shake,shake)*0.5f); c2.zoom=IW/(float)VW;
    if(probe){ gpuSync(); prT0=GetTime(); }
    double t0=GetTime();
    // dynamic lights: torches + muzzle flashes
    nLights=nStatic;
    for(int i=0;i<2;i++){ Player *P=&pl[i]; if(!P->torch) { torchN[i]=0; continue; }
        Light *L=&lights[nLights++]; memset(L,0,sizeof *L); L->p=P->p; L->r=300; L->col=(Vector3){1.0f,0.93f,0.78f}; L->cur=1.1f; L->kind=LK_TORCH;
        L->dir=v2(cosf(P->aim),sinf(P->aim)); L->cosO=cosf(0.52f); L->cosI=cosf(0.30f);
        torchN[i]=S.shadows?visPoly(P->p,300,3,torchPoly[i],3000):0; L->poly=torchPoly[i]; L->npoly=torchN[i]; }
    if(S.los){ float R=(float)VW*0.75f; for(int i=0;i<2;i++) losN[i]=visPoly(pl[i].p,R,5,losPoly[i],5000); }
    tLightCPU=GetTime()-t0;

    // light buffer
    litCount=shadowCount=0;
    Camera2D cl=c2; cl.zoom=S.halfLight?0.5f:1.0f;
    BeginTextureMode(rtLight); ClearBackground((Color){11,12,19,255});
    BeginMode2D(cl); BeginBlendMode(BLEND_ADDITIVE); BeginShaderMode(shLight);
    for(int i=0;i<nStatic;i++){ if(S.lightsMode==2) break; if(S.lightsMode==1&&(i&1)) continue; Light *L=&lights[i]; if(!lightVisible(L)) continue; drawLight(L,L->poly,L->npoly); }
    for(int i=0;i<MAXFL;i++) if(flashes[i].life>0){ Flash *f=&flashes[i]; Light L={0}; L.p=f->p; L.r=f->r; L.col=f->col; L.cur=f->inten*f->life/(float)f->maxLife; if(lightVisible(&L)) drawLight(&L,f->poly,f->n); }
    for(int i=0;i<MAXFIRE;i++) if(fires[i].on){ Fire *F=&fires[i]; Light L={0}; L.p=F->p; L.r=F->kind==FK_CRATE?170:110; L.col=(Vector3){1.0f,0.55f,0.2f};
        float k=clampf(F->life/F->maxLife*3,0,1); L.cur=(F->kind==FK_CRATE?0.95f:0.55f)*k*(0.75f+0.15f*sinf(simT*11+i)+0.1f*sinf(simT*27+i*3)); if(lightVisible(&L)) drawLight(&L,F->poly,F->n); }
    { int nb=0; for(int i=0;i<nz&&nb<24;i++){ Zombie *z=&zs[i]; if(z->dead||z->burn<=0) continue; Light L={0}; L.p=z->p; L.r=70; L.col=(Vector3){1.0f,0.5f,0.18f}; L.cur=0.9f+0.2f*sinf(simT*13+i); if(lightVisible(&L)){ drawLight(&L,NULL,0); nb++; } } }
    for(int i=0;i<32;i++) if(fuses[i].on){ Light L={0}; L.p=tc(fuses[i].tx,fuses[i].ty); L.r=90; L.col=(Vector3){1.0f,0.6f,0.25f}; L.cur=0.8f+0.4f*sinf(simT*30); if(lightVisible(&L)) drawLight(&L,NULL,0); }
    EndShaderMode();
    BeginShaderMode(shCone); for(int i=nStatic;i<nLights;i++) drawCone(&lights[i],lights[i].poly,lights[i].npoly); EndShaderMode();
    EndBlendMode();
    drawAO();   // soft shadow along walls, multiplied into the light: cheap at this resolution
    EndMode2D(); EndTextureMode();

    // line of sight
    BeginTextureMode(rtLos);
    if(S.los){ ClearBackground(BLACK); BeginMode2D(cl); BeginBlendMode(BLEND_ADDITIVE); for(int i=0;i<2;i++) fan(pl[i].p,losPoly[i],losN[i],WHITE); EndBlendMode(); EndMode2D(); }
    else ClearBackground(WHITE);
    EndTextureMode();

    if(probe){ gpuSync(); double t=GetTime(); prLight=t-prT0; prT0=t; }
    // scene
    BeginTextureMode(rtScene); ClearBackground(BLACK); BeginMode2D(c2);
    int x0=(int)(cam.x/TS)-1, y0=(int)(cam.y/TS)-1, x1=x0+VW/TS+3, y1=y0+VH/TS+3;
    if(x0<0)x0=0; if(y0<0)y0=0; if(x1>MW)x1=MW; if(y1>MH)y1=MH;
    BeginShaderMode(shLit); bindLit(0,0);
    for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++){ int t=tmap[y][x]; if(t==T_WALL) continue; if(t==T_TWALL) drawThinFloor(x,y); else if(!(levelMode&&drawDoorwayFloor(x,y))) drawTile(floorCell(x,y),x*TS,y*TS); }
    for(int k=0;k<2;k++) for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++) if(ovl[k][y][x]) drawTileTurned(ovl[k][y][x],x*TS,y*TS,ovlT[k][y][x]);
    for(int cy=(int)(cam.y/DCH);cy<=(int)((cam.y+VH)/DCH)&&cy<DCY;cy++) for(int cx=(int)(cam.x/DCH);cx<=(int)((cam.x+VW)/DCH)&&cx<DCX;cx++)
        if(decUsed[cy][cx]) DrawTexturePro(rtDec[cy][cx].texture,(Rectangle){0,0,DCH*DS,-DCH*DS},(Rectangle){(float)cx*DCH,(float)cy*DCH,DCH,DCH},v2(0,0),0,WHITE);
    for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++) if(deco[y][x]==1) drawTile(CELL_RUBBLE,x*TS,y*TS);

    rlDrawRenderBatchActive(); bindLit(clampf(T.wall_seen,0,1),0.16f+T.wall_glow);   // walls: their own glow, always readable
    for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++){ int t=tmap[y][x];
        if(t==T_WALL) drawTile((tileAt(x,y+1)!=T_WALL)?CELL_FACE:CELL_WALL,x*TS,y*TS);
        else if(t==T_TWALL) drawThinWall(x,y); }
    drawWallOutlines((Rectangle){x0*TS,y0*TS,(x1-x0)*TS,(y1-y0)*TS});   // same batch as the walls
    rlDrawRenderBatchActive(); bindLit(0.5f,0.16f);                                      // props: lit like the room
    for(int y=y0;y<y1;y++) for(int x=x0;x<x1;x++){ int t=tmap[y][x]; if(t==T_FLOOR||t==T_WALL||isStrip(t)) continue;
        if(t==T_XBARREL) drawTile(CELL_XBARREL,x*TS,y*TS);
        else drawTile(CELL_PROP+(t-T_CAB),x*TS,y*TS); }
    drawDoors();
    EndShaderMode();
    // sprites
    BeginShaderMode(shSpr);
    { float res[2]={(float)IW,(float)IH}; float lo=S.los?1.0f:0.0f, no=S.normals?1.0f:0.0f;
      SetShaderValueTexture(shSpr,uS_norm,texNrm); SetShaderValueTexture(shSpr,uS_light,rtLight.texture); SetShaderValueTexture(shSpr,uS_los,rtLos.texture);
      SetShaderValue(shSpr,uS_res,res,SHADER_UNIFORM_VEC2); SetShaderValue(shSpr,uS_losOn,&lo,SHADER_UNIFORM_FLOAT); SetShaderValue(shSpr,uS_normOn,&no,SHADER_UNIFORM_FLOAT); }
    for(int i=0;i<nz;i++){ Zombie *z=&zs[i]; if(z->dead) continue;
        if(z->p.x<cam.x-24||z->p.y<cam.y-24||z->p.x>cam.x+VW+24||z->p.y>cam.y+VH+24) continue;
        int f = z->attackT>0 ? 12+(z->attackT/4)%8 : ((int)z->anim)%12;
        drawAnim(A_zom[z->var],f,z->p,z->ang,1.0f,rotTint(z->ang,z->hit?0.8f:0)); }
    for(int i=0;i<2;i++){ Player *P=&pl[i]; if(P->out) continue;
        int w=P->weapon; Color tint=rotTint(P->aim,P->hurtT>8?0.7f:0);
        if(P->downed){   // on the floor: no legs, body low and dark, a slow crawl wobble (stand-in until there's a crawl animation)
            float wob=sinf(P->feetT*0.6f)*0.25f; Anim *A=A_body[i][w][0];
            drawAnim(A,0,P->p,P->aim+wob,0.92f,rotTint(P->aim+wob,P->hurtT>8?0.7f:0)); continue; }
        if(P->moving) drawAnim(A_feetWalk,(int)P->feetT,P->p,P->moveAng,1.0f,rotTint(P->moveAng,0));
        else drawAnim(A_feetIdle,0,P->p,P->aim,1.0f,rotTint(P->aim,0));
        Anim *A; int f;
        if(P->meleeT>0){ A=A_body[i][w][4]; f=(MELEE_T-P->meleeT)*A->frames/MELEE_T; }
        else if(P->reload>0){ A=A_body[i][w][3]; f=(int)((1-P->reload/(float)RELOAD(w))*A->frames); }
        else if(P->shootT>0){ A=A_body[i][w][2]; f=(6-P->shootT)/2; }
        else { A=A_body[i][w][P->moving?1:0]; f=(int)P->animT; }
        float hop= P->vaultT>0? 1.0f+0.22f*sinf(PI*(1-P->vaultT/(float)(P->vaultDur?P->vaultDur:22))) : 1.0f;   // stand-in until there's a vault animation
        drawAnim(A,f,P->p,P->aim,hop,tint); }
    EndShaderMode();
    // emissives
    BeginBlendMode(BLEND_ADDITIVE);
    for(int i=0;i<nStatic;i++){ Light *L=&lights[i]; if(!lightVisible(L)) continue; if(S.lightsMode==2||(S.lightsMode==1&&(i&1))) continue;
        float k=clampf(L->cur/L->inten,0,1.2f); Color c={(unsigned char)clampf(L->col.x*255*k,0,255),(unsigned char)clampf(L->col.y*255*k,0,255),(unsigned char)clampf(L->col.z*255*k,0,255),255};
        switch(L->kind){
        case LK_LAMP: DrawRectangle((int)L->p.x-2,(int)L->p.y-2,4,4,c); DrawRectangle((int)L->p.x-1,(int)L->p.y-1,2,2,(Color){255,255,255,(unsigned char)(200*k)}); break;
        case LK_NEON: DrawRectangle((int)L->p.x-16,(int)L->p.y-1,32,2,c); DrawRectangle((int)L->p.x-17,(int)L->p.y-2,34,4,(Color){c.r,c.g,c.b,90}); break;
        case LK_SCREEN: DrawRectangle((int)L->p.x-5,(int)L->p.y-7,10,4,c); break;
        case LK_FIRE: for(int f=0;f<5;f++){ float a=simT*7+f*1.7f; DrawRectangle((int)(L->p.x-3+2*sinf(a)+f%3),(int)(L->p.y-3+2*cosf(a*1.3f)),2,2,f<2?(Color){255,230,150,255}:(Color){255,120,40,220}); } break; }
    }
    for(int i=0;i<MAXTR;i++) if(tracers[i].life>0) DrawLineEx(tracers[i].a,tracers[i].b,0.6f,(Color){255,220,140,(unsigned char)(70*tracers[i].life)});
    for(int i=0;i<2;i++) if(pl[i].shootT>3){ Player *P=&pl[i]; Vector2 d={cosf(P->aim),sinf(P->aim)};
        Vector2 tip={P->p.x+d.x*(TIPX[P->weapon]+5)-d.y*TIPY[P->weapon],P->p.y+d.y*(TIPX[P->weapon]+5)+d.x*TIPY[P->weapon]};
        drawFx(192,0,64,64,tip,14,P->aim*RAD2DEG,WHITE); }
    EndBlendMode();
    drawFlames();
    // laser sights: a red beam from the muzzle to whatever it first touches
    if(S.lasers){ BeginBlendMode(BLEND_ADDITIVE);
        for(int i=0;i<2;i++){ Player *P=&pl[i]; if(P->reload>0||P->out||W[P->weapon].ammo==AM_NONE) continue; Vector2 d={cosf(P->aim),sinf(P->aim)};
            Vector2 tip={P->p.x+d.x*TIPX[P->weapon]-d.y*TIPY[P->weapon],P->p.y+d.y*TIPX[P->weapon]+d.x*TIPY[P->weapon]};
            float len=0; bool hitThing=false; { Vector2 b; if(firstBlock(P->p,tip,&b)){ tip=b; } }
            for(;len<320;len+=2){ Vector2 q={tip.x+d.x*len,tip.y+d.y*len}; int qx=(int)floorf(q.x/TS), qy=(int)floorf(q.y/TS);
                if(occlPx(q.x,q.y)||tileAt(qx,qy)==T_XBARREL){ hitThing=true; break; }
                bool hz=false; if(qx>=0&&qy>=0&&qx<MW&&qy<MH) for(int k=zhead[qy*MW+qx];k>=0;k=znext[k]){ Vector2 dd={zs[k].p.x-q.x,zs[k].p.y-q.y}; if(dd.x*dd.x+dd.y*dd.y<36){ hz=true; break; } }
                if(hz){ hitThing=true; break; } }
            Vector2 end={tip.x+d.x*len,tip.y+d.y*len};
            const int segs=6; for(int k=0;k<segs;k++){ float a0=k/(float)segs, a1=(k+1)/(float)segs;
                DrawLineEx(v2(tip.x+d.x*len*a0,tip.y+d.y*len*a0),v2(tip.x+d.x*len*a1,tip.y+d.y*len*a1),0.55f,(Color){255,30,25,(unsigned char)(150*(1-a0*0.7f))}); }
            if(hitThing){ drawFx(0,0,32,32,end,7,0,(Color){255,40,30,170}); DrawCircleV(end,0.9f,(Color){255,190,180,255}); } }
        EndBlendMode(); }
    // health bars above each player (screen-up, not rotated), coloured per player so you can tell who is who
    if(S.hpBars) for(int i=0;i<2;i++){ Player *P=&pl[i]; if(P->out) continue; float w=20, h=2.6f, x=P->p.x-w/2, y=P->p.y-17;
        Color pc = i==0 ? (Color){232,184,40,255} : (Color){70,150,235,255};
        float f=clampf(P->hp/(float)P->maxHp,0,1);
        DrawRectangleRounded((Rectangle){x-0.8f,y-0.8f,w+1.6f,h+1.6f},0.5f,4,(Color){8,8,10,210});
        DrawRectangleRounded((Rectangle){x,y,w*f,h},0.5f,4,pc);
        DrawRectangleRec((Rectangle){x,y,w*f,h*0.35f},(Color){255,255,255,60});
        DrawCircleV(v2(x-3.2f,y+h*0.5f),2.0f,(Color){8,8,10,210}); DrawCircleV(v2(x-3.2f,y+h*0.5f),1.3f,pc); }
    for(int i=0;i<MAXP;i++) if(parts[i].life>0) DrawRectangleV(parts[i].p,v2(1,1),(Color){120,14,16,255});
    EndMode2D(); EndTextureMode();

    if(probe){ gpuSync(); double t=GetTime(); prScene=t-prT0; prT0=t; }
    // bloom
    int BW=IW/4, BH=IH/4;
    BeginTextureMode(rtBloomA); ClearBackground(BLACK);
    if(S.bloom){ float tx[2]={1.0f/IW,1.0f/IH}; BeginShaderMode(shBright); SetShaderValue(shBright,uB_texel,tx,SHADER_UNIFORM_VEC2);
        DrawTexturePro(rtScene.texture,(Rectangle){0,0,(float)IW,-(float)IH},(Rectangle){0,0,(float)BW,(float)BH},v2(0,0),0,WHITE); EndShaderMode(); }
    EndTextureMode();
    if(S.bloom) for(int pass=0;pass<2;pass++){
        float d1[2]={1.0f/BW,0}, d2[2]={0,1.0f/BH};
        BeginTextureMode(rtBloomB); BeginShaderMode(shBlur); SetShaderValue(shBlur,uBl_dir,d1,SHADER_UNIFORM_VEC2);
        DrawTexturePro(rtBloomA.texture,(Rectangle){0,0,(float)BW,-(float)BH},(Rectangle){0,0,(float)BW,(float)BH},v2(0,0),0,WHITE); EndShaderMode(); EndTextureMode();
        BeginTextureMode(rtBloomA); BeginShaderMode(shBlur); SetShaderValue(shBlur,uBl_dir,d2,SHADER_UNIFORM_VEC2);
        DrawTexturePro(rtBloomB.texture,(Rectangle){0,0,(float)BW,-(float)BH},(Rectangle){0,0,(float)BW,(float)BH},v2(0,0),0,WHITE); EndShaderMode(); EndTextureMode();
    }
    if(probe){ gpuSync(); double t=GetTime(); prBloom=t-prT0; prT0=t; }
}
