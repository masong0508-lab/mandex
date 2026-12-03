#ifndef GH_3DS_DISPLAY_H
#define GH_3DS_DISPLAY_H

#include "../core/market.h"

static inline uint16_t rgb565(uint16_t c)
{
    unsigned green = c >> 5 & 31;
    return (uint16_t)((c & 31) << 11 | green << 6 |
                      (green >> 4) << 5 | (c >> 10 & 31));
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
        for (int y = 0; y < GH_HEIGHT; y += 4) {
            uint16_t *p=column-y*5/4;
            const uint16_t *s=src+y*GH_WIDTH+x;
            for (int row = 0; row < 4; ++row) {
                const uint16_t *a=s + row * GH_WIDTH;
                int off=row?row+1:0;
                uint16_t c0=rgb565(a[0]), c1=rgb565(a[1]),
                         c2=rgb565(a[2]), c3=rgb565(a[3]);
                p[-off]=p[240-off]=c0;
                p[480-off]=c1;p[720-off]=c2;p[960-off]=c3;
                if(!row){
                    p[-1]=p[239]=c0;
                    p[479]=c1;p[719]=c2;p[959]=c3;
                }
            }
        }
    }
}
#endif
