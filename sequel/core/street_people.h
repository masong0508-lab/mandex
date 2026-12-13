#ifndef GH_STREET_PEOPLE_H
#define GH_STREET_PEOPLE_H
/* Included after market dimensions and the structural/ragdoll types.
   A small streamed population shares the actual floor and wall tests.
   Never turn an optional person into a required property permit. */
enum { GH_PEOPLE_CAP=14, GH_PEOPLE_VISIBLE=192 };
typedef struct {
    int16_t x,y,home,lo,hi;
    int8_t vx,vy,dir;
    uint8_t enemy,outfit,phase,down,stun,cool,indoor;
    GhRagdoll rig;
} GhPerson;
typedef struct {
    GhPerson person[GH_PEOPLE_CAP];
    uint8_t count,pedestrians,enemies,detail,ragdolls,menu,row,initialized;
} GhCrowd;
static inline void gh_people_defaults(GhCrowd *c){
    if(c->initialized)return;
    *c=(GhCrowd){.pedestrians=1,.enemies=1,.detail=1,.ragdolls=1,.initialized=1};
}
static inline int gh_people_density(int level,int enemy){
    static const uint8_t civilians[]={0,3,6,10},patrols[]={0,1,2,4};
    return (enemy?patrols:civilians)[gh_phys_clamp(level,0,3)];
}
static inline int gh_people_value(const GhCrowd *c,int row){
    return row==0?c->pedestrians:row==1?c->enemies:row==2?c->detail:c->ragdolls;
}
static inline void gh_people_set(GhCrowd *c,int row,int value){
    int n=gh_phys_clamp(value,0,row<2?3:2);
    if(row==0)c->pedestrians=(uint8_t)n;
    else if(row==1)c->enemies=(uint8_t)n;
    else if(row==2)c->detail=(uint8_t)n;
    else if(row==3)c->ragdolls=(uint8_t)n;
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
static inline void gh_people_begin(GhCrowd *c,const GhWreck *w,int district){
    c->count=0;c->menu=0;
    int n=gh_people_density(c->pedestrians,0),e=w?gh_people_density(c->enemies,1):0;
    int width=w?w->gate:GH_TOWN_WIDTH;
    for(int i=0;i<n+e&&i<GH_PEOPLE_CAP;++i){
        unsigned hash=gh_wreck_hash((unsigned)(district+1)*607u+(unsigned)i*131u+
                                    (w?(unsigned)w->number*79u+(unsigned)w->section*997u:0));
        int enemy=i>=n,home=176+(int)(hash%(unsigned)(width-220)),y=GH_GROUND,indoor=0,lo,hi;
        if(w&&w->count){
            const GhCollapse *b=&w->span[i%w->count];
            home=b->center+100+(int)(hash%17u);
            /* Residents of open frames occupy an intact lower floor.
               Only the floor itself supports them; collapse removes it. */
            if(!enemy&&b->open_frame&&i%3==0){
                for(int j=0;j<b->count;++j){
                    const GhBlock *a=&b->block[j];
                    if(a->kind!=GH_BEAM||a->phase!=GH_FIXED)continue;
                    home=a->x+a->w/3;
                    y=a->y-a->h/2;indoor=1;break;
                }
            }
        }
        home=gh_phys_clamp(home,100,width-35);
        lo=gh_phys_clamp(home-(indoor?6:22),40,width-22);
        hi=gh_phys_clamp(home+(indoor?6:22),40,width-22);
        GhPerson *p=&c->person[c->count++];
        *p=(GhPerson){.x=(int16_t)home,.y=(int16_t)y,.home=(int16_t)home,
            .lo=(int16_t)lo,.hi=(int16_t)hi,.dir=(hash&1)?1:-1,
            .enemy=(uint8_t)enemy,.outfit=(uint8_t)((hash>>9)%5u),.indoor=(uint8_t)indoor,
            .phase=(uint8_t)(hash&31u)};
    }
}
static inline void gh_people_knock(GhCrowd *c,GhPerson *p,int face,int power){
    if(p->down||p->stun)return;
    p->down=(uint8_t)(p->enemy?78:108);
    p->stun=12;p->vx=(int8_t)(face*gh_phys_clamp(power+1,2,6));p->vy=-4;
    if(c->ragdolls)gh_r_hit(&p->rig,face*(6+power*3),-8);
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
        if(!c->ragdolls||!near||!p->down)gh_r_reset(&p->rig);
        else if(p->rig.ticks)
            gh_r_tick_quality(&p->rig,p->x-oldx,p->y-oldy,0,c->ragdolls);
    }
    return shove;
}
#endif
