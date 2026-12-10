#ifndef GH_HANDHELD_PANEL_H
#define GH_HANDHELD_PANEL_H

#include "controls.h"
#include "../core/scene_text.h"
#include <string.h>

#define PANEL_RGB(r,g,b) (0x8000u | (r) | ((g) << 5) | ((b) << 10))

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
    const uint16_t ink = PANEL_RGB(2, 3, 3), surface = PANEL_RGB(4, 6, 6);
    const uint16_t edge = PANEL_RGB(9, 12, 12), mint = PANEL_RGB(19, 26, 23);
    const uint16_t amber = PANEL_RGB(30, 23, 14), paper = PANEL_RGB(30, 29, 26);
    panel_rect(dst, 0, 0, GH_WIDTH, GH_HEIGHT, ink);

    /* Match the fork on the browser masthead at native handheld resolution. */
    panel_rect(dst, 16, 9, 23, 26, amber);
    for (int x = 22; x <= 30; x += 4) panel_rect(dst, x, 14, 2, 7, ink);
    panel_rect(dst, 22, 21, 10, 2, ink);
    panel_rect(dst, 26, 22, 2, 9, ink);
    gh_text(dst, 47, 9, "GASTRONOMICAL HORRORS", mint, 1);
    gh_text(dst, 47, 20, "FIELD CONTROLS", paper, 2);

    for (unsigned i = 0; i < GH_TILE_COUNT; ++i) {
        const TouchTile *tile = &touch_tiles[i];
        int cx = tile->x + tile->w / 2;
        panel_rect(dst, tile->x, tile->y, tile->w, tile->h, edge);
        panel_rect(dst, tile->x + 1, tile->y + 1, tile->w - 2, tile->h - 2, surface);
        if (tile->action == GH_LEFT || tile->action == GH_RIGHT) {
            int sign = tile->action == GH_LEFT ? -1 : 1;
            int tip = cx + sign * 28;
            panel_rect(dst, tip - (sign > 0 ? 10 : 0), tile->y + 15, 11, 2, mint);
            for (int j = 0; j < 5; ++j) {
                panel_rect(dst, tip - sign * j, tile->y + 15 - j, 2, 2, mint);
                panel_rect(dst, tip - sign * j, tile->y + 15 + j, 2, 2, mint);
            }
            panel_label(dst, cx - sign * 6, tile->y + 13, tile->label, paper, 1);
        } else {
            panel_rect(dst, cx - 8, tile->y + 5, 17, 15, amber);
            panel_label(dst, cx, tile->y + 9, tile->key, ink, 1);
            panel_label(dst, cx, tile->y + 26, tile->label, paper, 2);
        }
    }
    panel_rect(dst, 16, 139, 224, 1, edge);
    gh_text(dst, 16, 147, "LAUNCH", mint, 1);
    gh_text(dst, 70, 147, "HOLD USE, RELEASE TO LAUNCH", paper, 1);
    gh_text(dst, 16, 160, "RESTART", mint, 1);
    gh_text(dst, 70, 160, "START + SELECT", paper, 1);
    if (exit_hint) gh_text(dst, 16, 173, exit_hint, paper, 1);
}
#endif
