#ifndef GH_INPUT_LATCH_H
#define GH_INPUT_LATCH_H
#include "market.h"

/* Poll and simulation edges are distinct. Retain two quick presses per
   action, with a release tick between them even if no tick saw the release. */
typedef struct { unsigned pending,last,polled,again; } GhInputLatch;
static inline void gh_advance_input(GhInputLatch *l,unsigned actions,unsigned ticks){
    const unsigned horizontal=GH_LEFT|GH_RIGHT;
    const unsigned buttons=GH_JUMP|GH_PUNCH|GH_USE;
    unsigned axis=actions&horizontal;
    if(axis){
        l->pending&=~horizontal;
        if(axis!=horizontal && axis!=(l->last&horizontal))l->pending|=axis;
        if(axis==horizontal)actions&=~horizontal;
    }
    unsigned edges=actions&~l->polled&buttons;
    l->polled=actions;
    l->again|=l->pending&edges;
    l->pending|=edges;
    if(actions&GH_RESTART){l->pending=GH_RESTART;l->again=0;}
    for(unsigned i=0;i<ticks;++i){
        if(l->pending&GH_RESTART){
            l->pending=l->again=0;l->last=GH_RESTART;
        }else{
            unsigned waiting=l->pending&buttons;
            unsigned release=waiting&l->last;
            unsigned emit=waiting&~l->last;
            l->last=((actions&~GH_RESTART)|(l->pending&horizontal)|emit)&~release;
            l->pending=(waiting&~emit)|(l->again&emit);
            l->again&=~emit;
        }
        gh_step(l->last);
    }
}
#endif
