#define _POSIX_C_SOURCE 200809L
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <assert.h>
#include "mx_support_flood.h"
enum { C=120,R=60,N=C*R,Q=8192 };
static const struct { int hp;float density;int lim;float other[6]; } mats[9]={{0,0,0,{0}},{20,.6,6,{0}},{40,1,9,{0}},{85,1.6,14,{0}},{5,.5,2,{0}},{8,.8,2,{0}},{150,2,16,{0}},{60,.7,8,{0}},{12,1.4,8,{0}}};
typedef struct{uint8_t grid[N],hb[N],anch[N],brk[N];uint16_t queue[Q];} World;
static World initial[64],a,b,original;
static unsigned long long pops[2],edges[2],gridreads[2],limreads[2];
static inline unsigned border(int i,int x){return (x==C-1?1u:0u)|(x==0?2u:0u)|(i>=(R-1)*C?4u:0u)|(i<C?8u:0u);}
static inline unsigned flood(World *w,int fast,int count){
 memset(w->hb,255,sizeof w->hb);unsigned head=0,tail=0;
 static const int off[4]={1,-1,C,-C};
 uint8_t limits[9];for(int m=0;m<9;m++)limits[m]=(uint8_t)mats[m].lim;
 for(int x=0;x<C;x++){int i=(R-1)*C+x;if(w->grid[i]){w->hb[i]=0;w->queue[tail++&8191]=(uint16_t)i;}}
 while(head!=tail){
   int i=w->queue[head++&8191],x=i%C,h=w->hb[i];
   unsigned blocked=border(i,x)|w->brk[i];
   if(count)pops[fast]++;
   for(int d=0;d<4;d++){
      if(blocked&(1u<<d))continue;
      int j=i+off[d],nh=d==3?0:h+1;
      if(count){edges[fast]++;if(fast){if(nh<w->hb[j]){gridreads[1]++;if(w->grid[j]&&nh)limreads[1]++;}}else{gridreads[0]++;if(w->grid[j]&&nh<w->hb[j])limreads[0]++;}}
      if(fast){tail=mx_support_relax(w->grid,w->hb,w->anch,limits,w->queue,head,tail,j,(unsigned)nh);}
      else{int m=w->grid[j];if(!m)continue;if(nh<w->hb[j]&&nh<=mats[m].lim+(w->anch[j]?8:0)&&tail-head<8191u){w->hb[j]=(uint8_t)nh;w->queue[tail++&8191u]=(uint16_t)j;}}
   }
 }
 return tail;
}
static unsigned flood_new(World *w){
 memset(w->hb,255,sizeof w->hb);uint8_t limits[9];for(int m=0;m<9;m++)limits[m]=(uint8_t)mats[m].lim;
 return mx_support_flood(w->hb,w->grid,w->anch,w->brk,w->queue,limits,C,R);
}
static uint32_t seed=0x5891dc2b;static unsigned rnd(void){seed=seed*1664525u+1013904223u;return seed>>16;}
static void make(World*w,int f){memset(w,0,sizeof *w);int density=(f%4==0?10:f%4==1?55:f%4==2?90:100);for(int y=0;y<R;y++)for(int x=0;x<C;x++){int i=y*C+x;int shape=(f/4)%4;int present=y==R-1||(rnd()%100<(unsigned)density&&(shape==0||(shape==1&&(y<20||y>38||x%19<3))||(shape==2&&(x%11<5||y%9<2))||(shape==3&&(x%9<2||y%8<2))));if(present)w->grid[i]=1+rnd()%8;w->anch[i]=(rnd()%8==0);if(f&16)w->brk[i]=(uint8_t)(rnd()&15);}}
static double now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000.+t.tv_nsec/1e6;}
static unsigned check_relax(void){
 static uint16_t queue[Q];uint8_t grid[1],hb[1],anch[1],limits[9];
 unsigned cases=0;for(int m=0;m<9;m++)limits[m]=(uint8_t)mats[m].lim;
 for(unsigned m=0;m<9;m++)for(unsigned h=0;h<256;h++)for(unsigned nh=0;nh<=26;nh++)for(unsigned a=0;a<2;a++)for(unsigned state=0;state<4;state++){
   unsigned head=8100,tail=head+(state==0?0:state==1?100:state==2?8190:8191),slot=tail&8191u;
   grid[0]=(uint8_t)m;hb[0]=(uint8_t)h;anch[0]=(uint8_t)a;queue[slot]=0xabcd;
   int accept=m&&nh<h&&nh<=(unsigned)(mats[m].lim+(a?8:0))&&tail-head<8191u;
   unsigned t=mx_support_relax(grid,hb,anch,limits,queue,head,tail,0,nh);
   assert(t==tail+(unsigned)accept&&hb[0]==(accept?nh:h)&&queue[slot]==(accept?0:0xabcd));cases++;
 }
 return cases;
}
static unsigned check_hash;
static double bench(int fast,int family){double t=now();unsigned hash=0;for(int rep=0;rep<20;rep++)for(int f=0;f<64;f++){if(family>=0&&f%4!=family)continue;memcpy(&a,&initial[f],sizeof a);hash=hash*31+(fast?flood_new(&a):flood(&a,0,0));hash^=a.hb[(f*53+rep)%N];}double dur=now()-t;if(fast)assert(hash==check_hash);else check_hash=hash;return dur;}
int main(int argc,char**argv){(void)argv;printf("SUPPORT_RELAX_PASS cases=%u\n",check_relax());for(int f=0;f<256;f++){make(&original,f);for(int i=0;i<Q;i++)original.queue[i]=(uint16_t)(i*31+f);a=original;b=original;unsigned x=flood(&a,0,1),y=flood(&b,1,1);assert(x==y&&!memcmp(&a,&b,sizeof a));b=original;y=flood_new(&b);assert(x==y&&!memcmp(&a,&b,sizeof a));}assert(pops[0]==pops[1]&&edges[0]==edges[1]);printf("PASS fixtures=256 pops=%llu edges=%llu grid=%llu->%llu limit=%llu->%llu\n",pops[0],edges[0],gridreads[0],gridreads[1],limreads[0],limreads[1]);if(argc>1){for(int f=0;f<64;f++)make(&initial[f],f);for(int fam=-1;fam<4;fam++)for(int rep=0;rep<6;rep++){double x,y;if(rep&1){y=bench(1,fam);x=bench(0,fam);}else{x=bench(0,fam);y=bench(1,fam);}printf("fam %d old %.3f new %.3f\n",fam,x,y);}}return 0;}
