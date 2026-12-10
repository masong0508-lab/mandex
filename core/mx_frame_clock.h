#ifndef MX_FRAME_CLOCK_H
#define MX_FRAME_CLOCK_H
#include <stdint.h>
/* 60 fixed simulation ticks per elapsed second, independent of display
   cadence. Keep bounded debt and reset cleanly after suspension. */
typedef struct { uint64_t last; unsigned phase; int ready; } MxFrameClock;
static inline void mx_clock_reset(MxFrameClock *c){c->ready=0;c->phase=0;}
static inline unsigned mx_clock_steps(MxFrameClock *c,uint64_t now){
    if(!c->ready||now<c->last||now-c->last>250){c->ready=1;c->last=now;c->phase=0;return 1;}
    unsigned elapsed=(unsigned)(now-c->last);c->last=now;
    unsigned phase=c->phase+elapsed*60u;
    if(phase>8000u)phase=8000u;
    unsigned steps=phase/1000u;if(steps>4u)steps=4u;
    c->phase=phase-steps*1000u;return steps;
}
#endif
