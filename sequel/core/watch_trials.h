#ifndef GH_WATCH_TRIALS_H
#define GH_WATCH_TRIALS_H
/* Include after watch.h. Times are 60 Hz simulation ticks. A zero best
   means no completed timed run; the saturated clock is not a record. */
enum { GH_WATCH_TIME_MAX=65535 };
static inline int gh_watch_trial_par(const GhDistrictLayout *p){
    int x=GH_WORK_EXIT_X+24, distance=0;
    for(int i=0;i<3;++i){
        int d=p->tag[i]-x;distance+=d<0?-d:d;x=p->tag[i];
    }
    int d=p->terminal-x;distance+=d<0?-d:d;
    /* Two pixels per walking tick, three jumps and a recovery allowance.
       Round up to a whole second so the displayed par is exact. */
    int ticks=(distance+1)/2+390;
    return ((ticks+59)/60)*60;
}
static inline int gh_watch_time_tick(int elapsed){
    return elapsed<GH_WATCH_TIME_MAX?elapsed+1:GH_WATCH_TIME_MAX;
}
static inline int gh_watch_record(uint16_t *best,int elapsed){
    if(elapsed<=0 || elapsed>=GH_WATCH_TIME_MAX || (*best && elapsed>=*best))return 0;
    *best=(uint16_t)elapsed;return 1;
}
static inline int gh_watch_medal_next(unsigned completed,unsigned gold,int previous){
    unsigned eligible=completed&~gold&GH_WATCH_ALL;
    if(!eligible)return -1;
    if(previous<-1 || previous>=GH_WATCH_COUNT)previous=-1;
    for(int n=1;n<=GH_WATCH_COUNT;++n){
        int i=(previous+n+GH_WATCH_COUNT)%GH_WATCH_COUNT;
        if(eligible&(1u<<i))return i;
    }
    return -1;
}
static inline void gh_watch_clock(int ticks,char out[6]){
    if(ticks<0)ticks=0;
    if(ticks>GH_WATCH_TIME_MAX)ticks=GH_WATCH_TIME_MAX;
    int seconds=ticks/60,minutes=seconds/60;seconds%=60;
    out[0]=(char)('0'+minutes/10);out[1]=(char)('0'+minutes%10);
    out[2]=':';out[3]=(char)('0'+seconds/10);out[4]=(char)('0'+seconds%10);out[5]=0;
}
#endif
