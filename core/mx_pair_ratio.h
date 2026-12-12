#ifndef MX_PAIR_RATIO_H
#define MX_PAIR_RATIO_H
#include <stdint.h>
/* Fixed-point collision ratios are constant for an entire source-body
   substep. Four small tagged slots avoid repeating hardware divides
   when a dense pile alternates contacts between several neighbors.
   The caller supplies the same instrumented division as the old path. */
typedef struct { int32_t a,b; unsigned tag; } MxPairRatio;
typedef struct { MxPairRatio slot[4]; } MxPairRatioCache;
static inline const MxPairRatio *mx_pair_ratio_cached(MxPairRatioCache *c,
                            unsigned partner,int32_t ma,int32_t mb){
    MxPairRatio *s=&c->slot[partner&3u];
    if(s->tag!=partner+1u){
        int32_t total=ma+mb;
        s->a=MX_PAIR_RATIO_DIV(mb,total);
        s->b=MX_PAIR_RATIO_DIV(ma,total);
        s->tag=partner+1u;
    }
    return s;
}
#endif
