#include "../core/market.h"
#include <assert.h>
#include <stdio.h>
static GhState s;
const GhState *gh_state(void){return &s;}
const char *gh_prompt(void){return "Move or press USE to leave";}
static unsigned crop(int x,int y,int w,int h){
    unsigned a=2166136261u;
    for(int j=y;j<y+h;j++)for(int i=x;i<x+w;i++)
        a=(a^gh_pixels()[j*256+i])*16777619u;
    return a;
}
static void motion(int start,int count,int step,int x,int y,int w,int h,int minimum){
    unsigned hashes[300];int unique=0;
    for(int k=0;k<count;k++){
        s.bench_ticks=GH_BENCH_TOTAL-start-k*step;
        gh_draw();unsigned a=crop(x,y,w,h);int duplicate=0;
        for(int j=0;j<unique;j++)duplicate|=hashes[j]==a;
        if(!duplicate)hashes[unique++]=a;
    }
    printf("t%d x%d distinct %d/%d\n",start,x,unique,count);
    assert(unique>=minimum);
}
int main(void){
    s.area=GH_BATH;
    for(int b=0;b<=1;b++){
        s.bath_bare=b;
        motion(71,10,5,78,70,105,73,6);
        motion(540,240,1,84,91,36,40,75);
        motion(540,240,1,136,91,36,40,75);
        motion(540,240,1,118,91,20,34,40);
        motion(851,12,8,90,57,90,58,9);
        motion(800,110,3,98,89,69,47,50);
    }
}
