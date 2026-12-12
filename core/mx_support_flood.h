#ifndef MX_SUPPORT_FLOOD_H
#define MX_SUPPORT_FLOOD_H
#include <stdint.h>
/* Destination heights and occupancy are live. A zero-height upward
   relaxation is legal for every nonempty material, even unanchored. */
static inline unsigned mx_support_relax(const uint8_t *grid,uint8_t *hb,
                    const uint8_t *anch,const uint8_t *limits,uint16_t *queue,
                    unsigned head,unsigned tail,int j,unsigned nh){
    if(nh>=hb[j])return tail;
    unsigned m=grid[j];
    if(!m)return tail;
    if(nh){
        unsigned limit=limits[m];
        if(nh>limit && (nh>limit+8u || !anch[j]))return tail;
    }
    if(tail-head>=8191u)return tail;
    hb[j]=(uint8_t)nh;
    queue[tail++&8191u]=(uint16_t)j;
    return tail;
}
static inline unsigned mx_support_flood(uint8_t *hb,const uint8_t *grid,const uint8_t *anch,const uint8_t *brk,uint16_t *queue,const uint8_t *limits,int cols,int rows){
    unsigned head=0,tail=0;
    const int floor=(rows-1)*cols;
    for(int i=floor;i<floor+cols;i++)if(grid[i]){hb[i]=0;queue[tail++&8191u]=(uint16_t)i;}
    while(head!=tail){
        int i=queue[head++&8191u],x=i%cols;
        unsigned h=(unsigned)hb[i]+1u,blocked=brk[i]|
          (x==cols-1?1u:0u)|(x==0?2u:0u)|(i>=floor?4u:0u)|(i<cols?8u:0u);
        if(!(blocked&1u))tail=mx_support_relax(grid,hb,anch,limits,queue,head,tail,i+1,h);
        if(!(blocked&2u))tail=mx_support_relax(grid,hb,anch,limits,queue,head,tail,i-1,h);
        if(!(blocked&4u))tail=mx_support_relax(grid,hb,anch,limits,queue,head,tail,i+cols,h);
        if(!(blocked&8u))tail=mx_support_relax(grid,hb,anch,limits,queue,head,tail,i-cols,0);
    }
    return tail;
}

#endif
