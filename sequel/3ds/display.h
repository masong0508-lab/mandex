#ifndef GH_3DS_DISPLAY_H
#define GH_3DS_DISPLAY_H

#include "../core/market.h"
#include <string.h>

static inline uint16_t rgb565(uint16_t c)
{
    unsigned green = c >> 5 & 31;
    return (uint16_t)((c & 31) << 11 | green << 6 |
                      (green >> 4) << 5 | (c >> 10 & 31));
}

/* Convert two independent RGB555 lanes with four word masks. memcpy
   avoids aliasing/alignment assumptions and preserves native lane order. */
static inline uint32_t rgb565_pair(uint32_t c)
{
    return ((c&0x001f001fu)<<11)|((c&0x03e003e0u)<<1)|
           ((c&0x02000200u)>>4)|((c&0x7c007c00u)>>10);
}
static inline void row565(uint16_t *p,const uint16_t *a,int off,int duplicate)
{
    uint32_t lo,hi;uint16_t c[4];
    memcpy(&lo,a,sizeof lo);memcpy(&hi,a+2,sizeof hi);
    lo=rgb565_pair(lo);hi=rgb565_pair(hi);
    memcpy(c,&lo,sizeof lo);memcpy(c+2,&hi,sizeof hi);
    p[-off]=p[240-off]=c[0];p[480-off]=c[1];p[720-off]=c[2];p[960-off]=c[3];
    if(duplicate){p[-1]=p[239]=c[0];p[479]=c[1];p[719]=c[2];p[959]=c[3];}
}

/* Project each four-by-four source tile onto five-by-five LCD pixels.
   libctru lays out a column contiguously, starting at the bottom. */
static void fill_3ds_image(uint16_t *dst, const uint16_t *src)
{
    /* The LCD is column-major. Process four adjacent source columns
       through all rows before moving on, keeping five destination
       columns hot instead of striding across the entire framebuffer
       for each four-row group. Compute column addresses once per tile. */
    for (int x = 0; x < GH_WIDTH; x += 4) {
        uint16_t *column = dst + (x * 5 / 4) * 240 + 239;
        const uint16_t *s=src+x;
        for (int y=0;y<GH_HEIGHT;y+=4) {
            uint16_t *p=column-y*5/4;
            row565(p,s,0,1);
            row565(p,s+GH_WIDTH,2,0);
            row565(p,s+2*GH_WIDTH,3,0);
            row565(p,s+3*GH_WIDTH,4,0);
            /* At the last tile row, advancing src+x beyond its one-past
               pointer would be undefined even without a dereference. */
            if(y+4<GH_HEIGHT)s+=4*GH_WIDTH;
        }
    }
}
#endif
