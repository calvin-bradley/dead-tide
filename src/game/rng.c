// DEAD TIDE: rng (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ rng
static unsigned int rs = 0x9E3779B9u;
static unsigned int rnd(void){ rs ^= rs<<13; rs ^= rs>>17; rs ^= rs<<5; return rs; }
static float frnd(void){ return (rnd()&0xFFFFFF)/16777216.0f; }
static float frange(float a,float b){ return a+(b-a)*frnd(); }
static unsigned int ms = 1234567u;
static unsigned int mrnd(void){ ms ^= ms<<13; ms ^= ms>>17; ms ^= ms<<5; return ms; }
static float hn(int x,int y,int s){
    unsigned int h = (unsigned)x*374761393u + (unsigned)y*668265263u + (unsigned)s*2246822519u;
    h = (h^(h>>13))*1274126177u; return ((h^(h>>16))&0xffff)/65535.0f;
}
static float clampf(float v,float a,float b){ return v<a?a:(v>b?b:v); }
static float lenv(Vector2 v){ return sqrtf(v.x*v.x+v.y*v.y); }
static Vector2 v2(float x,float y){ Vector2 r={x,y}; return r; }
