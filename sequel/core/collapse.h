#ifndef GH_COLLAPSE_H
#define GH_COLLAPSE_H
#include "physics.h"

/* A bay has a load-bearing pier or room and a walkable slab. One mask
   identifies the supports of each slab, including spans across empty bays.
   Supports always precede what they carry. Only fixed blocks can obstruct
   travel, so a heap of rubble can never trap the player. */
enum { GH_BLOCKS=32 };
enum { GH_PIER, GH_ROOM, GH_BEAM, GH_CAP };
enum { GH_FIXED, GH_TUMBLE, GH_RUBBLE, GH_HELD };
typedef struct {
    uint32_t supports;
    int16_t x,y;                   /* world pixel centre */
    int8_t vx,vy,rx,ry;            /* Q4 speed and subpixel remainders */
    uint8_t w,h,kind,material;
    uint8_t hp,max_hp,phase;
    int8_t tilt;                   /* vertical offset at right edge */
} GhBlock;
typedef struct {
    GhBlock block[GH_BLOCKS];
    uint32_t fixed,piers;
    int16_t center;
    uint8_t style,count,broken,active,open_frame;
} GhCollapse;

static inline uint32_t gh_collapse_add(GhCollapse *c,int x,int bottom,int w,int h,
                                      int kind,int mat,int hp,uint32_t supports){
    uint32_t bit=1u<<c->count;
    GhBlock *b=&c->block[c->count++];
    *b=(GhBlock){.x=x,.y=bottom-h/2,.w=w,.h=h,.kind=kind,.material=mat,
        .hp=hp,.max_hp=hp,.supports=supports};
    c->fixed|=bit;
    if(kind==GH_PIER)c->piers|=bit;
    return bit;
}
static inline void gh_collapse_init(GhCollapse *c,int center,int floor,int style,
                                    unsigned seed,int difficulty){
    /* Five bays, read from the street up. Each pair of masks specifies
       occupied bays and the continuous deck directly above them.
       Viaduct, tiered tower, high gantry, vault, refinery, skybridge. */
    static const uint8_t plan[8][4][2]={
        {{21,31},{10,10}},
        {{31,31},{14,14},{6,6},{4,4}},
        {{17,17},{17,31},{21,31}},
        {{27,31},{31,31},{14,14}},
        {{31,31},{27,27},{9,9},{8,8}},
        {{27,27},{27,31},{31,31},{17,17}},
        {{31,31},{14,14},{4,4}}, /* detached townhouses */
        {{31,31},{31,31}}       /* terraced houses / shops */
    };
    *c=(GhCollapse){0};
    c->center=(int16_t)center;
    c->style=(uint8_t)gh_phys_clamp(style,0,7);
    /* Keep variation independent of the caller's seed spacing. */
    uint32_t roll=seed*1664525u+1013904223u;
    int stride=26+2*(int)((roll>>12)%3), rise=24+2*(int)((roll>>24)&3u);
    int mirror=roll&1?-1:1;
    uint32_t slabs[5]={0};
    const uint8_t (*layout)[2]=plan[c->style];
    for(int level=0;level<4 && layout[level][0];++level){
        uint32_t pillar[5]={0};
        int rooms=layout[level][0],deck=layout[level][1];
        int next=level<3?layout[level+1][0]:0;
        int bottom=floor-level*rise;
        /* Alternate a broad lobby with a central support in the vault.
           The gantry can gain a second crane cabin above the open span. */
        if((seed&4u) && !level && c->style==3)rooms|=4;
        if((seed&8u) && level==2 && c->style==2)rooms|=2;
        for(int i=0;i<5;++i)if(rooms&(1<<i)){
            roll=roll*1664525u+1013904223u;
            int x=center+(i-2)*stride*mirror;
            int w=level?stride-2:12+2*(int)((roll>>16)&7u);
            int mat=(int)(roll>>30);
            int heavy=mat==GH_MAT_BRICK || mat==GH_MAT_METAL;
            int hp=1+heavy+(heavy && !level && difficulty>=6 && (roll&8u));
            pillar[i]=gh_collapse_add(c,x,bottom,w,rise-6,level?GH_ROOM:GH_PIER,
                                      mat,hp,slabs[i]);
        }
        for(int i=0;i<5;++i)if(deck&(1<<i)){
            uint32_t supports=pillar[i];
            if(!supports){
                /* A suspended segment transfers its load to both ends. */
                for(int j=i-1;j>=0;--j)if(pillar[j]){supports|=pillar[j];break;}
                for(int j=i+1;j<5;++j)if(pillar[j]){supports|=pillar[j];break;}
            }
            int mat=(int)((roll>>(3*i))&3u);
            int kind=(next&(1<<i))?GH_BEAM:GH_CAP;
            slabs[i]=gh_collapse_add(c,center+(i-2)*stride*mirror,bottom-rise+6,
                                     stride,6,kind,mat,1+(mat==GH_MAT_METAL),supports);
        }
    }
}

/* Real cutaway floors: keep the existing support graph and detached-body
   solver, but use individual slender columns rather than solid rooms.
   Steel frames carry glazed commercial elevations; glazing itself does
   not masquerade as a load-bearing pillar. */
static inline void gh_collapse_open_property(GhCollapse *c,int material){
    c->open_frame=1;
    int structure=material==GH_MAT_GLASS?GH_MAT_METAL:material;
    for(int i=0;i<c->count;i++){
        GhBlock *b=&c->block[i];
        if(b->kind==GH_PIER||b->kind==GH_ROOM){
            b->w=(uint8_t)(b->kind==GH_PIER?10+(i&1)*2:8);
            b->material=(uint8_t)structure;
            b->hp=b->max_hp=(uint8_t)(structure==GH_MAT_METAL?3:structure==GH_MAT_BRICK?2:1);
        }else{
            b->material=(uint8_t)(structure==GH_MAT_WOOD?GH_MAT_WOOD:GH_MAT_METAL);
            b->hp=b->max_hp=(uint8_t)(b->material==GH_MAT_METAL?2:1);
        }
    }
}
static inline int gh_collapse_clear(const GhCollapse *c){
    return (c->fixed&c->piers)==0;
}
static inline int gh_collapse_target(const GhCollapse *c,int x){
    int target=c->center,best=32767;
    for(uint32_t bits=c->fixed&c->piers;bits;bits&=bits-1){
        int bx=c->block[__builtin_ctz(bits)].x,dx=gh_phys_abs(bx-x);
        if(dx<best){target=bx;best=dx;}
    }
    return target;
}
static inline int gh_collapse_top(const GhCollapse *c,int x,int old_y,int new_y){
    int result=999;
    if(gh_phys_abs(x-c->center)>75 || new_y<old_y)return result;
    for(uint32_t bits=c->fixed;bits;bits&=bits-1){
        const GhBlock *b=&c->block[__builtin_ctz(bits)];
        int y=b->y-b->h/2;
        if(y>=old_y && y<=new_y && y<result && x>=b->x-b->w/2 && x<b->x+b->w/2)
            result=y;
    }
    return result;
}
static inline int gh_collapse_wall(const GhCollapse *c,int x,int y,int next_x){
    if(x==next_x)return next_x; /* Neither strict crossing can occur. */
    if((x<c->center-81 && next_x<c->center-81) ||
       (x>c->center+81 && next_x>c->center+81))return next_x;
    for(uint32_t bits=c->fixed&c->piers;bits;bits&=bits-1){
        const GhBlock *b=&c->block[__builtin_ctz(bits)];
        int left=b->x-b->w/2-6,right=b->x+b->w/2+6;
        if(y<=b->y-b->h/2)continue;
        if(x<=left && next_x>left)next_x=left;
        if(x>=right && next_x<right)next_x=right;
    }
    return next_x;
}

static inline void gh_collapse_release(GhCollapse *c,int index,int vx,int vy){
    GhBlock *b=&c->block[index];
    b->phase=GH_TUMBLE;
    b->hp=0;
    b->vx=(int8_t)vx;b->vy=(int8_t)vy;
    c->fixed&=~(1u<<index);
    ++c->broken;
    c->active=1;
}
/* Bottom-up failure pass. A cantilever stays up while either end holds.
   Higher courses inherit motion from the support they have just lost. */
static inline void gh_collapse_loads_impl(GhCollapse *c,int reference){
    for(uint32_t bits=c->fixed&~c->piers;bits;bits&=bits-1){
        int i=__builtin_ctz(bits);
        GhBlock *b=&c->block[i];
        if(b->supports&c->fixed)continue;
        GhBlock *base=&c->block[__builtin_ctz(b->supports)];
        int side=b->x<base->x?-1:b->x>base->x?1:(i&1?1:-1);
        gh_collapse_release(c,i,base->vx/2+side*7,-(i&3)*3);
    }
    /* A heap on a surviving roof rides out the initial collapse. When
       that roof goes too, wake the heap without scoring a second break. */
    /* Only detached blocks can be resting on a roof. The fixed mask is
       stable throughout this wake loop; neither branch changes it. */
    uint32_t valid=c->count==32?UINT32_MAX:((1u<<c->count)-1u);
    uint32_t released=valid&~c->fixed;
    for(int i=0;i<c->count;++i){
        if(!reference){
            if(!released)break;
            i=__builtin_ctz(released);
            released&=released-1u;
        }
        GhBlock *b=&c->block[i];
        if(b->phase==GH_RUBBLE && b->supports && !(b->supports&c->fixed)){
            b->phase=GH_TUMBLE;
            c->active=1;
        }
    }
}
static inline void gh_collapse_loads(GhCollapse *c){
    gh_collapse_loads_impl(c,0);
}
static inline int gh_collapse_strike_impl(GhCollapse *c,GhPhysics *p,int x,int y,
                                          int radius,int power,int face,int reference){
    if(power<1 || radius<0 || gh_phys_abs(x-c->center)>75+radius)return 0;
    int hits=0,rad2=radius*radius;
    uint32_t before=c->fixed;
    for(uint32_t bits=c->fixed;bits;bits&=bits-1){
        int i=__builtin_ctz(bits);
        GhBlock *b=&c->block[i];
        int dx=gh_phys_abs(x-b->x)-b->w/2,dy=gh_phys_abs(y-b->y)-b->h/2;
        /* A separated axis cannot overlap the circular strike. Keep
           inclusive tangency and the old exact squared-distance test. */
        if(!reference&&(dx>radius||dy>radius))continue;
        if(dx<0)dx=0;
        if(dy<0)dy=0;
        if(dx*dx+dy*dy>rad2)continue;
        ++hits;
        int turn=power>1 && x!=b->x?(b->x>x?1:-1):face;
        int broken=power>=b->hp;
        if(broken){
            /* A diving hit drives the slab down through the next storey.
               Side hits kick a lower pier up and across the street. */
            int down=power>=2 && y<=b->y;
            int kick=down?10+(i&7):24+8*gh_phys_clamp(power,1,5)+(i&7);
            gh_collapse_release(c,i,turn*kick,down?48:-(24+3*(i&7)));
        }else b->hp=(uint8_t)(b->hp-power);
        if(hits<=3)gh_phys_burst(p,b->x,b->y,turn,b->material,broken);
    }
    /* HP-only damage does not change any support or roof occupancy.
       Propagate only on a topology change; keep the old reference path
       for exact replay comparisons. */
    if(hits&&(reference||c->fixed!=before))gh_collapse_loads_impl(c,reference);
    return hits;
}
static inline int gh_collapse_strike(GhCollapse *c,GhPhysics *p,int x,int y,
                                     int radius,int power,int face){
    return gh_collapse_strike_impl(c,p,x,y,radius,power,face,0);
}
static inline void gh_collapse_rest(GhBlock *b,int bottom,uint32_t support,int i){
    b->phase=GH_RUBBLE;
    b->vx=b->vy=b->rx=b->ry=0;
    b->w=(uint8_t)(b->w/2+2);b->h=(uint8_t)(2+2*(i%3));
    b->y=(int16_t)(bottom-b->h/2);b->tilt=0;
    b->supports=support;
}
/* The winch guide uses the same Q4 integration and contact rules as
   live debris. Neither calculation disturbs the structure or particles. */
static inline void gh_collapse_advance(GhBlock *b){
    int sx=b->rx+b->vx,sy=b->ry+b->vy;
    b->x=(int16_t)(b->x+sx/16);b->rx=(int8_t)(sx%16);
    b->y=(int16_t)(b->y+sy/16);b->ry=(int8_t)(sy%16);
    b->vy=(int8_t)gh_phys_clamp(b->vy+5,-96,104);
}
/* Return 2 for a landing (including a corner), 1 for a side hit. */
static inline int gh_collapse_axis(const GhBlock *a,const GhBlock *b,int ox,int oy){
    int w=(a->w+b->w)/2,h=(a->h+b->h)/2;
    int dx=a->x-b->x,dy=a->y-b->y;
    if(gh_phys_abs(dx)>=w || gh_phys_abs(dy)>=h)return 0;
    int down=oy<=b->y-h && a->vy>0;
    int side=(ox<=b->x-w && a->vx>0) || (ox>=b->x+w && a->vx<0);
    return down?2:side;
}
/* Swept contacts only. A heavy falling slab can punch through a floor.
   A kicked pier can shear off a neighbouring column before it lands.
   A glancing blow rebounds rather than damaging a block every tick. */
static inline void gh_collapse_contact_impl(GhCollapse *c,GhPhysics *p,GhBlock *a,int ox,int oy,int reference){
    /* A purely upward/stationary fragment cannot satisfy either
       swept-contact direction. No candidate can mutate it in that case. */
    if(!reference && !a->vx && a->vy<=0)return;
    /* Fixed bay centres are within 60 px of the span origin. Both
       halves are at most 15 px wide. Long throws leave this region. */
    if(!reference && gh_phys_abs(a->x-c->center)>90)return;
    for(uint32_t bits=c->fixed;bits;bits&=bits-1){
        int i=__builtin_ctz(bits);
        GhBlock *b=&c->block[i];
        int axis=gh_collapse_axis(a,b,ox,oy);
        if(!axis)continue;
        int down=axis==2;
        int w=(a->w+b->w)/2,h=(a->h+b->h)/2;
        int dx=a->x-b->x;
        int speed=down?a->vy:gh_phys_abs(a->vx);
        int face=a->vx<0?-1:1;
        if(down && speed<24){
            /* A flat fragment can bridge two intact slabs. Let it settle
               on the first contact instead of shuttling between them. */
            a->x=(int16_t)gh_phys_clamp(a->x,b->x-b->w/2+2,b->x+b->w/2-2);
            gh_collapse_rest(a,b->y-b->h/2,1u<<i,(int)(a-c->block));
            return;
        }
        if(speed>=24){
            int damage=speed>=48?2:1;
            if(damage>=b->hp){
                gh_collapse_release(c,i,a->vx*3/4,down?a->vy*2/3:-22);
                gh_phys_burst(p,b->x,b->y,face,b->material,0);
                continue;
            }
            b->hp=(uint8_t)(b->hp-damage);
        }
        if(down){
            a->y=(int16_t)(b->y-h);a->vy=(int8_t)(-a->vy/3);
            /* Shed slow fragments sideways off a surviving roof. */
            a->vx=(int8_t)(dx<0?-24:24);
        }else{
            a->x=(int16_t)(b->x-face*w);a->vx=(int8_t)(-a->vx/3);
        }
    }
}
static inline void gh_collapse_contact(GhCollapse *c,GhPhysics *p,GhBlock *a,int ox,int oy){
    gh_collapse_contact_impl(c,p,a,ox,oy,0);
}
static inline void gh_collapse_step_impl(GhCollapse *c,GhPhysics *p,int floor,int reference){
    if(!c->active)return;
    c->active=0;
    uint32_t before=c->fixed;
    /* Fixed blocks never need integration. Traverse only released slots
       in the original ascending order, including blocks released by a
       contact earlier in this same tick. No persistent mask or save field. */
    uint32_t valid=c->count==32?UINT32_MAX:((1u<<c->count)-1u);
    uint32_t todo=valid&~c->fixed;
    for(int i=0;i<c->count;++i){
        if(!reference){
            if(!todo)break;
            i=__builtin_ctz(todo);
            todo&=todo-1u;
        }
        GhBlock *b=&c->block[i];
        if(b->phase!=GH_TUMBLE)continue;
        int ox=b->x,oy=b->y;
        gh_collapse_advance(b);
        b->tilt=(int8_t)gh_phys_clamp(b->tilt+(b->vx<0?-1:1),-8,8);
        if(c->fixed && (ox!=b->x || oy!=b->y)){
            uint32_t prior=c->fixed;
            gh_collapse_contact_impl(c,p,b,ox,oy,reference);
            if(!reference && c->fixed!=prior){
                /* The scalar loop would see newly released HIGHER slots
                   this tick, but lower/equal slots only next tick. */
                uint32_t bit=1u<<i;
                todo|=(prior&~c->fixed)&~(bit|(bit-1u));
            }
        }
        if(b->phase==GH_RUBBLE)continue;
        if(b->y+b->h/2>=floor && b->vy>0){
            if(b->vy>54 && b->material!=GH_MAT_GLASS){
                b->y=(int16_t)(floor-b->h/2);b->vy=(int8_t)(-b->vy/3);
                b->vx=(int8_t)(b->vx/2);b->tilt=0;
            }else{
                gh_collapse_rest(b,floor,0,i);
                continue;
            }
        }
        c->active=1;
    }
    if(c->fixed!=before)gh_collapse_loads_impl(c,reference);
}
static inline void gh_collapse_step(GhCollapse *c,GhPhysics *p,int floor){
    gh_collapse_step_impl(c,p,floor,0);
}
#endif
