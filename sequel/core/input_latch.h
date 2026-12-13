#ifndef GH_INPUT_LATCH_H
#define GH_INPUT_LATCH_H
#include "market.h"

/* Polling and simulation are not synchronized. Preserve a quick tap
   for one tick. A held control the simulation already saw must stop
   immediately on release, even after a zero-tick poll. */
typedef struct { unsigned pending,last; } GhInputLatch;
static inline void gh_advance_input(GhInputLatch *l,unsigned actions,unsigned ticks){
    const unsigned horizontal=GH_LEFT|GH_RIGHT;
    unsigned axis=actions&horizontal;
    if(axis){
        /* A reversal replaces the earlier flick. Opposing inputs cancel. */
        l->pending&=~horizontal;
        if(axis!=horizontal && axis!=(l->last&horizontal))l->pending|=axis;
    }
    l->pending|=actions&~l->last&(GH_JUMP|GH_PUNCH|GH_USE);
    if(actions&GH_RESTART)l->pending=GH_RESTART;
    if(!ticks)return;
    l->last=actions|l->pending;
    l->pending=0;
    gh_step(l->last);
    /* Only held actions continue on catch-up ticks. */
    for(unsigned i=1;i<ticks;++i){
        l->last=actions&~GH_RESTART;
        gh_step(l->last);
    }
}
#endif
