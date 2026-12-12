#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <math.h>
#include <time.h>
static unsigned long long divides,roots;
#ifdef FIXED
 typedef int32_t real;
 #define RI(i) ((real)(i)*4096)
 #define R(x) ((real)((x)*4096.0+((x)<0?-.5:.5)))
 static inline real rdiv(real a,real b){divides++;return b?(real)(((int64_t)a*4096)/b):0;}
 static inline real rmul(real a,real b){return (real)(((int64_t)a*b)>>12);}
 static real rsqrt(real a){roots++;if(a<=0)return 0;uint64_t v=(uint64_t)a<<12,r=0,bit=(uint64_t)1<<62;while(bit>v)bit>>=2;while(bit){if(v>=r+bit){v-=r+bit;r=(r>>1)+bit;}else r>>=1;bit>>=2;}return (real)r;}
#else
 typedef float real;
 #define RI(i) ((real)(i))
 #define R(x) ((real)(x))
 static inline real rdiv(real a,real b){divides++;return b?a/b:0;}
 static inline real rmul(real a,real b){return a*b;}
 static real rsqrt(real a){roots++;return a>0?sqrtf(a):0;}
#endif
#include "mx_radial_cache.h"
static MxRadialSample reference(int x,int y){int d2=x*x+y*y;real d=rsqrt(RI(d2));return (MxRadialSample){RI(1)-rdiv(d,RI(15)),d2?rdiv(RI(x),d):0,d2?rdiv(RI(y),d):-RI(1)};}
static uint32_t seed=0x78b01fc2u;
static unsigned rnd(void){seed=1664525u*seed+1013904223u;return seed;}
static unsigned checksum;
static void check(void){unsigned n=0,damage=0;for(int rep=0;rep<512;rep++){
    const real *f=mx_damage_falloff7(7);assert(f&&mx_damage_falloff7(6)==0);
    real power=R(95)+(real)(rnd()%200);
    for(int j=-7;j<=7;j++)for(int i=-7;i<=7;i++){int d2=i*i+j*j;if(d2>49)continue;real a=rmul(power,RI(1)-rdiv(rsqrt(RI(d2)),RI(7))),b=rmul(power,f[d2]);if(d2==0){a+=rmul(power,R(.25));b+=rmul(power,R(.25));}assert(!memcmp(&a,&b,sizeof a));damage++;}
    real speed=R(26)+(real)(rnd()%200);
    for(int j=-14;j<=14;j++)for(int i=-14;i<=14;i++){if(i*i+j*j>196)continue;MxRadialSample a=reference(i,j),b=mx_wob_radial14(i,j);assert(!memcmp(&a,&b,sizeof a));real av=rmul(speed,a.falloff),bv=rmul(speed,b.falloff);real ax=rmul(a.x,av),ay=rmul(a.y,av),bx=rmul(b.x,bv),by=rmul(b.y,bv);assert(!memcmp(&ax,&bx,sizeof ax)&&!memcmp(&ay,&by,sizeof ay));n++;}
 }printf("RADIAL_CACHE_PASS damage=%u spring=%u\n",damage,n);}
static double now_ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000.+t.tv_nsec/1000000.;}
static double bench(int fast,int count){double start=now_ms();unsigned hash=0;divides=roots=0;for(int k=0;k<count;k++){
   real speed=R(26)+(real)(k%200);const real *f=fast?mx_damage_falloff7(7):0;
   for(int j=-7;j<=7;j++)for(int i=-7;i<=7;i++){int d2=i*i+j*j;if(d2>49)continue;real p=rmul(R(95),f?f[d2]:RI(1)-rdiv(rsqrt(RI(d2)),RI(7)));if(!d2)p+=rmul(R(95),R(.25));uint32_t q;memcpy(&q,&p,4);hash=hash*31+q;}
   for(int j=-14;j<=14;j++)for(int i=-14;i<=14;i++){if(i*i+j*j>196)continue;MxRadialSample s=fast?mx_wob_radial14(i,j):reference(i,j);real v=rmul(speed,s.falloff),x=rmul(s.x,v),y=rmul(s.y,v);uint32_t a,b;memcpy(&a,&x,4);memcpy(&b,&y,4);hash=hash*31+a;hash=hash*31+b;}
 }double elapsed=now_ms()-start;printf("RADIAL_BENCH mode=%d ms=%.3f divides=%llu roots=%llu hash=%08x\n",fast,elapsed,divides,roots,hash);if(fast)assert(hash==checksum);else checksum=hash;return elapsed;}
int main(void){check();double ref=0,fast=0;for(int i=0;i<6;i++){if(!(i&1)){ref+=bench(0,3000);fast+=bench(1,3000);}else{fast+=bench(1,3000);ref+=bench(0,3000);}}printf("RADIAL_BENCH_TOTAL ref=%.3f fast=%.3f reduction=%.2f%%\n",ref,fast,100*(ref-fast)/ref);return 0;}
