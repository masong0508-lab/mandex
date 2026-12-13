#ifndef GH_WRECK_H
#define GH_WRECK_H
#include "collapse.h"
#include "ragdoll.h"

/* Only the current stretch of road lives in memory. Both ends represent
   the same transfer arch, so the camera can follow a moving handoff. */
enum { GH_WRECK_AREAS=1001, GH_WRECK_SPANS=4, GH_WRECK_ARCH=78,
       GH_WRECK_START=138, GH_WRECK_LIFT=62, GH_WRECK_FUEL=8,
       GH_WRECK_CAP=24, GH_WRECK_TRAIL=12, GH_WINCH_PULL=14, GH_WINCH_READY=24 };
enum { GH_BLAST, GH_FLING, GH_DROP, GH_FABLED };
typedef struct {
    int x,y,age,material;
} GhPickup;
typedef struct {
    int number,theme,width,gate,count,cleared,done,selecting,repeat;
    int pad[GH_WRECK_SPANS],kind[GH_WRECK_SPANS];
    GhCollapse span[GH_WRECK_SPANS];
    int loaded,power,phase,drill,boost,flight,hit_delay,transfer,link,catch_pad;
    int load,cart_x,cart_v,parts,chain,chain_ticks,delivered;
    int active_ticks,par,medals,arrival,impact,trail_cursor,fast,road;
    GhPickup pickup[GH_WRECK_TRAIL];
    int permit_required,permit_taken,guard_x[2],guard_phase[2],guard_delay[2];
    uint8_t tension,hook_span,hook_block,lob;
    /* One property ID now streams a complete complex. No persistent
       record changes and no enlargement of the current road geometry. */
    int section,sections,prior_ticks;
    uint8_t guard_hp[2],guard_stun[2];
    GhRagdoll guard_rig[2];
} GhWreck;

static inline int gh_property_sections(int route){
    return route%5>=2?6:5;
}

static inline unsigned gh_wreck_hash(unsigned v){
    v=(v^(v>>16))*0x7feb352du;
    v=(v^(v>>15))*0x846ca68bu;
    return v^(v>>16);
}
/* One special rig in each of 34 areas, the last at the banquet.
   The existing rooftop tutorial lives outside this route. */
static inline int gh_wreck_rare(int n){
    return n>=1 && n<=GH_WRECK_AREAS &&
        n*34/GH_WRECK_AREAS!=(n-1)*34/GH_WRECK_AREAS;
}
static inline int gh_wreck_district(int n){return n>1000?9:(n-1)/100;}
static inline int gh_wreck_kind(int n,int i){
    if(!i && gh_wreck_rare(n))return GH_FABLED;
    if(n<=3)return (n+i-1)%3;
    return (int)((gh_wreck_hash(n+53u)%3u+(unsigned)i*(1u+gh_wreck_hash(n+9u)%2u))%3u);
}
/* Extra property courses use a curated launcher rotation. The old arcade
   marathon retains exactly its 34 rare rigs and unchanged opening shots.
   One address in every five gets a later-stage sling, unless it already
   contains the fabled opening rig. Each five-address block rotates the
   type of property selected. No new save IDs or random state. */
static inline int gh_wreck_property_sling(int n,int count){
    if(n<1||n>GH_WRECK_AREAS||count<2||gh_wreck_rare(n))return -1;
    int a=n-1;
    if(a%5!=(2+a/5+a/20)%5)return -1;
    return 1+(int)(gh_wreck_hash((unsigned)n*47u)%(unsigned)(count-1));
}
static inline int gh_wreck_property_kind(int n,int i,int count){
    return i==gh_wreck_property_sling(n,count)?GH_FABLED:gh_wreck_kind(n,i);
}
static inline int gh_wreck_lift_x(const GhWreck *w,int i,int charge){
    return w->pad[i]+(w->span[i].center-w->pad[i])*charge/GH_MAX_CHARGE;
}
static inline void gh_wreck_launch(int kind,int charge,int *vx,int *vy){
    switch(kind){
    case GH_FLING:*vx=2+charge/18;*vy=-6-charge/9;break;
    case GH_DROP:*vx=0;*vy=6+charge/6;break;
    case GH_FABLED:*vx=6+charge/6;*vy=-4-charge/12;break;
    default:*vx=5+charge/9;*vy=-2-charge/18;break;
    }
}
/* Property slings are set beside shorter buildings. A flatter full-power
   approach reaches their ground supports instead of flying over the roof.
   Arcade launch recipes remain exactly as authored. */
static inline void gh_wreck_course_launch(const GhWreck *w,int slot,int charge,int *vx,int *vy){
    gh_wreck_launch(w->kind[slot],charge,vx,vy);
    if(w->sections>0 && !w->section && slot==gh_wreck_property_sling(w->number,w->count))
        *vy=-3-charge/18;
}
/* A high-speed sling can cut through an upper storey even on the
   rising arc. Look ahead by half a body so thin slabs cannot be skipped. */
static inline int gh_wreck_contact(const GhWreck *w,int x,int y){
    for(int i=0;i<w->count;++i){
        const GhCollapse *c=&w->span[i];
        if(gh_phys_abs(x-c->center)>85)continue;
        for(uint32_t bits=c->fixed;bits;bits&=bits-1){
            const GhBlock *b=&c->block[__builtin_ctz(bits)];
            if(gh_phys_abs(x-b->x)<=b->w/2+7 && gh_phys_abs(y-7-b->y)<=b->h/2+12)
                return 1;
        }
    }
    return 0;
}
static inline void gh_wreck_throw(GhBlock *b,int x,int y,int face,int lob){
    b->x=x;b->y=y-14;
    b->vx=face*(lob?76:116);b->vy=lob?-88:-14;
    b->rx=b->ry=0;
    b->phase=GH_TUMBLE;
}
/* A thrown support belongs to its source span. Predict up to the first
   solid hit or bounce only. Moving debris never obstructs the path. */
static inline int gh_wreck_throw_step(const GhCollapse *c,GhBlock *b,int ground){
    int ox=b->x,oy=b->y;
    gh_collapse_advance(b);
    if(gh_phys_abs(b->x-c->center)<100)
        for(uint32_t bits=c->fixed;bits;bits&=bits-1)
            if(gh_collapse_axis(b,&c->block[__builtin_ctz(bits)],ox,oy))return 1;
    return b->vy>0 && b->y+b->h/2>=ground?-1:0;
}
static inline int gh_wreck_all(const GhWreck *w){return w->done==w->count && w->permit_taken==w->permit_required;}
#endif
