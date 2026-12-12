#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "../core/ragdoll.h"
static uint32_t seed=0x9c72a91bu;
static unsigned next(void){seed=1664525u*seed+1013904223u;return seed>>16;}
static int range(int lo,int hi){return lo+(int)(next()%(unsigned)(hi-lo+1));}
static void check_math(void){
    unsigned n=0;
    for(int rest=64;rest<=176;rest+=16)for(int x=-768;x<=768;x+=8)for(int y=-2048;y<=2048;y+=16){
        int len=gh_r_norm(x,y),cx,cy;
        gh_r_correction(x,y,len,rest,&cx,&cy);
        assert(cx==(len?x*(len-rest)/len:0));assert(cy==(len?y*(len-rest)/len:0));++n;
    }
    printf("RAGDOLL_MATH_PASS correction_cases=%u\n",n);
}
static void check_ticks(void){
    unsigned count=0;
    for(int f=0;f<1024;f++){
        GhRagdoll a={0},b={0},c={0};
        gh_r_hit(&a,range(-50,50),range(-50,50));
        /* Stress coincident and axis-aligned joints, including an overlap
           with the anchored hip. All coordinates remain in solver bounds. */
        if(f%4==0)for(int i=1;i<GH_R_COUNT;i++){a.j[i].x=0;a.j[i].y=(int16_t)(-16*(i%3));}
        memcpy(&b,&a,sizeof a);memcpy(&c,&a,sizeof a);
        for(int k=0;k<96;k++){
            int x=range(-6,6),y=range(-5,5),floor=range(-4,84);
            if(k%19==0){int vx=range(-40,40),vy=range(-40,40);gh_r_hit(&a,vx,vy);gh_r_hit(&b,vx,vy);gh_r_hit(&c,vx,vy);}
            gh_r_tick_impl(&a,x,y,floor,0);gh_r_tick_impl(&b,x,y,floor,1);gh_r_tick_impl(&c,x,y,floor,2);
            assert(!memcmp(&a,&b,sizeof a)&&!memcmp(&a,&c,sizeof a));++count;
        }
    }
    printf("RAGDOLL_TICK_PASS ticks=%u\n",count);
}
static double ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec*1000.+t.tv_nsec/1000000.;}
static unsigned hash_ref;
__attribute__((noinline)) static void old_tick(GhRagdoll *r,int x,int y,int floor){gh_r_tick_impl(r,x,y,floor,2);}
__attribute__((noinline)) static void new_tick(GhRagdoll *r,int x,int y,int floor){gh_r_tick_impl(r,x,y,floor,0);}
static double bench(int mode){
    seed=0x34569;unsigned hash=0;double start=ms();
    for(int f=0;f<2500;f++){
        GhRagdoll r={0};gh_r_hit(&r,range(-30,30),range(-30,30));
        for(int k=0;k<36;k++){
            int x=range(-4,4),y=range(-4,4),floor=f%4==0?0:32;
            if(mode==2)old_tick(&r,x,y,floor);else new_tick(&r,x,y,floor);
            hash=hash*31u+(unsigned)r.j[k%GH_R_COUNT].x;
        }
    }
    double elapsed=ms()-start;if(mode==2)hash_ref=hash;else assert(hash==hash_ref);return elapsed;
}
int main(int argc,char **argv){
    (void)argv;check_math();check_ticks();
    if(argc>1)for(int i=0;i<6;i++){
        double a,b;if(i&1){b=bench(0);a=bench(2);}else{a=bench(2);b=bench(0);}
        printf("RAGDOLL_BENCH old=%.3f new=%.3f ms hash=%08x\n",a,b,hash_ref);
    }
    return 0;
}
