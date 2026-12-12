#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#include <time.h>
#include "../core/stroke_spans.h"
enum {W=256,H=192};
static uint16_t a[W*H+32],b[W*H+32];
static inline void span(uint16_t *dst,int n,uint16_t c){
    if(n>=8){uint32_t pair=(uint32_t)c|((uint32_t)c<<16);if((uintptr_t)dst&2u){*dst++=c;--n;}while(n>=8){void *p=__builtin_assume_aligned(dst,4);__builtin_memcpy(p,&pair,4);__builtin_memcpy((uint16_t*)p+2,&pair,4);__builtin_memcpy((uint16_t*)p+4,&pair,4);__builtin_memcpy((uint16_t*)p+6,&pair,4);dst+=8;n-=8;}while(n>=2){__builtin_memcpy(__builtin_assume_aligned(dst,4),&pair,4);dst+=2;n-=2;}}while(n-->0)*dst++=c;
}
static inline void rect(uint16_t *fb,int x,int y,int w,int h,uint16_t c){int right=x+w,bottom=y+h;if(x<0)x=0;if(y<0)y=0;if(right>W)right=W;if(bottom>H)bottom=H;if(x>=right||y>=bottom)return;for(int j=y;j<bottom;j++)span(fb+j*W+x,right-x,c);}
static void ref(uint16_t *fb,int x,int y,int tx,int ty,int size,uint16_t c){
    int left=x<tx?x:tx,right=x>tx?x:tx,top=y<ty?y:ty,bottom=y>ty?y:ty,half=size/2;
    if(size<=0||right-half+size<=0||left-half>=W||bottom-half+size<=0||top-half>=H)return;
    if(x==tx||y==ty){int lx=left-half,ly=top-half,dx=right-left,dy=bottom-top;if(size<=2)rect(fb,lx,ly,size+dx,size+dy,c);else{rect(fb,lx+1,ly,size-2+dx,size+dy,c);rect(fb,lx,ly+1,size+dx,size-2+dy,c);}return;}
    int dx=abs(tx-x),sx=x<tx?1:-1,dy=-abs(ty-y),sy=y<ty?1:-1,err=dx+dy;for(;;){int l=x-size/2,t=y-size/2;if(size<=2)rect(fb,l,t,size,size,c);else{rect(fb,l+1,t,size-2,size,c);rect(fb,l,t+1,size,size-2,c);}if(x==tx&&y==ty)return;int e=2*err;if(e>=dy){err+=dy;x+=sx;}if(e<=dx){err+=dx;y+=sy;}}}
static void fast(uint16_t *fb,int x,int y,int tx,int ty,int size,uint16_t c){
    int left=x<tx?x:tx,right=x>tx?x:tx,top=y<ty?y:ty,bottom=y>ty?y:ty,half=size/2;
    if(size<=0||right-half+size<=0||left-half>=W||bottom-half+size<=0||top-half>=H)return;
    if(size<8||x==tx||y==ty||((right-left)<4&&(bottom-top)<4)){ref(fb,x,y,tx,ty,size,c);return;}
    int first=(y<ty?y:ty)-size/2,end=(y>ty?y:ty)-size/2+size;if(first<0)first=0;if(end>H)end=H;if(first>=end)return;int16_t lo[H],hi[H];gh_stroke_spans(x,y,tx,ty,size,W,first,end,lo,hi);for(int j=first;j<end;j++)if(lo[j]<hi[j])span(fb+j*W+lo[j],hi[j]-lo[j],c);}
static uint32_t rng=0x123765;static unsigned next(void){rng=rng*1664525+1013904223;return rng>>8;}static int r(int lo,int hi){return lo+(int)(next()%(unsigned)(hi-lo+1));}
struct Op{int x,y,tx,ty,s;uint16_t c;};static struct Op ops[8192];
static double ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000.+t.tv_nsec/1e6;}
static uint32_t want;
static double bench(int mode,int size){rng=523;for(int i=0;i<8192;i++){int x=r(-15,270),y=r(-15,205);ops[i]=(struct Op){x,y,x+r(-45,45),y+r(-45,45),size?size:r(3,20),(uint16_t)next()};}memset(a,0x75,sizeof a);double t=ms();for(int k=0;k<4;k++)for(int i=0;i<8192;i++){struct Op p=ops[i];if(mode)fast(a+16,p.x,p.y,p.tx,p.ty,p.s,p.c);else ref(a+16,p.x,p.y,p.tx,p.ty,p.s,p.c);}double elapsed=ms()-t;uint32_t hash=2166136261u;for(unsigned j=0;j<sizeof a/sizeof *a;j++)hash=(hash^a[j])*16777619u;if(mode)assert(hash==want);else want=hash;return elapsed;}
int main(int argc,char **argv){(void)argv;unsigned checks=0;for(int size=3;size<=24;size++)for(int k=0;k<512;k++){int x=r(-60,316),y=r(-60,252),tx=x+r(-100,100),ty=y+r(-100,100);if(k%7==0)x=tx;if(k%11==0)y=ty;uint16_t c=(uint16_t)next();memset(a,0x75,sizeof a);memset(b,0x75,sizeof b);ref(a+16,x,y,tx,ty,size,c);fast(b+16,x,y,tx,ty,size,c);assert(!memcmp(a,b,sizeof a));checks++;}printf("STROKE_SPANS_PASS cases=%u\n",checks);if(argc>1){for(int size=3;size<=20;size+=(size==3?2:size==5?3:size==8?4:8)){for(int i=0;i<6;i++){double a0,a1;if(i&1){a1=bench(1,size);a0=bench(0,size);}else{a0=bench(0,size);a1=bench(1,size);}printf("size=%d old=%.3f new=%.3f\n",size,a0,a1);}}}return 0;}
