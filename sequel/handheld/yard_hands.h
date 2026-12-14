#ifndef GH_HANDHELD_YARD_HANDS_H
#define GH_HANDHELD_YARD_HANDS_H
#include "../dreamcast/yard.h"
/* Draw the shared sculpted hands over an existing 256x192 RGB555 image.
   Reduced mode reuses exact transparent pixels in bounded RAM tiles;
   the full model and every cache miss retain the original rasterizer. */
void yard_handheld_hands(uint16_t *dst,const Yard *yard,int low_resolution);
/* Extra bounded DS cache storage; zero for production host/3DS builds. */
unsigned yard_handheld_hands_scratch(void);
#endif
