#ifndef GH_NIGHTLIFE_H
#define GH_NIGHTLIFE_H

/* Shared, allocation-free side activities. These never change campaign
   geometry, mission requirements, save/observer prefixes or input maps. */
enum { GH_DUEL_ROUNDS=8, GH_DUEL_UNLOCK=6, GH_DUEL_STRIKE=1, GH_DUEL_DODGE=2,
       GH_HEAT_WINDOW=150, GH_HEAT_CAP=5 };
typedef struct {
    int active,tier,round,tick,judged,score,streak,peak;
    int best[2];
} GhDuel;
static inline int gh_duel_period(const GhDuel *d){return d->tier?56:72;}
static inline int gh_duel_target(const GhDuel *d){return d->tier?29:40;}
static inline int gh_duel_window(const GhDuel *d){return d->tier?5:8;}
static inline int gh_duel_expected(const GhDuel *d){
    unsigned pattern=d->tier?0x96u:0x64u;
    return (pattern>>(d->round&7))&1u?GH_DUEL_DODGE:GH_DUEL_STRIKE;
}
static inline void gh_duel_start(GhDuel *d,int elite){
    d->active=1;d->tier=!!elite && d->best[0]>=GH_DUEL_UNLOCK;
    d->round=d->tick=d->judged=d->score=d->streak=d->peak=0;
}
static inline void gh_duel_cancel(GhDuel *d){d->active=0;}
/* One attempt per round. A held button cannot score on a later round;
   callers supply only newly pressed action bits. A miss never ends play. */
static inline int gh_duel_step(GhDuel *d,unsigned fresh){
    if(!d->active)return 0;
    ++d->tick;
    if(!d->judged){
        int offset=d->tick-gh_duel_target(d),window=gh_duel_window(d);
        if(fresh || offset>window){
            d->judged=(fresh==(unsigned)gh_duel_expected(d) &&
                       offset>=-window && offset<=window)?1:-1;
            if(d->judged>0){
                ++d->score;++d->streak;
                if(d->streak>d->peak)d->peak=d->streak;
            }else d->streak=0;
        }
    }
    if(d->tick<gh_duel_period(d))return 0;
    if(++d->round>=GH_DUEL_ROUNDS){
        if(d->score>d->best[d->tier])d->best[d->tier]=d->score;
        d->active=0;return 1;
    }
    d->tick=d->judged=0;return 0;
}

typedef struct {int score,combo,timer,cargo,spans;} GhHeat;
/* Score real, newly destroyed props and collapsed spans only. A record
   cannot be scored twice by waiting, revisiting a frame or spamming punch.
   The maximum real worksite is ten props and three spans. */
static inline void gh_heat_step(GhHeat *h,int cargo,int spans){
    if(h->timer>0 && --h->timer==0)h->combo=0;
    if(cargo>10)cargo=10;
    if(spans>3)spans=3;
    while(h->cargo<cargo){
        ++h->cargo;
        if(h->combo<GH_HEAT_CAP)++h->combo;
        h->score+=100*h->combo;h->timer=GH_HEAT_WINDOW;
    }
    while(h->spans<spans){
        ++h->spans;
        if(h->combo<GH_HEAT_CAP)++h->combo;
        h->score+=250*h->combo;h->timer=GH_HEAT_WINDOW;
    }
}
#endif
