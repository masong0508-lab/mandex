#ifndef MX_WALK_LATCH_H
#define MX_WALK_LATCH_H
/* Polls may arrive between physics ticks. Retain two edges per button;
   release before replaying a second edge. A direction flick lasts one tick. */
enum {MX_WALK_JUMP=1,MX_WALK_PUNCH=2,MX_WALK_STOMP=4};
typedef struct {unsigned pending,again,held,last;int axis,axisPending,axisLast;} MxWalkLatch;
typedef struct {int axis;unsigned buttons;} MxWalkCommand;
static inline void mx_walk_poll(MxWalkLatch *l,int axis,unsigned buttons){
    unsigned edges=buttons&~l->held;
    l->again|=l->pending&edges;l->pending|=edges;l->held=buttons;
    if(axis && axis!=l->axisLast)l->axisPending=axis;
    l->axis=axis;
}
static inline MxWalkCommand mx_walk_tick(MxWalkLatch *l){
    unsigned release=l->pending&l->last,emit=l->pending&~l->last;
    l->last=(l->held|emit)&~release;
    l->pending=(l->pending&~emit)|(l->again&emit);l->again&=~emit;
    l->axisLast=l->axis?l->axis:l->axisPending;l->axisPending=0;
    return (MxWalkCommand){l->axisLast,l->last};
}
#endif
