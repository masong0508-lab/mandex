#ifndef GH_DS_CLOCK_H
#define GH_DS_CLOCK_H
#include <stdint.h>

/* TIMER0 /64 cascades into TIMER1. The adapter reads a coherent32bit
   count so a demanding 3D frame cannot silently lose a125ms wrap.
   Bound catch-up debt and never monopolize an input poll with more
   than four simulation steps. The legacy16bit helper remains tested. */
enum { GH_DS_TIMER_HZ=523656, GH_DS_MAX_STEPS=4, GH_DS_MAX_DEBT=8 };
/* Remove only a blocking storage callback from the next elapsed sample.
   Work before/after it and the fractional phase still belong to gameplay.
   Both the duration and adjusted origin use the timer's unsigned wrap. */
static inline void gh_ds_clock_exclude_io(uint32_t *previous,uint32_t started,uint32_t finished){
    *previous+=finished-started;
}
static inline unsigned gh_ds_clock_steps32(unsigned *phase,uint32_t elapsed){
    const unsigned ceiling=GH_DS_MAX_DEBT*GH_DS_TIMER_HZ;
    unsigned next=elapsed>ceiling/60?ceiling:*phase+(unsigned)elapsed*60u;
    if(next>ceiling)next=ceiling;
    unsigned steps=0;
    while(next>=GH_DS_TIMER_HZ && steps<GH_DS_MAX_STEPS){
        next-=GH_DS_TIMER_HZ;
        ++steps;
    }
    *phase=next;
    return steps;
}
static inline unsigned gh_ds_clock_steps(unsigned *phase,uint16_t elapsed){
    return gh_ds_clock_steps32(phase,elapsed);
}
#endif
