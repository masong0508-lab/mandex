#ifndef GH_DC_SOUND_H
#define GH_DC_SOUND_H
#include "yard.h"

void sound_init(void);
void sound_tick(unsigned ticks);
void sound_play(int id,int pan);
void sound_yard(const Yard *y);
void sound_toggle(void);
int sound_enabled(void);

#endif
