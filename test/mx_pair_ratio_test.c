#include <stdint.h>
#include <stdio.h>
#include <assert.h>
static unsigned calls;
static inline int32_t divide(int32_t n,int32_t d){++calls;return d?(int32_t)(((int64_t)n*4096)/d):0;}
#define MX_PAIR_RATIO_DIV divide
#include "mx_pair_ratio.h"
#undef MX_PAIR_RATIO_DIV
static uint32_t seed=0x42e178u;
static unsigned rnd(void){seed=seed*1664525u+1013904223u;return seed;}
int main(void){
 unsigned comparisons=0,old=0;
 for(unsigned f=0;f<1024;++f){
   int32_t mass[48],ma=1+(int32_t)(rnd()%20000000u);
   for(int i=0;i<48;++i)mass[i]=1+(int32_t)(rnd()%20000000u);
   MxPairRatioCache c={0};int last=-1;
   for(unsigned i=0;i<512;++i){
     unsigned p=f%4==0?(i&3u):f%4==1?((i&3u)*4u):f%4==2?(rnd()%48u):((i/8u)&3u);
     const MxPairRatio *s=mx_pair_ratio_cached(&c,p,ma,mass[p]);
     int32_t sum=ma+mass[p];
     assert(s->a==(int32_t)(((int64_t)mass[p]*4096)/sum));
     assert(s->b==(int32_t)(((int64_t)ma*4096)/sum));
     if(last!=(int)p)old+=2;
     last=(int)p;++comparisons;
   }
 }
 assert(calls<=old);
 printf("MX_PAIR_RATIO_PASS contacts=%u single_cache_divisions=%u tagged_cache_divisions=%u\n",comparisons,old,calls);
 return 0;
}
