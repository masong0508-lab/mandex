#ifndef GH_3DS_CLOCK_H
#define GH_3DS_CLOCK_H
#include <stdint.h>

/* Carry partial ticks across displays. After an APT suspension resume with
   one tick, so the player returns to the action they left. Limit catch-up
   to four simulation steps per presented frame, retaining bounded debt. */
static inline unsigned simulation_ticks(uint64_t now, uint64_t *next, uint64_t period)
{
    unsigned ticks = 0;
    if (!period || now < *next) return 0;
    if (now - *next > 4 * period) *next = now;
    while (now >= *next && ticks < 4) {
        ++ticks;
        *next += period;
    }
    return ticks;
}
#endif
