#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#ifdef FIXED
 typedef int32_t real;
 #define RI(i) ((real)(i)*4096)
 static inline real rdiv(real a,real b){return b?(real)(((int64_t)a*4096)/b):0;}
 static real rsqrt(real a){if(a<=0)return 0;uint64_t v=(uint64_t)a<<12,r=0,bit=(uint64_t)1<<62;while(bit>v)bit>>=2;while(bit){if(v>=r+bit){v-=r+bit;r=(r>>1)+bit;}else r>>=1;bit>>=2;}return (real)r;}
#else
 typedef float real;
 #define RI(i) ((real)(i))
 static inline real rdiv(real a,real b){return b?a/b:0;}
 static real rsqrt(real a){return a>0?sqrtf(a):0;}
#endif
#include "mx_wob_falloff.h"
int main(void){unsigned checks=0;for(int rep=0;rep<1000;rep++)for(int r=0;r<=14;r++){const real *tab=mx_wob_falloff(r);assert(!!tab==(r==2||r==4||r==5||r==6));if(tab)for(int d=0;d<=r*r;d++){real ref=RI(1)-rdiv(rsqrt(RI(d)),RI(r+1));assert(!memcmp(tab+d,&ref,sizeof ref));checks++;}}printf("WOB_FALLOFF_PASS comparisons=%u\n",checks);}
