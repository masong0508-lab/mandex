/* Compare the stable deferred-link row scan, the new prefilter and
   an independent full-grid traversal. Synthetic data includes stale
   hot flags in empty cells, directional breaks and a hot floor row. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "mx_wob_candidate.h"
enum {MX_COLS=120,MX_ROWS=60,N=MX_COLS*MX_ROWS};
typedef struct{uint8_t grid[N],brk[N],hot[N];} World;
typedef struct{uint16_t act[N];uint8_t nb[N],x[N],y[N];int count;} Result;
static uint16_t occ_i[N];static uint8_t row_hot[MX_ROWS];
static unsigned long long probes[2];
static inline int links(const World*w,int i,int x,int y){
    uint8_t bk=w->brk[i],nb=0;
    if(x+1<MX_COLS&&!(bk&1)&&w->grid[i+1])nb|=1;
    if(x>0&&!(bk&2)&&w->grid[i-1])nb|=2;
    if(!(bk&4)&&w->grid[i+MX_COLS])nb|=4;
    if(y>0&&!(bk&8)&&w->grid[i-MX_COLS])nb|=8;
    return nb;
}
static inline int active(const World*w,int i,int nb){
    return w->hot[i]||((nb&1)&&w->hot[i+1])||((nb&2)&&w->hot[i-1])||
           ((nb&4)&&w->hot[i+MX_COLS])||((nb&8)&&w->hot[i-MX_COLS]);
}
static void scan(const World*w,Result*r,int fast){
    int no=0,n=0;uint16_t row_end[MX_ROWS-1];memset(row_hot,0,sizeof row_hot);
    for(int y=0;y<MX_ROWS-1;y++){
        unsigned any_hot=0;const uint8_t *row=&w->grid[y*MX_COLS];
        for(int x0=0;x0<MX_COLS;x0+=4){
            uint32_t q;memcpy(&q,row+x0,4);if(!q)continue;
            for(int x=x0;x<x0+4;x++){
                if(!row[x])continue;
                int i=y*MX_COLS+x;any_hot|=w->hot[i];occ_i[no++]=(uint16_t)i;
            }
        }
        row_end[y]=(uint16_t)no;row_hot[y]=(uint8_t)any_hot;
    }
    for(int y=0,k=0;y<MX_ROWS-1;y++){
        const int base=y*MX_COLS,end=row_end[y];
        if(y<MX_ROWS-2&&!(row_hot[y]||row_hot[y+1]||(y>0&&row_hot[y-1]))){k=end;continue;}
        for(;k<end;k++){
            int i=occ_i[k];
            if(fast&&!mx_wob_candidate(w->hot,i,i-base,y,MX_COLS))continue;
            int nb=links(w,i,i-base,y);probes[fast]++;
            if(!active(w,i,nb))continue;
            r->act[n]=(uint16_t)i;r->nb[n]=(uint8_t)nb;r->x[n]=(uint8_t)(i-base);r->y[n]=(uint8_t)y;n++;
        }
    }
    r->count=n;
}
static void oracle(const World*w,Result*r){
    int n=0;
    for(int y=0;y<MX_ROWS-1;y++)for(int x=0;x<MX_COLS;x++){
        int i=y*MX_COLS+x;if(!w->grid[i])continue;
        int nb=links(w,i,x,y);if(!active(w,i,nb))continue;
        r->act[n]=(uint16_t)i;r->nb[n]=(uint8_t)nb;r->x[n]=(uint8_t)x;r->y[n]=(uint8_t)y;n++;
    }
    r->count=n;
}
static void same(const Result*a,const Result*b){
    assert(a->count==b->count);
    assert(!memcmp(a->act,b->act,a->count*sizeof *a->act));
    assert(!memcmp(a->nb,b->nb,a->count));
    assert(!memcmp(a->x,b->x,a->count));assert(!memcmp(a->y,b->y,a->count));
}
static uint32_t seed=7312;
static unsigned rnd(void){seed=1664525u*seed+1013904223u;return seed>>16;}
int main(void){
    static World w;static Result a,b,c;unsigned long long entries=0;
    for(int f=0;f<2048;f++){
        int mode=f%4,hotrow=f%58;
        for(int y=0;y<MX_ROWS;y++)for(int x=0;x<MX_COLS;x++){
            int i=y*MX_COLS+x;
            w.grid[i]=rnd()%100<(unsigned)(10+f%90);w.brk[i]=rnd()&15;
            w.hot[i]=mode==0?0:mode==1?(y==hotrow&&rnd()%3==0):mode==2?(rnd()%30==0):rnd()%2;
        }
        scan(&w,&a,0);scan(&w,&b,1);oracle(&w,&c);
        same(&a,&b);same(&b,&c);entries+=(unsigned)b.count;
    }
    assert(probes[1]<=probes[0]);
    printf("WOB_CANDIDATE_PASS fixtures=2048 active_entries=%llu link_probes_before=%llu after=%llu reduction=%.2f%%\n",
           entries,probes[0],probes[1],100.0*(1-(double)probes[1]/probes[0]));
    return 0;
}
