#ifndef GH_DS_CLOCK_H
#define GH_DS_CLOCK_H
#include <stdint.h>

/* TIMER0 /64, about 125 ms per hardware wrap. The caller takes a
   modular uint16_t delta. Keep the fractional tick, bound catch-up
   debt, and never monopolize a presented frame with more than four
   simulation steps. This cannot recover time spanning multiple wraps. */
enum { GH_DS_TIMER_HZ=523656, GH_DS_MAX_STEPS=4, GH_DS_MAX_DEBT=8 };
static inline unsigned gh_ds_clock_steps(unsigned *phase,uint16_t elapsed){
    unsigned next=*phase+(unsigned)elapsed*60u;
    const unsigned ceiling=GH_DS_MAX_DEBT*GH_DS_TIMER_HZ;
    if(next>ceiling)next=ceiling;
    unsigned steps=0;
    while(next>=GH_DS_TIMER_HZ && steps<GH_DS_MAX_STEPS){
        next-=GH_DS_TIMER_HZ;
        ++steps;
    }
    *phase=next;
    return steps;
}
#endif
