#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <time.h>
enum {C_SKY0=1,C_CLOUD=17,C_RED2=32,C_WHITE=33,C_GOLD2=42,C_SHADOW=62,C_CITY2=112,C_FENCE=117,C_FENCE2=118};
#include "mx_ds_facade_tile.h"
static uint8_t a[256*192+64],b[256*192+64];
static void rect(uint8_t *b,int x,int y,int w,int h,int c){int r=x+w,z=y+h;if(x<0)x=0;if(y<0)y=0;if(r>256)r=256;if(z>192)z=192;if(x>=r||y>=z)return;for(int j=y;j<z;j++)memset(b+j*256+x,c,(size_t)(r-x));}
static inline void nc(uint8_t *b,int x,int y,int w,int h,int c){for(int j=0;j<h;j++)memset(b+(y+j)*256+x,c,(size_t)w);}
static void old(uint8_t *b,int x,int y,int p,int w,int h,int glass){
 int full=x>=2&&y>=2&&x+w+p-p/2<=256&&y+h+3<=192;
#define DRAW(...) do{if(full)nc(__VA_ARGS__);else rect(__VA_ARGS__);}while(0)
 DRAW(b,x-2,y-2,w+4,h+4,C_SHADOW);DRAW(b,x-1,y-1,w+2,h+2,C_FENCE);DRAW(b,x,y,w,h,glass);DRAW(b,x+1,y+1,w/3,h/3,C_CLOUD);DRAW(b,x+1,y+h-2,w-2,1,C_CITY2);DRAW(b,x+w/2,y,2,h,C_WHITE);DRAW(b,x,y+h/2,w,2,C_WHITE);DRAW(b,x-p/2,y+h+1,w+p,2,C_FENCE2);DRAW(b,x,y+2,1,h-3,C_RED2);DRAW(b,x+w-1,y+2,1,h-3,C_RED2);
#undef DRAW
}
static const int glasses[]={C_GOLD2,C_CITY2,C_SKY0+9};
static const int xs[]={-30,-19,-15,-3,-2,-1,0,1,2,3,17,64,121,235,239,240,247,252,254,255,256,275};
static const int ys[]={-30,-19,-15,-3,-2,-1,0,1,2,3,17,64,121,170,173,180,184,188,190,191,192,215};
static uint32_t rng=19;
static unsigned rnd(void){rng=rng*1664525u+1013904223u;return rng;}
static double tm(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1e3+t.tv_nsec/1e6;}
static uint32_t baseline;
static double bench(int fast){memset(a,63,sizeof a);rng=200;double t=tm();for(int i=0;i<250000;i++){int p=3+(rnd()>>31),w=p*(3+(rnd()>>31)),h=p*(3+(rnd()>>31)),g=glasses[(rnd()>>16)%3],x=(rnd()>>16)%240,y=(rnd()>>16)%176;if(fast)mx_ds_facade_blit(a+32,x,y,p,w,h,g);else old(a+32,x,y,p,w,h,g);}double elapsed=tm()-t;uint32_t hash=0;for(unsigned i=0;i<sizeof a;i++)hash=hash*31+a[i];if(fast)assert(hash==baseline);else baseline=hash;return elapsed;}
int main(void){unsigned count=0;for(int p=3;p<=4;p++)for(int wc=3;wc<=4;wc++)for(int hc=3;hc<=4;hc++)for(unsigned g=0;g<3;g++)for(unsigned i=0;i<sizeof xs/sizeof *xs;i++)for(unsigned j=0;j<sizeof ys/sizeof *ys;j++){memset(a,0x75,sizeof a);memset(b,0x75,sizeof b);old(a+32,xs[i],ys[j],p,p*wc,p*hc,glasses[g]);assert(mx_ds_facade_blit(b+32,xs[i],ys[j],p,p*wc,p*hc,glasses[g]));if(memcmp(a,b,sizeof a)){fprintf(stderr,"mismatch %d %d %d %d %d %d\n",p,wc,hc,glasses[g],xs[i],ys[j]);return 1;}count++;}printf("FACADE_TILE_PASS cases=%u\n",count);
for(int rep=0;rep<6;rep++){double x,y;if(rep&1){y=bench(1);x=bench(0);}else{x=bench(0);y=bench(1);}printf("old %.3f ms atlas %.3f ms\n",x,y);}
return 0;}
