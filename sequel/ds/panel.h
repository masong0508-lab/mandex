#ifndef GH_HANDHELD_PANEL_H
#define GH_HANDHELD_PANEL_H

#include "controls.h"
#include "../core/scene_text.h"
#include <string.h>

#define TICKET_RGB(r,g,b) (0x8000u | (r) | ((g) << 5) | ((b) << 10))

static void panel_rect(uint16_t *dst, int x, int y, int w, int h, uint16_t c)
{
    for (int row = y; row < y + h; ++row)
        for (int col = x; col < x + w; ++col)
            dst[row * GH_WIDTH + col] = c;
}

static void panel_label(uint16_t *dst, int center, int y, const char *text,
                        uint16_t c, int scale)
{
    int width = ((int)strlen(text) * 6 - 1) * scale;
    gh_text(dst, center - width / 2, y, text, c, scale);
}

static void draw_touch_panel(uint16_t *dst, const char *exit_hint)
{
    const uint16_t charcoal = TICKET_RGB(3, 5, 6), cream = TICKET_RGB(30, 27, 21);
    const uint16_t ink = TICKET_RGB(6, 8, 8), red = TICKET_RGB(16, 5, 5);
    const uint16_t jade = TICKET_RGB(5, 12, 12), gold = TICKET_RGB(30, 22, 11);
    panel_rect(dst, 0, 0, 256, 192, charcoal);
    panel_rect(dst, 8, 4, 240, 184, cream);
    panel_rect(dst, 8, 4, 240, 3, red);
    gh_text(dst, 16, 12, "TOUCH CONTROLS", red, 2);
    gh_text(dst, 16, 31, "TAP A TILE OR USE THE BUTTONS", ink, 1);

    for (unsigned i = 0; i < GH_TILE_COUNT; ++i) {
        const TouchTile *tile = &touch_tiles[i];
        int cx = tile->x + tile->w / 2;
        int direction = !tile->key[0];
        panel_rect(dst, tile->x, tile->y, tile->w, tile->h, direction ? jade : red);
        panel_rect(dst, tile->x + 2, tile->y + 2, tile->w - 4, 1, gold);
        if (direction) {
            panel_label(dst, cx, tile->y + 10, tile->label, cream, 2);
        } else {
            panel_label(dst, cx, tile->y + 7, tile->key, gold, 2);
            panel_label(dst, cx, tile->y + 28, tile->label, cream, 2);
        }
    }
    for (int x = 16; x < 240; x += 8) panel_rect(dst, x, 139, 4, 1, red);
    gh_text(dst, 16, 147, "SLING   HOLD USE, THEN RELEASE", ink, 1);
    gh_text(dst, 16, 160, "RESTART   START + SELECT", ink, 1);
    if (exit_hint) gh_text(dst, 16, 173, exit_hint, ink, 1);
}
#endif
