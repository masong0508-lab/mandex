#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "bgr_rect.h"
#define N (400*240*3+128)
static uint8_t a[N],b[N];
static uint32_t state=0xe10259u;
static uint32_t next(void){state=state*1664525u+1013904223u;return state;}
static int range(int lo,int hi){return lo+(int)((next()>>8)%(unsigned)(hi-lo+1));}
static void paint(uint8_t *fb,int sw,int x,int y,int w,int h,uint32_t c,int fast){
    int x0=x<0?0:x,y0=y<0?0:y,x1=x+w>sw?sw:x+w,y1=y+h>240?240:y+h;
    if(x1<=x0||y1<=y0)return;
    if(fast){mx_n3ds_rect_fill(fb,240,x0,y0,x1,y1,c);return;}
    uint8_t blue=(uint8_t)c,g=(uint8_t)(c>>8),r=(uint8_t)(c>>16);
    for(int i=x0;i<x1;i++)for(int j=y0;j<y1;j++){
        uint8_t *p=fb+((size_t)i*240+239-j)*3;
        p[0]=blue;p[1]=g;p[2]=r;
    }
}
static void check(void){
    unsigned n=0;
    for(int sw=320;sw<=400;sw+=80){
        memset(a,0xa5,sizeof a);memset(b,0xa5,sizeof b);
        for(int i=0;i<14000;i++){
            int x=range(-60,sw+60),y=range(-60,300),w=range(-2,150),h=range(-2,110);
            if(i%8==0){w=range(1,12);h=range(1,12);}
            if(i%17==0){x=range(-12,3);y=range(235,245);}
            if(i%67==0){x=y=0;w=sw;h=240;}
            uint32_t c=next();paint(a+64,sw,x,y,w,h,c,0);paint(b+64,sw,x,y,w,h,c,1);
            assert(!memcmp(a,b,sizeof a));++n;
        }
        for(int i=0;i<64;i++){assert(b[i]==0xa5);assert(b[64+sw*240*3+i]==0xa5);}
    }
    printf("N3_RECT_PASS scenes=%u screens=2 guards=ok\n",n);
}
struct Op{int x,y,w,h;uint32_t c;};
static struct Op ops[4096];
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000.+t.tv_nsec/1e6;}
static uint32_t hashes[4];
static double bench(int fast,int kind){
    state=123456;for(unsigned i=0;i<sizeof ops/sizeof *ops;i++){
        int w,h;
        if(kind==0){w=range(1,8);h=range(1,8);}else if(kind==1){w=range(10,24);h=range(8,24);}else if(kind==2){w=range(24,150);h=range(8,100);}else {w=range(1,32);h=range(1,32);if(i%97==0){w=350;h=210;}}
        ops[i]=(struct Op){range(-8,395),range(-8,235),w,h,next()};
    }
    memset(a,0x43,sizeof a);double t=now();
    for(int k=0;k<4;k++)for(unsigned i=0;i<sizeof ops/sizeof *ops;i++){
        struct Op p=ops[i];paint(a+64,400,p.x,p.y,p.w,p.h,p.c,fast);
    }
    double elapsed=now()-t;uint32_t hash=2166136261u;for(unsigned i=0;i<sizeof a;i++)hash=(hash^a[i])*16777619u;
    if(fast)assert(hash==hashes[kind]);else hashes[kind]=hash;
    return elapsed;
}
int main(int argc,char **argv){(void)argv;check();if(argc>1)for(int kind=0;kind<4;kind++)for(int rep=0;rep<6;rep++){double x,y;if(rep&1){y=bench(1,kind);x=bench(0,kind);}else{x=bench(0,kind);y=bench(1,kind);}printf("N3_RECT_BENCH kind=%d old=%.3f new=%.3f hash=%08x\n",kind,x,y,hashes[kind]);}return 0;}
