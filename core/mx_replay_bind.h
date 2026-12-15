#ifndef MX_REPLAY_BIND_H
#define MX_REPLAY_BIND_H
/* Include once, after mx.h and mx_meta.h, in an original-game frontend.
   Core-internal calls are intentionally not intercepted: a drag that seats
   or changes the pull is ONE public command, not duplicate nested commands. */
#include "mx_replay.h"
static MxReplay replay;
#define mx_set_pull(w,x,y) mx_replay_pull(&replay,w,x,y)
#define mx_drag(w,x,y) mx_replay_drag(&replay,w,x,y)
#define mx_release(w) mx_replay_release(&replay,w)
#define mx_dive(w) mx_replay_dive(&replay,w)
#define mx_select_power(w,p) mx_replay_power(&replay,w,p)
#define mx_valve_seat(w) mx_replay_seat(&replay,w)
#define mx_walk_input(w,a,j,p,s) mx_replay_walk(&replay,w,a,j,p,s)
#define mx_walk_quit(w) mx_replay_quit(&replay,w)
#define mx_set_wobble(w,n) mx_replay_setting(&replay,w,MX_R_WOBBLE,n)
#define mx_set_collapse(w,n) mx_replay_setting(&replay,w,MX_R_COLLAPSE,n)
#define mx_set_wobble_budget(w,n) mx_replay_setting(&replay,w,MX_R_BUDGET,n)
#define mx_set_substeps(w,n) mx_replay_setting(&replay,w,MX_R_SUBSTEPS,n)
#define mx_set_fight(w,n) mx_replay_setting(&replay,w,MX_R_FIGHT,n)
#define mx_update(w,dt) mx_replay_update(&replay,w,dt)
/* These gates cover playback outcomes, exit/reload, and accidental repeated
   event consumption. A replay cannot award or rebase persistent progress. */
#define mx_meta_level_start(s,w) do { if(!replay.playing)mx_meta_level_start(s,w); } while(0)
#define mx_meta_events(s,w) do { if(!replay.playing)mx_meta_events(s,w); } while(0)
#define mx_meta_win(s,w) do { if(!replay.playing)mx_meta_win(s,w); } while(0)
#define mx_meta_next_unlock(s) (replay.playing ? -1 : mx_meta_next_unlock(s))
#endif
