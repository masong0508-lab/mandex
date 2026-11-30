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
    for (int y = 0; y < GH_HEIGHT; y += 4) {
        int top = 239 - y * 5 / 4;
        for (int x = 0; x < GH_WIDTH; ++x) {
            int column = (x * 5 + 3) / 4;
            uint16_t *p = dst + column * 240 + top;
            const uint16_t *s = src + y * GH_WIDTH + x;
            p[0] = p[-1] = rgb565(s[0]);
            p[-2] = rgb565(s[GH_WIDTH]);
            p[-3] = rgb565(s[2 * GH_WIDTH]);
            p[-4] = rgb565(s[3 * GH_WIDTH]);
            if ((x & 3) == 0) {
                /* The first source pixel in each group fills two columns. */
                for (int i = 0; i < 5; ++i) p[240 - i] = p[-i];
            }
        }
    }
}
#endif
