#ifndef GH_SCENE_TEXT_H
#define GH_SCENE_TEXT_H
#include <stdint.h>

/* Draw 5x7 lettering into a 256x192 RGB555 surface. */
void gh_text(uint16_t *dst, int x, int y, const char *text, uint16_t color, int scale);
#endif
