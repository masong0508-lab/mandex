#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <time.h>
#include "mx_ds_rot_bounds.h"
static uint32_t seed=0x819347a2u;
static unsigned rnd(void){seed=1664525u*seed+1013904223u;return seed>>16;}
static int pick(int a,int b){return a+(int)(rnd()%(unsigned)(b-a+1));}
typedef struct {int w,h,ax,ay,inv,sn,cs,ss,st,bx,by,rx,ry,bcx,bcy,rcx,rcy,br,rr,x,y,rad;} F;
static F cases[4096];
static uint8_t fb[256*192+64],ref[256*192+64];
static unsigned long long visited[2],painted[2];
static void draw(const F *f,uint8_t *buf,int fast){
 int l=-f->rad,r=f->rad,t=l,b=r;
 if(l< -f->x)l=-f->x;if(r>255-f->x)r=255-f->x;
 if(t< -f->y)t=-f->y;if(b>191-f->y)b=191-f->y;
 if(fast)mx_ds_rot_bounds(f->w,f->h,f->ax,f->ay,f->inv,f->sn,f->cs,f->ss,f->st,abs(f->bx)+abs(f->rx),abs(f->by)+abs(f->ry),&l,&r,&t,&b);
 int b2=f->br*f->br,r2=f->rr*f->rr,binv=65536/b2,rinv=65536/r2;
 for(int j=t;j<=b;j++)for(int i=l;i<=r;i++){
    visited[fast]++;
    int dx=i,dy=j,ex=i-f->bcx,ey=j-f->bcy,d2=ex*ex+ey*ey;
    if(d2<b2){int wg=256-((d2*binv)>>8);dx-=(f->bx*wg)>>8;dy-=(f->by*wg)>>8;}
    ex=i-f->rcx;ey=j-f->rcy;d2=ex*ex+ey*ey;
    if(d2<r2){int wg=256-((d2*rinv)>>8);dx-=(f->rx*wg)>>8;dy-=(f->ry*wg)>>8;}
    if(f->ss!=256)dx=dx*256/f->ss;if(f->st!=256)dy=dy*256/f->st;
    int u=((dx*f->cs+dy*f->sn)>>12)+f->ax,v=((dy*f->cs-dx*f->sn)>>12)+f->ay;
    if(u<0||v<0)continue;
    int sx=(u*f->inv)>>12,sy=(v*f->inv)>>12;
    if(sx>=f->w||sy>=f->h)continue;
    painted[fast]++;buf[(f->y+j)*256+f->x+i]=(uint8_t)(1+(sx*17+sy*11)%254);
 }
}
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000.+t.tv_nsec/1e6;}
int main(int argc,char **argv){(void)argv;
 for(int k=0;k<4096;k++){
    F *f=&cases[k];int p=2+k%3;f->w=pick(18,118);f->h=pick(22,130);int dw=f->w*p/4,dh=f->h*p/4;
    f->ax=pick(0,dw-1);f->ay=pick(0,dh-1);f->inv=16384/p;
    double a=6.283185307179586*(k%1024)/1024.;f->sn=(int)(sin(a)*4096);f->cs=(int)(cos(a)*4096);
    if(k%19==0){f->sn/=2;f->cs/=2;} /* unsupported trig pairs fall back */
    f->ss=k%4?pick(220,292):256;f->st=k%4?pick(220,292):256;
    f->bx=k%3?pick(-5,5):0;f->by=k%3?pick(-5,5):0;f->rx=k%3?pick(-5,5):0;f->ry=k%3?pick(-5,5):0;
    f->bcx=pick(-dw,dw);f->bcy=pick(-dh,dh);f->rcx=pick(-dw,dw);f->rcy=pick(-dh,dh);f->br=pick(2,24);f->rr=pick(2,24);
    f->x=pick(-70,326);f->y=pick(-70,262);
    int x=f->ax>dw-f->ax?f->ax:dw-f->ax,y=f->ay>dh-f->ay?f->ay:dh-f->ay;f->rad=(int)ceil(sqrt((double)x*x+(double)y*y))+9;
    memset(fb,0x75,sizeof fb);memset(ref,0x75,sizeof ref);draw(f,ref+32,0);draw(f,fb+32,1);
    if(memcmp(fb,ref,sizeof fb)){fprintf(stderr,"ROT_BOUNDS_FAIL fixture=%d\n",k);return 1;}
 }
 assert(painted[0]==painted[1]);printf("ROT_BOUNDS_PASS fixtures=4096 before=%llu after=%llu accepted=%llu reduction=%.2f%%\n",visited[0],visited[1],painted[0],100.0*(1.0-(double)visited[1]/visited[0]));
 if(argc>1)for(int k=0;k<6;k++){double v[2];for(int n=0;n<2;n++){int m=(n+k)%2;double t=now();for(int i=0;i<512;i++)draw(&cases[i],fb+32,m);v[m]=now()-t;}printf("bench before %.3f after %.3f\n",v[0],v[1]);}
 return 0;
}
