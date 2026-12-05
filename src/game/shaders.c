// DEAD TIDE: shaders (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ shaders (GLSL ES 1.00)
static const char *VS_LIGHT =
"#version 100\n"
"attribute vec3 vertexPosition; attribute vec2 vertexTexCoord; attribute vec4 vertexColor; uniform mat4 mvp;\n"
"varying vec2 vRel; varying vec4 vCol; varying float vRad;\n"
"void main(){ vRel=vertexPosition.xy-vertexTexCoord; vCol=vertexColor; vRad=vertexPosition.z; gl_Position=mvp*vec4(vertexPosition.xy,0.0,1.0); }\n";
#define FS_PREC "#version 100\n#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n"
static const char *FS_LIGHT = FS_PREC
"varying vec2 vRel; varying vec4 vCol; varying float vRad;\n"
"void main(){ float d=length(vRel); float a=clamp(1.0-d/vRad,0.0,1.0); a=a*a*(0.6+0.4*a); gl_FragColor=vec4(vCol.rgb*a,1.0); }\n";
static const char *FS_CONE = FS_PREC
"varying vec2 vRel; varying vec4 vCol; varying float vRad; uniform vec2 ldir; uniform float cosO, cosI;\n"
"void main(){ float d=length(vRel); float a=clamp(1.0-d/vRad,0.0,1.0); a=a*a*(0.6+0.4*a);\n"
" float c=dot(vRel/max(d,0.001),ldir); float cone=smoothstep(cosO,cosI,c); cone=max(cone,clamp(1.0-d/30.0,0.0,1.0)*0.35);\n"
" gl_FragColor=vec4(vCol.rgb*a*cone,1.0); }\n";

static const char *FS_LIT =
"#version 100\nprecision mediump float;\n"
"varying vec2 fragTexCoord; varying vec4 fragColor;\n"
"uniform sampler2D texture0; uniform sampler2D texLight; uniform sampler2D texLos; uniform vec2 res; uniform float losOn, losMin, selfLit;\n"
"void main(){ vec4 a=texture2D(texture0,fragTexCoord); if(a.a<0.02) discard; vec2 uv=gl_FragCoord.xy/res;\n"
" vec3 L=texture2D(texLight,uv).rgb*2.0+selfLit; vec3 col=a.rgb*L;\n"
" float seen=max(mix(1.0,smoothstep(0.2,0.7,texture2D(texLos,uv).r),losOn),losMin);\n"
" float lum=dot(a.rgb,vec3(0.3,0.59,0.11)); vec3 mem=vec3(dot(col,vec3(0.3,0.59,0.11)))*vec3(0.55,0.62,0.85)*0.3+vec3(lum)*vec3(0.08,0.09,0.13);\n"
" gl_FragColor=vec4(mix(mem,col,seen),a.a); }\n";

static const char *FS_SPR =
"#version 100\nprecision mediump float;\n"
"varying vec2 fragTexCoord; varying vec4 fragColor;\n"
"uniform sampler2D texture0; uniform sampler2D texNorm; uniform sampler2D texLight; uniform sampler2D texLos; uniform vec2 res; uniform float losOn, normalOn;\n"
"float lu(vec2 uv){ return dot(texture2D(texLight,uv).rgb,vec3(0.3,0.5,0.2)); }\n"
"void main(){ vec4 a=texture2D(texture0,fragTexCoord); if(a.a<0.5) discard; vec2 uv=gl_FragCoord.xy/res; vec2 o=3.0/res;\n"
" vec3 L=texture2D(texLight,uv).rgb*2.0; vec3 n=texture2D(texNorm,fragTexCoord).rgb*2.0-1.0;\n"
" vec2 g=vec2(lu(uv+vec2(o.x,0.0))-lu(uv-vec2(o.x,0.0)), lu(uv+vec2(0.0,o.y))-lu(uv-vec2(0.0,o.y)));\n"
" vec2 cs=fragColor.rg*2.0-1.0; vec2 nw=vec2(n.x*cs.x-n.y*cs.y, n.x*cs.y+n.y*cs.x); nw.y=-nw.y;\n"
" float side=max(dot(nw,g/(length(g)+0.0001)),0.0)*clamp(length(g)*14.0,0.0,1.0);\n"
" vec3 col=mix(a.rgb*L, a.rgb*L*(0.45+0.55*n.z) + a.rgb*L*side*1.6, normalOn);\n"
" col=mix(col, vec3(1.0,0.85,0.75)*(0.5+L*0.5), fragColor.b);\n"
" float seen=mix(1.0,smoothstep(0.25,0.6,texture2D(texLos,uv).r),losOn);\n"
" gl_FragColor=vec4(col,seen*fragColor.a); }\n";

static const char *FS_BRIGHT =
"#version 100\nprecision mediump float;\nvarying vec2 fragTexCoord; uniform sampler2D texture0; uniform vec2 texel;\n"
"void main(){ vec3 c=texture2D(texture0,fragTexCoord+texel*vec2(-1.0,-1.0)).rgb+texture2D(texture0,fragTexCoord+texel*vec2(1.0,-1.0)).rgb\n"
" +texture2D(texture0,fragTexCoord+texel*vec2(-1.0,1.0)).rgb+texture2D(texture0,fragTexCoord+texel*vec2(1.0,1.0)).rgb; c*=0.25;\n"
" float m=max(c.r,max(c.g,c.b)); gl_FragColor=vec4(c*smoothstep(0.55,1.0,m)*1.4,1.0); }\n";

static const char *FS_BLUR =
"#version 100\nprecision mediump float;\nvarying vec2 fragTexCoord; uniform sampler2D texture0; uniform vec2 dir;\n"
"void main(){ vec3 c=texture2D(texture0,fragTexCoord).rgb*0.227;\n"
" c+=(texture2D(texture0,fragTexCoord+dir*1.385).rgb+texture2D(texture0,fragTexCoord-dir*1.385).rgb)*0.316;\n"
" c+=(texture2D(texture0,fragTexCoord+dir*3.231).rgb+texture2D(texture0,fragTexCoord-dir*3.231).rgb)*0.070;\n"
" gl_FragColor=vec4(c,1.0); }\n";

static const char *FS_FINAL =
"#version 100\nprecision mediump float;\nvarying vec2 fragTexCoord; uniform sampler2D texture0; uniform sampler2D texBloom; uniform float bloomOn, grainOn, t;\n"
"float h(vec2 p){ return fract(sin(dot(p,vec2(12.9898,78.233)))*43758.5453); }\n"
"void main(){ vec3 c=texture2D(texture0,fragTexCoord).rgb + texture2D(texBloom,fragTexCoord).rgb*1.3*bloomOn;\n"
" vec2 d=fragTexCoord-0.5; c*=1.0-dot(d,d)*0.9;\n"
" c+=(h(floor(gl_FragCoord.xy/3.0)+t)-0.5)*0.045*grainOn;\n"
" gl_FragColor=vec4(c,1.0); }\n";

static const char *FS_POST =
"#version 100\nprecision mediump float;\nvarying vec2 fragTexCoord; uniform sampler2D texture0; uniform sampler2D texBloom; uniform sampler2D texNoise; uniform float bloomOn, grainOn; uniform vec2 noiseOfs;\n"
"void main(){ vec3 c=texture2D(texture0,fragTexCoord).rgb + texture2D(texBloom,fragTexCoord).rgb*1.3*bloomOn;\n"
" vec2 d=fragTexCoord-0.5; c*=1.0-dot(d,d)*0.9;\n"
" c+=(texture2D(texNoise,gl_FragCoord.xy*(1.0/192.0)+noiseOfs).r-0.5)*0.045*grainOn;\n"
" gl_FragColor=vec4(c,1.0); }\n";
static Shader shLight, shCone, shLit, shSpr, shBright, shBlur, shFinal, shPost; static Texture2D texNoise; static int uP_bloom,uP_noise,uP_bloomOn,uP_grainOn,uP_ofs;
static int uC_dir,uC_cosO,uC_cosI;
static int uT_light,uT_los,uT_res,uT_losOn,uT_losMin,uT_self;
static int uS_norm,uS_light,uS_los,uS_res,uS_losOn,uS_normOn;
static int uB_texel,uBl_dir,uF_bloom,uF_bloomOn,uF_grainOn,uF_t;

static RenderTexture2D rtLight, rtLos, rtScene, rtBloomA, rtBloomB, rtPost;
// The decal layer (blood, bodies, scorch marks) is split into 512x512 chunks. The Pi's GPU works in tiles and has to
// load and store a whole render target every time we draw into it, so stamping into one 3072x1792 texture cost
// ~40 MB of memory traffic per frame. Now only the chunks that actually get a stamp are touched.
#define DCH 256
#define DCX ((WORLD_W+DCH-1)/DCH)
#define DCY ((WORLD_H+DCH-1)/DCH)
static RenderTexture2D rtDec[DCY][DCX]; static bool decUsed[DCY][DCX];   // chunks never stamped are skipped when drawing
static void makeTargets(void){
    if(rtScene.id){ UnloadRenderTexture(rtLight); UnloadRenderTexture(rtLos); UnloadRenderTexture(rtScene); UnloadRenderTexture(rtBloomA); UnloadRenderTexture(rtBloomB); UnloadRenderTexture(rtPost); }
    IW=RESW[S.resIdx]; IH=RESH[S.resIdx];
    int lw=S.halfLight?VW/2:VW, lh=S.halfLight?VH/2:VH;
    rtLight=LoadRenderTexture(lw,lh); rtLos=LoadRenderTexture(lw,lh); rtScene=LoadRenderTexture(IW,IH);
    rtBloomA=LoadRenderTexture(IW/4,IH/4); rtBloomB=LoadRenderTexture(IW/4,IH/4);
    SetTextureFilter(rtLight.texture,TEXTURE_FILTER_BILINEAR); SetTextureFilter(rtLos.texture,TEXTURE_FILTER_BILINEAR);
    SetTextureFilter(rtScene.texture,TEXTURE_FILTER_POINT); rtPost=LoadRenderTexture(IW,IH); SetTextureFilter(rtPost.texture,TEXTURE_FILTER_POINT);
    SetTextureFilter(rtBloomA.texture,TEXTURE_FILTER_BILINEAR); SetTextureFilter(rtBloomB.texture,TEXTURE_FILTER_BILINEAR);
}
