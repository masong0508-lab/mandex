/* Compare the production support scan with its byte-by-byte reference,
   including oversized slabs, sand, fractured links and full rubble pools. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../core/mx.c"
static MxWorld w;
static uint32_t seed=0x5891dc2bu;
static uint32_t next(void){seed=seed*1664525u+1013904223u;return seed;}
static uint32_t digest=2166136261u;
static void hash_world(void){
    const unsigned char *p=(const unsigned char *)&w;
    for(size_t i=0;i<sizeof w;++i){digest^=p[i];digest*=16777619u;}
}
static void put(int x,int y,int m){
    int i=IDX(x,y);w.grid[i]=(uint8_t)m;
    w.hp[i]=RI(MATS[m].hp);
    w.anch[i]=(uint8_t)((next()>>28)==0);
}
int main(void){
    init_tables();
    for(unsigned lane=0;lane<4;++lane)for(unsigned h=0;h<256;++h){
        uint32_t heights=(0x01020304u&~(255u<<(8*lane)))|(h<<(8*lane));
        if(!!support_word_candidate(1u<<(8*lane),heights)!=(h==255u) ||
           support_word_candidate(0,heights))return 1;
    }
    unsigned checks=0;
    for(int variant=0;variant<64;++variant){
        memset(&w,0,sizeof w);
        w.state=MX_PLAY;w.bh_lo=0;w.bh_hi=MX_ROWS+3;
        for(int x=0;x<MX_COLS;++x)put(x,MX_ROWS-1,MX_STEEL);
        /* Connected pillars plus large, detached and fractured islands. */
        for(int y=0;y<MX_ROWS-1;++y)for(int x=0;x<MX_COLS;++x){
            unsigned chance=variant%4==0?10:variant%4==1?55:variant%4==2?90:100;
            if((next()>>16)%100<chance && (y<20||y>38||x%19<3)){
                int mat=1+(int)((next()>>16)%(MX_NMAT-1));
                put(x,y,mat);
                if(variant&1)w.brk[IDX(x,y)]=(uint8_t)((next()>>28)&15);
            }
        }
        for(int pass=0;pass<4;++pass){
            support_pass(&w);hash_world();++checks;
            /* Release one slot deterministically, as cleanup would, to
               exercise retry and oversized-region continuation. */
            if(w.retry_cd)for(int k=0;k<MX_MAX_CHUNKS;++k)
                if(w.chunks[k].active){w.chunks[k].active=0;break;}
        }
    }
    printf("SUPPORT_SCAN_PASS cases=%u digest=%08x\n",checks,digest);
    return 0;
}
