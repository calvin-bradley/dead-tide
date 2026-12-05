import math, random, glob
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
import os
_ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
P=os.path.join(_ROOT,'art-src','Survivor_Spine','images')+'/'
S=os.path.join(_ROOT,'art-src','Top_Down_Survivor')+'/'
def L(n): return Image.open(P+n+'.png').convert('RGBA')

def recolor(im, col, keep_dark=40, contrast=0.9, seed=0, grime=0.25):
    a=np.array(im).astype(np.float32)
    rgb=a[...,:3]; al=a[...,3]
    lum=rgb@np.array([0.3,0.59,0.11])
    inside=al>10
    if inside.sum()==0: return im
    lo,hi=np.percentile(lum[inside],[10,95]); rel=np.clip((lum-lo)/max(hi-lo,1),0,1)
    rng=np.random.default_rng(seed)
    noise=rng.random(lum.shape); 
    noise=np.array(Image.fromarray((noise*255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(2))).astype(np.float32)/255
    shade=(1-contrast)+contrast*rel*1.15
    shade*= (1-grime)+grime*2*noise
    out=np.array(col,np.float32)[None,None,:]*shade[...,None]
    dark=lum<keep_dark
    out[dark]=rgb[dark]*0.8
    a[...,:3]=np.clip(out,0,255)
    return Image.fromarray(a.astype(np.uint8))

def blood(im, n, seed, size=(4,12)):
    rng=random.Random(seed); a=im.copy(); d=ImageDraw.Draw(a)
    bb=im.getbbox(); al=np.array(im)[...,3]
    for i in range(n):
        for t in range(30):
            x=rng.randint(bb[0],bb[2]-1); y=rng.randint(bb[1],bb[3]-1)
            if al[y,x]>200: break
        r=rng.uniform(*size); c=(rng.randint(52,82),rng.randint(6,12),rng.randint(8,14),255)
        for k in range(4):
            ox,oy=rng.uniform(-r,r)*0.8,rng.uniform(-r,r)*0.8; rr=r*rng.uniform(0.3,0.7)
            d.ellipse([x+ox-rr,y+oy-rr,x+ox+rr,y+oy+rr],fill=c)
    # clip to original alpha, keep outline
    A=np.array(a); A[...,3]=np.minimum(A[...,3],al); O=np.array(im)
    lum=O[...,:3]@np.array([0.3,0.59,0.11]); dark=lum<35; A[dark]=O[dark]
    return Image.fromarray(A)

def paste(canvas, part, anchor_in_part, at, ang):
    # rotate part about anchor point, paste so anchor lands at 'at'
    w,h=part.size; big=Image.new('RGBA',(w*3,h*3),(0,0,0,0)); big.alpha_composite(part,(w,h))
    ax,ay=anchor_in_part[0]+w, anchor_in_part[1]+h
    r=big.rotate(-ang, resample=Image.BICUBIC, center=(ax,ay))
    canvas.alpha_composite(r,(int(round(at[0]-ax)),int(round(at[1]-ay))))

SHIRTS=[(92,104,74),(120,52,50),(62,78,112),(150,140,118),(70,70,70)]
SKIN=(122,136,98); SKIN2=(104,112,92)

def make_parts(v):
    shirt=SHIRTS[v%len(SHIRTS)]; sk=SKIN if v%2==0 else SKIN2
    torso=blood(recolor(L('torso'),shirt,seed=v,contrast=0.7),6+v,v*11)
    arm=recolor(L('arm'),[c*0.92 for c in shirt],seed=v+1)
    fore=recolor(L('forearm'),sk if v%3==0 else [c*0.85 for c in shirt],seed=v+2)
    hand=blood(recolor(L('hand_grab_ammo'),sk,seed=v+3,grime=0.35),2,v*7,(3,6))
    head=recolor(L('head'),(56,54,46) if v%2 else (70,62,50),keep_dark=30,seed=v+4,contrast=0.8)
    # skin-tone face/ears: tint warm pixels of the original head greenish
    H=np.array(L('head')).astype(np.float32); hd=np.array(head).astype(np.float32)
    warm=(H[...,0]>H[...,2]+40)&(H[...,3]>100)&(H[...,0]>120)
    hd[warm,:3]=np.array(sk)*1.1
    head=blood(Image.fromarray(hd.astype(np.uint8)),3,v*5,(3,8))
    return dict(torso=torso,arm=arm,fore=fore,hand=hand,head=head)

FEET=sorted(glob.glob(S+'feet/walk/*.png'),key=lambda s:int(s.split('_')[-1].split('.')[0]))
FEET=[Image.open(f).convert('RGBA') for f in FEET]

def render(parts, t, attack=0.0, feet=True, C=170):
    cv=Image.new('RGBA',(C*2,C*2),(0,0,0,0)); cx=cy=C
    if feet:
        fi=FEET[int(t*20)%20]; fi=recolor(fi,(52,48,44),seed=1)
        cv.alpha_composite(fi,(cx-80-14,cy-62))
    sway=math.sin(t*2*math.pi)*4
    for side in (-1,1):
        ph=t*2*math.pi+(0 if side>0 else math.pi)
        lunge=attack*22
        sx,sy=cx-6+lunge*0.6+3*math.sin(ph), cy+side*(52-attack*6)
        a1=side*-8+math.sin(ph)*7*(1-attack)+sway - side*attack*10
        paste(cv,parts['arm'],(14,35),(sx,sy),a1)
        ex=sx+math.cos(math.radians(a1))*62; ey=sy+math.sin(math.radians(a1))*62
        a2=a1+side*-6*(1-attack)+math.sin(ph+1)*6*(1-attack)
        paste(cv,parts['fore'],(4,32),(ex,ey),a2)
        hx=ex+math.cos(math.radians(a2))*48; hy=ey+math.sin(math.radians(a2))*48
        paste(cv,parts['hand'],(14,36),(hx,hy),a2+side*10)
    paste(cv,parts['torso'],(46,98),(cx-8+attack*8,cy),sway)
    paste(cv,parts['head'],(47,48),(cx+2+attack*16,cy),sway*1.8+math.sin(t*4*math.pi)*3)
    return cv

def corpse(parts, seed):
    rng=random.Random(seed); C=170
    cv=Image.new('RGBA',(C*2,C*2),(0,0,0,0)); cx=cy=C
    for side in (-1,1):
        a=side*rng.uniform(30,100)
        paste(cv,parts['arm'],(14,35),(cx-10,cy+side*50),a)
        ex=cx-10+math.cos(math.radians(a))*62; ey=cy+side*50+math.sin(math.radians(a))*62
        a2=a+rng.uniform(-40,40); paste(cv,parts['fore'],(4,32),(ex,ey),a2)
        paste(cv,parts['hand'],(14,36),(ex+math.cos(math.radians(a2))*48,ey+math.sin(math.radians(a2))*48),a2)
    paste(cv,parts['torso'],(46,98),(cx-10,cy),rng.uniform(-10,10))
    paste(cv,parts['head'],(47,48),(cx+34,cy+rng.uniform(-10,10)),rng.uniform(-40,40))
    a=np.array(cv).astype(np.float32); a[...,:3]*=0.8; cv=Image.fromarray(a.astype(np.uint8))
    return cv

if __name__=='__main__':
    parts=[make_parts(v) for v in range(4)]
    row=[render(parts[v],i/8) for v in range(2) for i in range(0,8,2)]+[render(parts[2],0,attack=1.0),corpse(parts[3],3)]
    W=sum(r.width for r in row); im=Image.new('RGBA',(W,row[0].height),(80,82,90,255)); x=0
    for r in row: im.alpha_composite(r,(x,0)); x+=r.width
    im.save('zombie_preview.png')
