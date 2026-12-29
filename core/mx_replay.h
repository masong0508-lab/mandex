#ifndef MX_REPLAY_H
#define MX_REPLAY_H
#include <string.h>
#include "mx.h"

/* One transient original-game attempt. No heap, files, save fields, render
   randomness, or cross-engine format. Commands and fixed steps share one
   ordered stream: input order within a tick is part of the recording.
   8192 12-byte entries = 96 KiB. A clip ends at 60 simulation seconds or
   capacity, whichever comes first. Incomplete trailing input is discarded. */
#ifndef MX_REPLAY_CAPACITY
#define MX_REPLAY_CAPACITY 8192u
#endif
#ifndef MX_REPLAY_MAX_STEPS
#define MX_REPLAY_MAX_STEPS 3600u
#endif
enum { MX_REPLAY_FULL=1, MX_REPLAY_TIME=2 };
enum { MX_R_STEP, MX_R_CONFIG, MX_R_PULL, MX_R_DRAG, MX_R_RELEASE,
       MX_R_DIVE, MX_R_POWER, MX_R_SEAT, MX_R_WALK, MX_R_QUIT,
       MX_R_WOBBLE, MX_R_COLLAPSE, MX_R_BUDGET, MX_R_SUBSTEPS, MX_R_FIGHT };
typedef struct { uint8_t kind,flags; uint16_t arg; real x,y; } MxReplayEntry;
typedef struct { int level,substeps,budget,flags; uint32_t rng; } MxReplayInitial;
typedef struct {
  MxReplayInitial initial;
  unsigned count,committed,steps,cursor,carry;
  int recording,playing,ended,truncated,speed;
  int seen_flags,seen_substeps,seen_budget;
  MxReplayEntry entries[MX_REPLAY_CAPACITY];
} MxReplay;

static inline int mx_replay_flags(const MxWorld *w){
  return (!!w->wob_enabled) | (!!w->collapse<<1) | (!!w->nofight<<2) | (!!w->valve_ok<<3);
}
static inline void mx_replay_remember(MxReplay *r,const MxWorld *w){
  r->seen_flags=mx_replay_flags(w);r->seen_substeps=w->substeps;r->seen_budget=w->wob_budget;
}
static inline void mx_replay_finish(MxReplay *r){
  r->recording=0;r->count=r->committed;
}
static inline int mx_replay_available(const MxReplay *r){return r->committed!=0;}
/* Begin only after a fresh mx_load plus frontend configuration, before the
   first gameplay command/tick. Arbitrary mid-world snapshots are not tapes. */
static inline void mx_replay_record(MxReplay *r,const MxWorld *w){
  if(r->playing)return;
  r->initial=(MxReplayInitial){w->level,w->substeps,w->wob_budget,mx_replay_flags(w),w->rng};
  r->count=r->committed=r->steps=r->cursor=r->carry=0;
  r->recording=1;r->ended=r->truncated=r->speed=0;
  mx_replay_remember(r,w);
}
static inline void mx_replay_push(MxReplay *r,int kind,int flags,int arg,real x,real y){
  if(!r->recording)return;
  if(r->count==MX_REPLAY_CAPACITY){r->truncated=MX_REPLAY_FULL;mx_replay_finish(r);return;}
  r->entries[r->count++]=(MxReplayEntry){(uint8_t)kind,(uint8_t)flags,(uint16_t)arg,x,y};
}
/* Also observe the valve flag, which the native toolbars assign directly.
   Settings with side effects have explicit commands below; this snapshot is
   for direct assignments and preserves their position before the next action. */
static inline void mx_replay_sync(MxReplay *r,const MxWorld *w){
  if(!r->recording)return;
  int flags=mx_replay_flags(w);
  if(flags!=r->seen_flags || w->substeps!=r->seen_substeps || w->wob_budget!=r->seen_budget){
    mx_replay_push(r,MX_R_CONFIG,flags,0,(real)w->substeps,(real)w->wob_budget);
    mx_replay_remember(r,w);
  }
}
static inline void mx_replay_config(MxWorld *w,int flags,int substeps,int budget){
  if(!!w->wob_enabled!=(flags&1))mx_set_wobble(w,flags&1);
  if(!!w->collapse!=!!(flags&2))mx_set_collapse(w,flags&2);
  mx_set_fight(w,!(flags&4));w->valve_ok=!!(flags&8);
  mx_set_substeps(w,substeps);mx_set_wobble_budget(w,budget);
}
static inline int mx_replay_start(MxReplay *r,MxWorld *w){
  if(!mx_replay_available(r))return 0;
  mx_replay_finish(r);r->playing=1;r->ended=0;r->cursor=r->carry=0;r->speed=0;
  memset(w,0,sizeof *w);
  mx_replay_config(w,r->initial.flags,r->initial.substeps,r->initial.budget);
  mx_load(w,r->initial.level);w->rng=r->initial.rng;
  return 1;
}
static inline void mx_replay_leave(MxReplay *r){r->playing=0;r->ended=0;r->carry=0;}
static inline void mx_replay_speed(MxReplay *r){r->speed=(r->speed+1)%3;r->carry=0;}
static inline unsigned mx_replay_budget(MxReplay *r,unsigned requested){
  if(!r->playing)return requested;
  if(r->ended)return 0;
  unsigned divisor=1u<<r->speed;
  r->carry+=requested;unsigned result=r->carry/divisor;r->carry%=divisor;
  return result;
}
static inline const char *mx_replay_label(const MxReplay *r){
  if(r->ended)return r->truncated?"CLIP LIMIT REACHED":"REPLAY COMPLETE";
  return r->speed==2?"REPLAY 1/4X":r->speed==1?"REPLAY 1/2X":"REPLAY 1X";
}
static inline const char *mx_replay_offer(const MxReplay *r){
  return r->truncated==MX_REPLAY_TIME?"X REPLAY FIRST 60S":
         r->truncated?"X REPLAY CLIP (FULL)":"X REPLAY";
}
static inline int mx_replay_step(MxReplay *r,MxWorld *w){
  if(!r->playing || r->ended)return 0;
  while(r->cursor<r->count){
    MxReplayEntry e=r->entries[r->cursor++];
    switch(e.kind){
    case MX_R_STEP:
      mx_update(w,e.x);
      if(r->cursor==r->count)r->ended=1;
      return 1;
    case MX_R_CONFIG:mx_replay_config(w,e.flags,(int)e.x,(int)e.y);break;
    case MX_R_PULL:mx_set_pull(w,e.x,e.y);break;
    case MX_R_DRAG:mx_drag(w,e.x,e.y);break;
    case MX_R_RELEASE:mx_release(w);break;
    case MX_R_DIVE:mx_dive(w);break;
    case MX_R_POWER:mx_select_power(w,e.arg);break;
    case MX_R_SEAT:mx_valve_seat(w);break;
    case MX_R_WALK:mx_walk_input(w,(int)e.x,e.flags&1,e.flags&2,e.flags&4);break;
    case MX_R_QUIT:mx_walk_quit(w);break;
    case MX_R_WOBBLE:mx_set_wobble(w,e.arg);break;
    case MX_R_COLLAPSE:mx_set_collapse(w,e.arg);break;
    case MX_R_BUDGET:mx_set_wobble_budget(w,(int)e.x);break;
    case MX_R_SUBSTEPS:mx_set_substeps(w,e.arg);break;
    case MX_R_FIGHT:mx_set_fight(w,e.arg);break;
    }
  }
  r->ended=1;return 0;
}
static inline int mx_replay_update(MxReplay *r,MxWorld *w,real dt){
  if(r->playing)return mx_replay_step(r,w);
  mx_replay_sync(r,w);mx_replay_push(r,MX_R_STEP,0,0,dt,0);
  if(r->recording){r->committed=r->count;r->steps++;}
  mx_update(w,dt);
  if(r->recording){
    if(w->state!=MX_PLAY)mx_replay_finish(r);
    else if(r->steps>=MX_REPLAY_MAX_STEPS){r->truncated=MX_REPLAY_TIME;mx_replay_finish(r);}
  }
  return 1;
}
static inline void mx_replay_pull(MxReplay *r,MxWorld *w,real x,real y){
  if(r->playing)return;
  mx_replay_sync(r,w);mx_replay_push(r,MX_R_PULL,0,0,x,y);mx_set_pull(w,x,y);
}
static inline void mx_replay_drag(MxReplay *r,MxWorld *w,real x,real y){
  if(r->playing)return;
  mx_replay_sync(r,w);mx_replay_push(r,MX_R_DRAG,0,0,x,y);mx_drag(w,x,y);
}
static inline void mx_replay_release(MxReplay *r,MxWorld *w){
  if(r->playing)return;
  mx_replay_sync(r,w);mx_replay_push(r,MX_R_RELEASE,0,0,0,0);mx_release(w);
}
static inline void mx_replay_dive(MxReplay *r,MxWorld *w){
  if(r->playing)return;
  mx_replay_sync(r,w);mx_replay_push(r,MX_R_DIVE,0,0,0,0);mx_dive(w);
}
static inline void mx_replay_power(MxReplay *r,MxWorld *w,int power){
  if(r->playing)return;
  mx_replay_sync(r,w);mx_replay_push(r,MX_R_POWER,0,power,0,0);mx_select_power(w,power);
}
static inline int mx_replay_seat(MxReplay *r,MxWorld *w){
  if(r->playing)return 0;
  mx_replay_sync(r,w);mx_replay_push(r,MX_R_SEAT,0,0,0,0);return mx_valve_seat(w);
}
static inline void mx_replay_walk(MxReplay *r,MxWorld *w,int axis,int jump,int punch,int stomp){
  if(r->playing)return;
  mx_replay_sync(r,w);
  if(axis!=w->man.in_ax || !!jump!=!!w->man.in_jump || !!punch!=!!w->man.in_punch || !!stomp!=!!w->man.in_stomp)
    mx_replay_push(r,MX_R_WALK,(!!jump) | (!!punch<<1) | (!!stomp<<2),0,(real)axis,0);
  mx_walk_input(w,axis,jump,punch,stomp);
}
static inline void mx_replay_quit(MxReplay *r,MxWorld *w){
  if(r->playing)return;
  mx_replay_sync(r,w);mx_replay_push(r,MX_R_QUIT,0,0,0,0);mx_walk_quit(w);
}
static inline void mx_replay_setting(MxReplay *r,MxWorld *w,int kind,int value){
  if(r->playing)return;
  mx_replay_sync(r,w);mx_replay_push(r,kind,0,kind==MX_R_BUDGET?0:value,(real)value,0);
  switch(kind){
  case MX_R_WOBBLE:mx_set_wobble(w,value);break;
  case MX_R_COLLAPSE:mx_set_collapse(w,value);break;
  case MX_R_BUDGET:mx_set_wobble_budget(w,value);break;
  case MX_R_SUBSTEPS:mx_set_substeps(w,value);break;
  case MX_R_FIGHT:mx_set_fight(w,value);break;
  }
  mx_replay_remember(r,w);
}
#endif
