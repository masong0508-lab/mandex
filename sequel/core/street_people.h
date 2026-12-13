#ifndef GH_STREET_PEOPLE_H
#define GH_STREET_PEOPLE_H
/* Included after market dimensions and the structural/ragdoll types.
   A small streamed population shares the actual floor and wall tests.
   Never turn an optional person into a required property permit. */
enum { GH_PEOPLE_CAP=48, GH_PEOPLE_VISIBLE=192, GH_PEOPLE_ROSTER=6144 };
typedef struct {
    int16_t x,y,home,lo,hi;
    uint16_t id;
    int8_t vx,vy,dir;
    uint8_t enemy,outfit,phase,down,stun,cool,indoor;
    GhRagdoll rig;
} GhPerson;
/* Compact identities cost twelve bytes each. Only the nearest 48
   residents own a joint solver and full collision state. */
typedef struct {
    int16_t x,y,home;
    uint8_t enemy,phase,down,slot,indoor;
    int8_t dir;
} GhResident;
typedef struct {
    GhPerson person[GH_PEOPLE_CAP];
    GhResident roster[GH_PEOPLE_ROSTER];
    uint16_t resident_count,population_total,population_enemies;
    int16_t last_x;
    uint8_t count,pedestrians,enemies,detail,ragdolls,menu,row,initialized;
    uint8_t multiplier,rig_capacity;
} GhCrowd;
static inline void gh_people_defaults(GhCrowd *c){
    if(c->initialized)return;
    c->pedestrians=c->enemies=c->detail=c->ragdolls=c->initialized=1;
    c->rig_capacity=1;
}
static inline int gh_people_density(int level,int enemy){
    static const uint8_t civilians[]={0,3,12,32},patrols[]={0,1,6,16};
    return (enemy?patrols:civilians)[gh_phys_clamp(level,0,3)];
}
static inline int gh_people_value(const GhCrowd *c,int row){
    return row==0?c->pedestrians:row==1?c->enemies:row==2?c->detail:row==3?c->ragdolls:row==4?c->multiplier:c->rig_capacity;
}
static inline void gh_people_set(GhCrowd *c,int row,int value){
    int n=gh_phys_clamp(value,0,row==4?4:row<2||row==5?3:2);
    if(row==0)c->pedestrians=(uint8_t)n;
    else if(row==1)c->enemies=(uint8_t)n;
    else if(row==2)c->detail=(uint8_t)n;
    else if(row==3)c->ragdolls=(uint8_t)n;
    else if(row==4)c->multiplier=(uint8_t)n;
    else if(row==5)c->rig_capacity=(uint8_t)n;
}
static inline int gh_people_top(const GhWreck *w,int x,int oldy,int y){
    int top=GH_GROUND;
    if(w)for(int i=0;i<w->count;i++){
        const GhCollapse *b=&w->span[i];
        if(gh_phys_abs(x-b->center)>85)continue;
        int n=gh_collapse_top(b,x,oldy,y);
        if(n<top)top=n;
    }
    return top;
}
static inline int gh_people_wall(const GhWreck *w,int x,int y,int nx){
    if(w)for(int i=0;i<w->count;i++){
        const GhCollapse *b=&w->span[i];
        if(gh_phys_abs(nx-b->center)<=100)nx=gh_collapse_wall(b,x,y,nx);
    }
    return nx;
}
static inline int gh_people_rig_budget(const GhCrowd *c){
    static const uint8_t budgets[]={8,16,32,48};
    return c->ragdolls?budgets[c->rig_capacity]:0;
}
static inline int gh_people_rigs(const GhCrowd *c){
    int n=0;for(int i=0;i<c->count;++i)n+=!!c->person[i].rig.ticks;
    return n;
}
static inline void gh_people_load(GhCrowd *c,int slot,int id,int width){
    GhResident *a=&c->roster[id];
    GhPerson *p=&c->person[slot];
    *p=(GhPerson){.x=a->x,.y=a->y,.home=a->home,.id=(uint16_t)id,
        .lo=(int16_t)gh_phys_clamp(a->home-(a->indoor?6:22),40,width-22),
        .hi=(int16_t)gh_phys_clamp(a->home+(a->indoor?6:22),40,width-22),
        .dir=a->dir,.enemy=a->enemy,.outfit=(uint8_t)(id%5),.phase=a->phase,
        .down=a->down,.indoor=a->indoor};
    a->slot=(uint8_t)(slot+1);
}
static inline void gh_people_store(GhCrowd *c,const GhPerson *p){
    GhResident *a=&c->roster[p->id];
    a->x=p->x;a->y=p->y;a->dir=p->dir;a->phase=p->phase;a->down=p->down;
}
static inline void gh_people_refresh(GhCrowd *c,int width,int px){
    int wanted=gh_phys_clamp(c->resident_count,0,GH_PEOPLE_CAP);
    uint16_t ids[GH_PEOPLE_CAP];int scores[GH_PEOPLE_CAP],n=0;
    if(c->resident_count<=GH_PEOPLE_CAP){
        for(int id=0;id<c->resident_count;++id)ids[n++]=(uint16_t)id;
    }else{
        /* Keep stable near identities across camera motion. A deterministic
           tie-break avoids swapping identical-distance actors each tick. */
        for(int id=0;id<c->resident_count;++id){
            GhResident *a=&c->roster[id];
            int score=gh_phys_abs(px-a->x)*4+(id&3);
            if(a->slot)score-=12;
            if(n==wanted&&score>=scores[n-1])continue;
            int k=n<wanted?n++:wanted-1;
            while(k>0&&score<scores[k-1]){
                scores[k]=scores[k-1];ids[k]=ids[k-1];--k;
            }
            scores[k]=score;ids[k]=(uint16_t)id;
        }
    }
    /* Preserve full joint state for selected people. Only evicted slots
       are demoted to the compact roster. */
    for(int i=0;i<c->count;++i){
        GhPerson *p=&c->person[i];int keep=0;
        for(int j=0;j<n;++j)if(ids[j]==p->id){keep=1;break;}
        if(!keep){gh_people_store(c,p);c->roster[p->id].slot=0;p->id=UINT16_MAX;}
    }
    int old=c->count;
    for(int j=0;j<n;++j){
        int id=ids[j];if(c->roster[id].slot)continue;
        int slot=0;while(slot<old&&c->person[slot].id!=UINT16_MAX)++slot;
        if(slot==old)++old;
        gh_people_load(c,slot,id,width);
    }
    c->count=(uint8_t)n;c->last_x=(int16_t)px;
}
static inline void gh_people_begin(GhCrowd *c,const GhWreck *w,int district){
    c->count=0;c->menu=0;
    static const uint8_t scales[]={1,4,16,64,128};
    int mult=scales[c->multiplier],limit=district>=8?128:district>=4?16:4;
    if(mult>limit)mult=limit;
    int n=gh_people_density(c->pedestrians,0)*mult,e=w?gh_people_density(c->enemies,1)*mult:0;
    c->population_total=(uint16_t)(n+e);c->population_enemies=(uint16_t)e;
    /* A dense property is spread across its connected courts, not stacked
       into one screen. The original 1x encounter counts stay unchanged. */
    if(w&&w->sections>1&&mult>1){
        int sections=w->sections,section=w->section;
        n=n/sections+(section<n%sections);e=e/sections+(section<e%sections);
    }
    c->resident_count=(uint16_t)gh_phys_clamp(n+e,0,GH_PEOPLE_ROSTER);
    int width=w?w->gate:GH_TOWN_WIDTH;
    for(int i=0;i<c->resident_count;++i){
        unsigned hash=gh_wreck_hash((unsigned)(district+1)*607u+(unsigned)i*131u+
                                    (w?(unsigned)w->number*79u+(unsigned)w->section*997u:0));
        int enemy=i>=n,home=176+(int)(hash%(unsigned)gh_phys_clamp(width-220,1,32767)),y=GH_GROUND,indoor=0;
        if(w&&w->count){
            const GhCollapse *b=&w->span[i%w->count];
            home=b->center+100+(int)(hash%17u);
            if(mult>1)home=b->center+82+(int)(hash%60u);
            if(!enemy&&b->open_frame&&i%3==0){
                for(int j=0;j<b->count;++j){
                    const GhBlock *a=&b->block[j];
                    if(a->kind!=GH_BEAM||a->phase!=GH_FIXED)continue;
                    home=a->x+a->w/3;y=a->y-a->h/2;indoor=1;break;
                }
            }
        }
        home=gh_phys_clamp(home,100,width-35);
        c->roster[i]=(GhResident){.x=(int16_t)home,.y=(int16_t)y,.home=(int16_t)home,
            .dir=(hash&1)?1:-1,.enemy=(uint8_t)enemy,.indoor=(uint8_t)indoor,
            .phase=(uint8_t)(hash&31u)};
    }
    gh_people_refresh(c,width,w?GH_WRECK_START:GH_TOWN_EXIT);
}
static inline void gh_people_knock(GhCrowd *c,GhPerson *p,int face,int power){
    if(p->down||p->stun)return;
    p->down=(uint8_t)(p->enemy?78:108);
    p->stun=12;p->vx=(int8_t)(face*gh_phys_clamp(power+1,2,6));p->vy=-4;
    if(gh_people_rigs(c)<gh_people_rig_budget(c))gh_r_hit(&p->rig,face*(6+power*3),-8);
}
static inline void gh_people_strike(GhCrowd *c,int x,int y,int radius,int power,int face){
    for(int i=0;i<c->count;++i){
        GhPerson *p=&c->person[i];
        int dx=p->x-x,dy=p->y-14-y;
        if(gh_phys_abs(dx)>radius+5||gh_phys_abs(dy)>radius+12)continue;
        gh_people_knock(c,p,dx?(dx>0?1:-1):face,power);
    }
}
/* Return at most one small patrol shove. Far-away citizens keep their
   patrol state, but expensive debris and articulated contacts are local. */
static inline int gh_people_step(GhCrowd *c,const GhWreck *w,int px,int py,
                                  int attack,int frame){
    int width=w?w->gate:GH_TOWN_WIDTH,shove=0;
    if(c->resident_count>GH_PEOPLE_CAP&&(gh_phys_abs(px-c->last_x)>40||(frame&31)==0))
        gh_people_refresh(c,width,px);
    /* Distant residents retain their own positions and recover on a cheap
       staggered clock. Detailed structural contact resumes on promotion. */
    for(int id=frame&15;id<c->resident_count;id+=16){
        GhResident *a=&c->roster[id];if(a->slot)continue;
        if(a->down){a->down=(uint8_t)(a->down>16?a->down-16:0);continue;}
        int range=a->indoor?6:22;
        int lo=gh_phys_clamp(a->home-range,40,width-22),hi=gh_phys_clamp(a->home+range,40,width-22);
        int x=a->x+a->dir*4;
        if(x<=lo){x=lo;a->dir=1;}else if(x>=hi){x=hi;a->dir=-1;}
        a->x=(int16_t)x;a->phase+=4;
    }
    int rigBudget=gh_people_rig_budget(c),rigs=0;
    for(int i=0;i<c->count;++i){
        GhPerson *p=&c->person[i];
        int dx=px-p->x,near=gh_phys_abs(dx)<=GH_PEOPLE_VISIBLE;
        if(p->stun)--p->stun;
        if(p->cool)--p->cool;
        int oldx=p->x,oldy=p->y;
        if(w&&near&&!p->down&&!p->stun){
            for(int j=0;j<w->count&&!p->down;++j){
                const GhCollapse *b=&w->span[j];
                if(!b->active||gh_phys_abs(p->x-b->center)>150)continue;
                for(int k=0;k<b->count;++k){
                    const GhBlock *a=&b->block[k];
                    if(a->phase!=GH_TUMBLE||gh_phys_abs(a->vx)+gh_phys_abs(a->vy)<40||
                       gh_phys_abs(a->x-p->x)>a->w/2+6||
                       gh_phys_abs(a->y-(p->y-14))>a->h/2+12)continue;
                    gh_people_knock(c,p,a->vx<0?-1:1,gh_phys_clamp((gh_phys_abs(a->vx)+gh_phys_abs(a->vy))/24,2,5));
                    break;
                }
            }
        }
        if(p->down){
            --p->down;
            if((frame&3)==0&&p->vx)p->vx+=(p->vx<0?1:-1);
        }else{
            if(p->x<=p->lo)p->dir=1;
            if(p->x>=p->hi)p->dir=-1;
            if(p->enemy&&near&&gh_phys_abs(dx)<60&&gh_phys_abs(py-p->y)<25){
                p->dir=dx<0?-1:1;
                if(gh_phys_abs(dx)<13&&!attack&&!p->cool){
                    p->cool=45;
                    if(!shove)shove=dx<0?-4:4;
                }
            }
            p->vx=(int8_t)(p->enemy&&near&&gh_phys_abs(dx)<60?p->dir:((frame+i)&1)?0:p->dir);
        }
        int nx=gh_phys_clamp(p->x+p->vx,26,width-22);
        nx=gh_people_wall(w,p->x,p->y,nx);
        if(nx==p->x&&p->vx){p->dir=-p->dir;p->vx=0;}
        p->x=(int16_t)nx;
        int next=p->y+p->vy;
        if(p->vy>=0){
            int floor=gh_people_top(w,p->x,p->y,next);
            if(next>=floor){next=floor;p->vy=0;}
            else if((frame&1)==0&&p->vy<10)++p->vy;
        }else if((frame&1)==0)++p->vy;
        p->y=(int16_t)gh_phys_clamp(next,18,GH_GROUND);
        if(oldx!=p->x&&!p->down)++p->phase;
        if(!near||!p->down||rigs>=rigBudget)gh_r_reset(&p->rig);
        else if(p->rig.ticks){
            ++rigs;gh_r_tick_quality(&p->rig,p->x-oldx,p->y-oldy,0,c->ragdolls);
        }
        gh_people_store(c,p);
    }
    return shove;
}
#endif
