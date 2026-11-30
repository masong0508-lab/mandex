#ifndef GH_HANDHELD_CONTROLS_H
#define GH_HANDHELD_CONTROLS_H

#include "../core/market.h"

/* Both SDKs name the face buttons alike. libctru's KEY_LEFT and KEY_RIGHT
   also include their Circle Pad directions. */
static inline unsigned physical_actions(unsigned held, unsigned pressed)
{
    unsigned actions = 0;
    if (held & KEY_LEFT)  actions |= GH_LEFT;
    if (held & KEY_RIGHT) actions |= GH_RIGHT;
    if (held & KEY_A)     actions |= GH_JUMP;
    if (held & KEY_B)     actions |= GH_PUNCH;
    if (held & KEY_X)     actions |= GH_USE;
    unsigned chord = KEY_START | KEY_SELECT;
    if ((held & chord) == chord && (pressed & chord)) actions |= GH_RESTART;
    return actions;
}

typedef struct {
    int x, y, w, h;
    unsigned action;
    const char *key;
    const char *label;
} TouchTile;

static const TouchTile touch_tiles[] = {
    { 16, 45, 108, 33, GH_LEFT,   "",  "LEFT"  },
    {132, 45, 108, 33, GH_RIGHT,  "",  "RIGHT" },
    { 16, 85,  71, 47, GH_JUMP,   "A", "JUMP"  },
    { 93, 85,  70, 47, GH_PUNCH,  "B", "PUNCH" },
    {169, 85,  71, 47, GH_USE,    "X", "USE"   }
};
#define GH_TILE_COUNT (sizeof touch_tiles / sizeof touch_tiles[0])

static inline unsigned touch_action(int x, int y)
{
    for (unsigned i = 0; i < GH_TILE_COUNT; ++i) {
        const TouchTile *tile = &touch_tiles[i];
        if (x >= tile->x && x < tile->x + tile->w &&
            y >= tile->y && y < tile->y + tile->h)
            return tile->action;
    }
    return 0;
}

#endif
