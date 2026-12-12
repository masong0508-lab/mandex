#ifndef GH_PHYSICS_H
#define GH_PHYSICS_H
#include <stdint.h>

/* Small, deterministic Q4 physics pool shared by all four builds.
   World positions fit int16_t even at the widest 1072-pixel worksite.
   Debris never blocks an objective or becomes a new save dependency. */
enum { GH_PHYS_Q=16, GH_SHARDS=24, GH_PROPS=10, GH_POSE_JOINTS=4 };
enum { GH_MAT_WOOD, GH_MAT_METAL, GH_MAT_BRICK, GH_MAT_GLASS };
enum { GH_POSE_HEAD, GH_POSE_HAND, GH_POSE_LEG_A, GH_POSE_LEG_B };
typedef struct {
    int16_t x,y,vx,vy;
    uint16_t life;
    uint8_t material,size,hp,angle;
} GhBody;
enum { GH_FRAME_NONE, GH_FRAME_STANDING, GH_FRAME_TIPPING, GH_FRAME_FALLING, GH_FRAME_RUIN };
typedef struct {
    int16_t x,y,vy;
    int8_t tilt,turn;
    uint8_t hp[2],phase,ticks,material;
} GhFrame;
typedef struct {
    GhBody shards[GH_SHARDS],props[GH_PROPS];
    int16_t pose[GH_POSE_JOINTS],pose_v[GH_POSE_JOINTS];
    uint8_t cursor,active,prop_count;
    GhFrame frame, frame_b, loft;
    uint32_t shard_mask;
    /* Optional authored stacks: one-based support index, zero if free. */
    uint8_t stacked[GH_PROPS];
} GhPhysics;
static inline int gh_phys_abs(int n){return n<0?-n:n;}
static inline int gh_phys_clamp(int n,int lo,int hi){return n<lo?lo:n>hi?hi:n;}
static inline void gh_phys_clear(GhPhysics *p){
    *p=(GhPhysics){0};
}
static inline void gh_phys_prop(GhPhysics *p,int x,int floor,int material){
    if(p->prop_count>=GH_PROPS)return;
    GhBody *b=&p->props[p->prop_count++];
    *b=(GhBody){.x=x*GH_PHYS_Q,.y=(floor-5)*GH_PHYS_Q,.life=1,
        .material=(uint8_t)material,.size=5,.hp=2};
}
/* Add one real cargo body resting on a lower, existing prop. Parents
   precede their children in the fixed pool, so failure propagates upward
   in a single integration pass. No heap or new collision geometry. */
static inline int gh_phys_stack(GhPhysics *p,int parent,int material){
    if(parent<0||parent>=p->prop_count||p->prop_count>=GH_PROPS||
       !p->props[parent].hp)return 0;
    GhBody *a=&p->props[parent];
    int i=p->prop_count;
    gh_phys_prop(p,a->x/GH_PHYS_Q,a->y/GH_PHYS_Q-a->size,material);
    p->props[i].x=a->x;
    p->props[i].y=(int16_t)(a->y-(a->size+p->props[i].size)*GH_PHYS_Q);
    p->stacked[i]=(uint8_t)(parent+1);
    return 1;
}
static inline int gh_phys_stack_supported(const GhPhysics *p,int i){
    int parent=p->stacked[i]-1;
    if(parent<0||parent>=i)return 0;
    const GhBody *b=&p->props[i],*a=&p->props[parent];
    return a->hp&&!a->vx&&!a->vy&&!b->vx&&!b->vy &&
        a->x==b->x && a->y-b->y==(a->size+b->size)*GH_PHYS_Q;
}
static inline void gh_phys_frame_init(GhFrame *f,int x,int floor,int material){
    *f=(GhFrame){.x=(int16_t)x,.y=(int16_t)((floor-38)*GH_PHYS_Q),
        .hp={2,2},.phase=GH_FRAME_STANDING,.material=(uint8_t)material};
}
static inline void gh_phys_frame(GhPhysics *p,int x,int floor,int material){
    gh_phys_frame_init(&p->frame,x,floor,material);
}
/* The far canopy carries a second deck. Its height is deliberately
   reachable with the original 42-pixel jump, without changing gravity. */
static inline int gh_phys_deck_y(const GhFrame *f){return f->y/GH_PHYS_Q-3;}
static inline void gh_phys_loft(GhPhysics *p,int material){
    int floor=gh_phys_deck_y(&p->frame);
    gh_phys_frame_init(&p->loft,p->frame.x,floor,material);
    p->loft.y=(int16_t)((floor-30)*GH_PHYS_Q);
}
static inline const GhFrame *gh_phys_deck(const GhPhysics *p,int xq,int oldq,int newq){
    if(!p->loft.phase||p->frame.phase!=GH_FRAME_STANDING)return 0;
    const GhFrame *best=0;
    int best_y=0;
    for(int i=0;i<2;++i){
        const GhFrame *f=i?&p->loft:&p->frame;
        /* Reject unavailable or horizontally disjoint decks before
           converting their height; retain the lower-index tie rule. */
        if(f->phase!=GH_FRAME_STANDING ||
           gh_phys_abs(xq-f->x*GH_PHYS_Q)>22*GH_PHYS_Q)continue;
        int y=gh_phys_deck_y(f)*GH_PHYS_Q;
        if(oldq<=y && newq>=y && (!best || y<best_y)){best=f;best_y=y;}
    }
    return best;
}
static inline int gh_phys_ruins(const GhPhysics *p){
    return (p->frame.phase==GH_FRAME_RUIN)+(p->frame_b.phase==GH_FRAME_RUIN);
}
static inline int gh_phys_destroyed(const GhPhysics *p){
    int count=0;
    for(int i=0;i<p->prop_count;++i)count+=!p->props[i].hp;
    return count;
}
static inline unsigned gh_phys_slot(uint32_t mask,unsigned cursor){
    uint32_t free_mask=(~mask)&((1u<<GH_SHARDS)-1u);
    uint32_t tail=free_mask&(~0u<<cursor);
    return tail?(unsigned)__builtin_ctz(tail):
           free_mask?(unsigned)__builtin_ctz(free_mask):cursor;
}
static inline void gh_phys_burst(GhPhysics *p,int x,int y,int face,int material,int broken){
    int n=broken?10:4;
    for(int i=0;i<n;++i){
        /* Same circular free-slot policy without scanning all 24 slots. */
        unsigned k=gh_phys_slot(p->shard_mask,p->cursor);
        p->shard_mask|=1u<<k;
        p->cursor=(uint8_t)((k+1)%GH_SHARDS);
        GhBody *b=&p->shards[k];
        int side=(i%3==0?-face:face);
        *b=(GhBody){.x=(int16_t)(x*GH_PHYS_Q),.y=(int16_t)((y+i%5-2)*GH_PHYS_Q),
          .vx=(int16_t)(side*(12+(i%5)*9+(broken?12:0))),
          .vy=(int16_t)(-18-(i%4)*9),.life=(uint16_t)(180+i*5),
          .material=(uint8_t)material,.size=(uint8_t)(broken&&i%3==0?3:1+i%2),
          .angle=(uint8_t)i};
    }
    p->active=1;
}
static inline void gh_phys_kick(GhPhysics *p,int face,int strength){
    static const int weights[GH_POSE_JOINTS]={1,3,-2,2};
    for(int i=0;i<GH_POSE_JOINTS;++i)
        p->pose_v[i]=(int16_t)gh_phys_clamp(p->pose_v[i]+face*strength*weights[i],-64,64);
    p->active=1;
}
static inline int gh_phys_pose(const GhPhysics *p,int joint){
    return p->pose[joint]/GH_PHYS_Q;
}
static inline void gh_phys_break_prop(GhPhysics *p,GhBody *b,int face){
    int x=b->x/GH_PHYS_Q,y=b->y/GH_PHYS_Q,mat=b->material;
    b->hp=0;b->life=0;
    p->stacked[b-p->props]=0;
    gh_phys_burst(p,x,y,face,mat,1);
}
/* Shared upright damage transition: punch and landing-load damage
   produce the same cracks, tipping, buckling and debris. */
static inline void gh_phys_damage_upright(GhPhysics *p,GhFrame *f,int side,int floor,int face){
    if(!f->hp[side])return;
    int sx=f->x+(side?18:-18);
    --f->hp[side];
    gh_phys_burst(p,sx,floor-20,face,f->material,!f->hp[side]);
    if(!f->hp[side]){
        if(!f->hp[1-side])f->phase=GH_FRAME_FALLING;
        else{
            f->phase=GH_FRAME_TIPPING;
            f->turn=(int8_t)(side?1:-1);
            f->ticks=12;
        }
    }
}
/* Optional canopy uprights are hit only in range and facing. */
static inline int gh_phys_punch_one_frame(GhPhysics *p,GhFrame *f,int x,int y,int floor,int face){
    if(f->phase!=GH_FRAME_STANDING && f->phase!=GH_FRAME_TIPPING)return 0;
    if(y<floor-25 || y>floor)return 0;
    int best=-1,dist=27;
    for(int i=0;i<2;++i){
        int sx=f->x+(i?18:-18),dx=(sx-x)*face;
        if(f->hp[i] && dx>0 && dx<dist){best=i;dist=dx;}
    }
    if(best<0)return 0;
    gh_phys_damage_upright(p,f,best,floor,face);
    gh_phys_kick(p,-face,10);
    return 1;
}
static inline int gh_phys_punch_frame(GhPhysics *p,int x,int y,int floor,int face){
    if(p->loft.phase && p->frame.phase==GH_FRAME_STANDING &&
       gh_phys_punch_one_frame(p,&p->loft,x,y,gh_phys_deck_y(&p->frame),face))return 1;
    return gh_phys_punch_one_frame(p,&p->frame,x,y,floor,face) ||
           gh_phys_punch_one_frame(p,&p->frame_b,x,y,floor,face);
}
static inline int gh_phys_punch_prop(GhPhysics *p,int x,int y,int face){
    int best=-1,dist=27;
    for(int i=0;i<p->prop_count;++i){
        GhBody *b=&p->props[i];
        int dx=(b->x/GH_PHYS_Q-x)*face;
        if(b->hp && dx>0 && dx<dist && gh_phys_abs(b->y/GH_PHYS_Q-(y-12))<=19){
            best=i;dist=dx;
        }
    }
    if(best<0)return 0;
    GhBody *b=&p->props[best];
    p->stacked[best]=0;
    if(--b->hp==0)gh_phys_break_prop(p,b,face);
    else {
        b->vx=(int16_t)(face*48);b->vy=-22;
        gh_phys_burst(p,b->x/GH_PHYS_Q,b->y/GH_PHYS_Q,face,b->material,0);
    }
    gh_phys_kick(p,-face,10);
    return 1;
}
/* An intentional launch preserves the crate's health. A stationary or
   slowly moving prop can be used as a projectile without adding a pool. */
static inline int gh_phys_launch_candidate(const GhPhysics *p,int x,int y,int face){
    int best=-1,dist=23;
    for(int i=0;i<p->prop_count;++i){
        const GhBody *b=&p->props[i];
        int dx=(b->x/GH_PHYS_Q-x)*face;
        if(b->hp && dx>0 && dx<dist && gh_phys_abs(b->vx)<32 &&
           gh_phys_abs(b->y/GH_PHYS_Q-(y-12))<=19){best=i;dist=dx;}
    }
    return best;
}
static inline int gh_phys_launch_prop(GhPhysics *p,int x,int y,int face){
    int i=gh_phys_launch_candidate(p,x,y,face);
    if(i<0)return 0;
    static const int16_t speed[]={80,64,60,72};
    GhBody *b=&p->props[i];
    p->stacked[i]=0;
    b->vx=(int16_t)(face*speed[b->material&3]);b->vy=-24;
    gh_phys_kick(p,-face,12);
    return 1;
}
/* Swept side contact with an OPTIONAL upright. Test the approaching
   face, not merely a proximity radius, to avoid repeated overlap damage.
   Ordinary punches launch at 48 Q4 units and cannot trip this path. */
static inline int gh_phys_upright_contact(GhPhysics *p,GhFrame *f,GhBody *b,int ox,int ovx,int floor){
    if((f->phase!=GH_FRAME_STANDING && f->phase!=GH_FRAME_TIPPING) ||
       gh_phys_abs(ovx)<56)return 0;
    int radius=b->size*GH_PHYS_Q,face=ovx>0?1:-1;
    int top=f->y;
    /* A tipping beam's surviving upright is still near its original
       height, so use the actual supporting floor as the lower bound. */
    if(b->y+radius<top || b->y-radius>floor*GH_PHYS_Q)return 0;
    for(int n=0;n<2;++n){
        int side=face>0?n:1-n;
        int sx=(f->x+(side?18:-18))*GH_PHYS_Q;
        int plane=sx-face*(radius+3*GH_PHYS_Q);
        if(!f->hp[side] || (plane-ox)*face<0 || (b->x-plane)*face<0 ||
           (b->x-ox)*face<=0)continue;
        b->x=(int16_t)plane;b->vx=(int16_t)(-ovx/3);
        gh_phys_damage_upright(p,f,side,floor,face);
        /* Brittle containers can shatter; other materials rebound. */
        if(b->material==GH_MAT_GLASS && --b->hp==0)gh_phys_break_prop(p,b,-face);
        return 1;
    }
    return 0;
}
static inline int gh_phys_cargo_support_contact(GhPhysics *p,GhBody *b,int ox,int ovx,int ground){
    if(!b->hp || gh_phys_abs(ovx)<56)return 0;
    if(p->frame.phase==GH_FRAME_STANDING &&
       gh_phys_upright_contact(p,&p->loft,b,ox,ovx,gh_phys_deck_y(&p->frame)))return 1;
    if(gh_phys_upright_contact(p,&p->frame,b,ox,ovx,ground))return 1;
    return gh_phys_upright_contact(p,&p->frame_b,b,ox,ovx,ground);
}
static inline int gh_phys_stomp_prop(GhPhysics *p,int x,int floor,int face,int speed){
    if(speed<8)return 0;
    for(int i=0;i<p->prop_count;++i){
        GhBody *b=&p->props[i];
        if(!b->hp || gh_phys_abs(b->x/GH_PHYS_Q-x)>10 ||
           b->y/GH_PHYS_Q<floor-b->size-5)continue;
        gh_phys_break_prop(p,b,face);
        return 1;
    }
    return 0;
}
/* Landing shockwave is optional scenery damage only. Never touch
   mandatory mission gates, objective cargo, or props on other floors. */
static inline int gh_phys_slam(GhPhysics *p,int x,int y,int ground,int face){
    int hits=0;
    for(int i=0;i<p->prop_count;++i){
        GhBody *b=&p->props[i];
        int dx=b->x/GH_PHYS_Q-x;
        if(!b->hp || gh_phys_abs(dx)>24 ||
           gh_phys_abs(b->y/GH_PHYS_Q+b->size-y)>7)continue;
        gh_phys_break_prop(p,b,dx<0?-1:dx>0?1:face);
        ++hits;
    }
    const GhFrame *deck=gh_phys_deck(p,x*GH_PHYS_Q,y*GH_PHYS_Q,y*GH_PHYS_Q);
    if(deck){
        GhFrame *f=deck==&p->loft?&p->loft:&p->frame;
        int side=x>=f->x;
        if(!f->hp[side])side=1-side;
        int base=f==&p->loft?gh_phys_deck_y(&p->frame):ground;
        if(f->hp[side]){gh_phys_damage_upright(p,f,side,base,face);++hits;}
    }
    return hits;
}
/* A failed upright tips the span. The surviving upright then buckles
   under the load. During descent the span sweeps through cargo, and the
   ground flattens the tilt before the beam breaks into fragments. */
static inline int gh_phys_frame_tick(GhPhysics *p,GhFrame *f,int floor){
    if(f->phase==GH_FRAME_TIPPING){
        f->tilt=(int8_t)(f->tilt+f->turn);
        if(--f->ticks==0){
            int i=f->hp[0]?0:1;
            if(f->hp[i]){
                f->hp[i]=0;
                gh_phys_burst(p,f->x+(i?18:-18),floor-19,f->turn,f->material,1);
            }
            f->phase=GH_FRAME_FALLING;
        }
        return 1;
    }
    if(f->phase!=GH_FRAME_FALLING)return 0;
    int old_y=f->y/GH_PHYS_Q,old_tilt=f->tilt;
    f->vy=(int16_t)gh_phys_clamp(f->vy+4,0,96);
    f->y=(int16_t)gh_phys_clamp(f->y+f->vy,0,(floor-2)*GH_PHYS_Q);
    int y=f->y/GH_PHYS_Q;
    int limit=gh_phys_clamp(floor-2-y,0,15);
    f->tilt=(int8_t)gh_phys_clamp(f->tilt+f->turn,-limit,limit);
    for(int i=0;i<p->prop_count;++i){
        GhBody *b=&p->props[i];
        int dx=b->x/GH_PHYS_Q-f->x;
        if(!b->hp||gh_phys_abs(dx)>20+b->size)continue;
        int top=b->y/GH_PHYS_Q-b->size;
        int k=gh_phys_clamp(dx,-20,20);
        if(old_y+k*old_tilt/20+2<=top && y+k*f->tilt/20+2>=top)
            gh_phys_break_prop(p,b,f->turn?f->turn:1);
    }
    if(y>=floor-2){
        f->phase=GH_FRAME_RUIN;
        f->vy=0;
        gh_phys_burst(p,f->x-12,floor-4,-1,f->material,1);
        gh_phys_burst(p,f->x+12,floor-4,1,f->material,1);
    }
    return 1;
}
static inline int gh_phys_loft_tick(GhPhysics *p,int floor){
    GhFrame *f=&p->loft;
    if(!f->phase || f->phase==GH_FRAME_RUIN)return 0;
    int supported=p->frame.phase==GH_FRAME_STANDING;
    if(!supported && (f->phase==GH_FRAME_STANDING || f->phase==GH_FRAME_TIPPING)){
        f->hp[0]=f->hp[1]=0;
        f->phase=GH_FRAME_FALLING;
        f->turn=p->frame.turn?p->frame.turn:1;
    }
    if(f->phase==GH_FRAME_STANDING)return 0;
    int active=gh_phys_frame_tick(p,f,supported?gh_phys_deck_y(&p->frame):floor);
    if(supported && f->phase==GH_FRAME_RUIN){
        /* The upper beam has landed on the lower deck: load failure. */
        GhFrame *base=&p->frame;
        base->hp[0]=0;base->phase=GH_FRAME_TIPPING;
        base->turn=-1;base->ticks=12;
        gh_phys_burst(p,base->x-18,floor-20,-1,base->material,1);
    }
    return active;
}
static inline int gh_phys_supported(const GhBody *b,int floor,int roof,int l,int r){
    return b->y==(floor-b->size)*GH_PHYS_Q ||
        (l<=r && b->y==(roof-b->size)*GH_PHYS_Q &&
         b->x>=l*GH_PHYS_Q && b->x<=r*GH_PHYS_Q);
}
/* One-way roof and solid ground contacts. Integer restitution and friction
   depend on material; resting bodies stop doing integration work. */
static inline void gh_phys_integrate(GhBody *b,int width,int floor,int roof,int l,int r,int wall){
    int radius=b->size*GH_PHYS_Q, bottom=(floor-b->size)*GH_PHYS_Q;
    if(!b->vx&&!b->vy && gh_phys_supported(b,floor,roof,l,r))return;
    int ox=b->x,oy=b->y;
    int nx=ox+b->vx,ny=oy+b->vy;
    int vy=gh_phys_clamp(b->vy+4,-96,96),vx=b->vx;
    if(wall>=0 && ny>(roof-b->size)*GH_PHYS_Q){
        int w=wall*GH_PHYS_Q;
        if(ox<=w-radius && nx>w-radius){nx=w-radius;vx=-vx/2;}
        else if(ox>=w+radius && nx<w+radius){nx=w+radius;vx=-vx/2;}
    }
    if(nx<radius || nx>width*GH_PHYS_Q-radius){
        nx=gh_phys_clamp(nx,radius,width*GH_PHYS_Q-radius);vx=-vx/2;
    }
    int roof_y=(roof-b->size)*GH_PHYS_Q;
    if(l<=r && nx>=l*GH_PHYS_Q && nx<=r*GH_PHYS_Q &&
       oy<=roof_y && ny>=roof_y && b->vy>=0)bottom=roof_y;
    if(ny>=bottom){
        ny=bottom;
        int restitution=b->material==GH_MAT_METAL?3:b->material==GH_MAT_GLASS?2:1;
        /* Rebound from the incoming speed. Adding the next gravity step
           at contact can keep a metal prop bouncing at subpixel height. */
        vy=b->vy>14?-b->vy*restitution/5:0;
        vx=vx*(b->material==GH_MAT_METAL?5:3)/6;
        if(gh_phys_abs(vx)<4)vx=0;
    }
    b->x=(int16_t)nx;b->y=(int16_t)ny;
    b->vx=(int16_t)vx;b->vy=(int16_t)vy;
    if(vx||vy)b->angle=(uint8_t)((b->angle+(vx<0?7:1))&7);
}
static inline int gh_phys_body_step(GhPhysics *p,GhBody *b,int width,int floor,int roof,int l,int r,int wall){
    const GhFrame *f=gh_phys_deck(p,b->x+b->vx,b->y+b->size*GH_PHYS_Q,floor*GH_PHYS_Q);
    if(f){
        int deck=gh_phys_deck_y(f),nx=b->x+b->vx;
        int normal=l<=r && nx>=l*GH_PHYS_Q && nx<=r*GH_PHYS_Q &&
            b->y+b->size*GH_PHYS_Q<=roof*GH_PHYS_Q;
        if(!normal || deck<roof){roof=deck;l=f->x-22;r=f->x+22;}
    }
    gh_phys_integrate(b,width,floor,roof,l,r,wall);
    return !!(b->vx||b->vy||!gh_phys_supported(b,floor,roof,l,r));
}
/* Same ordered momentum transfers. A compact slot list is a temporary
   snapshot of live cargo, not a reordered physics pool. Retest hp on
   every contact because an earlier pair can destroy either participant. */
static inline int gh_phys_pair_pass(GhPhysics *p,const uint8_t *slots,int count,int reference){
    int active=0;
    for(int a_slot=0;a_slot<count;++a_slot){
        int i=slots?slots[a_slot]:a_slot;
        GhBody *a=&p->props[i];
        if(!reference && !a->hp)continue;
        for(int b_slot=a_slot+1;b_slot<count;++b_slot){
            int j=slots?slots[b_slot]:b_slot;
            GhBody *b=&p->props[j];
            /* A fatal contact retains its impulse and debris, but that
               source cannot transfer momentum again after destruction. */
            if(!a->hp){if(!reference)break;continue;}
            if(!b->hp)continue;
            int rel=a->vx-b->vx;
            if(!reference && !rel)continue;
            int dx=b->x-a->x,dy=b->y-a->y;
            if(gh_phys_abs(dx)>(a->size+b->size)*GH_PHYS_Q ||
               gh_phys_abs(dy)>8*GH_PHYS_Q || !rel ||
               (dx>0&&rel<0)||(dx<0&&rel>0))continue;
            int av=a->vx,bv=b->vx;
            a->vx=(int16_t)((av+3*bv)/4);b->vx=(int16_t)((bv+3*av)/4);
            if(gh_phys_abs(rel)>=32){
                if(--a->hp==0)gh_phys_break_prop(p,a,rel>0?-1:1);
                if(--b->hp==0)gh_phys_break_prop(p,b,rel>0?1:-1);
            }
            active=1;
        }
    }
    return active;
}
static inline int gh_phys_cargo_pairs(GhPhysics *p,int moving,int dead,int reference){
    if(reference)return gh_phys_pair_pass(p,0,p->prop_count,1);
    if(!moving||p->prop_count-dead<2)return 0;
    /* Dense or almost-dense pools keep the direct-index path. Only
       collect the ten-byte local list after multiple props are gone. */
    if(dead>=2){
        uint8_t slots[GH_PROPS];int count=0;
        for(int i=0;i<p->prop_count;++i)if(p->props[i].hp)slots[count++]=(uint8_t)i;
        return gh_phys_pair_pass(p,slots,count,0);
    }
    return gh_phys_pair_pass(p,0,p->prop_count,0);
}
#include "cargo_mask.h"
/* The integration pass already knows which props still have horizontal
   motion. Only select the mask traversal for large, mostly still piles.
   Dense collisions keep the established direct/compact scalar solver. */
static inline int gh_phys_cargo_pairs_selected(GhPhysics *p,unsigned moving,int dead,int reference){
#ifndef GH_REFERENCE_CARGO_MASK
    if(!reference && moving && p->prop_count-dead>=5){
        unsigned rest=moving&(moving-1u);
        if(!(rest&(rest-1u))){
            unsigned live=(1u<<p->prop_count)-1u;
            if(dead)for(unsigned i=0;i<p->prop_count;i++)
                if(!p->props[i].hp)live&=~(1u<<i);
            return gh_phys_masked_pairs(p,live,moving);
        }
    }
#endif
    return gh_phys_cargo_pairs(p,!!moving,dead,reference);
}
/* With no platforms or interior wall, a moving fragment strictly
   inside the ground and side bounds has no contact to resolve. Keep the
   same Q4 update, including the apex tick where both velocities are zero. */
static inline int gh_phys_free_shard(GhBody *b,int width,int floor){
    int x=b->x+b->vx,y=b->y+b->vy,r=b->size*GH_PHYS_Q;
    if(x<r || x>width*GH_PHYS_Q-r || y>=floor*GH_PHYS_Q-r)return 0;
    b->x=(int16_t)x;b->y=(int16_t)y;
    b->vy=(int16_t)gh_phys_clamp(b->vy+4,-96,96);
    if(b->vx||b->vy)b->angle=(uint8_t)((b->angle+(b->vx<0?7:1))&7);
    return 1;
}
static inline void gh_phys_tick_impl(GhPhysics *p,int width,int floor,int roof,int l,int r,int wall,int reference){
    if(!p->active)return;
    int active=0;
    for(int i=0;i<GH_POSE_JOINTS;++i){
        if(!reference && !p->pose[i] && !p->pose_v[i])continue;
        int v=(p->pose_v[i]-p->pose[i]/4)*3/4;
        int x=gh_phys_clamp(p->pose[i]+v,-64,64);
        /* Integer division can leave offsets 4..7 permanently awake. */
        if(gh_phys_abs(x)<=7 && gh_phys_abs(v)<=3)x=v=0;
        p->pose[i]=(int16_t)x;p->pose_v[i]=(int16_t)v;
        active|=!!(x||v);
    }
    unsigned moving=0;
    int dead=0;
    for(int i=0;i<p->prop_count;++i){
        GhBody *b=&p->props[i];
        if(!b->hp){++dead;continue;}
        if(p->stacked[i]){
            if(gh_phys_stack_supported(p,i))continue;
            p->stacked[i]=0;
        }
        if(!reference && !b->vx && !b->vy &&
           b->y==(floor-b->size)*GH_PHYS_Q)continue;
        int ox=b->x,ovx=b->vx;
        active|=gh_phys_body_step(p,b,width,floor,roof,l,r,wall);
        if(gh_phys_abs(ovx)>=56)
            active|=gh_phys_cargo_support_contact(p,b,ox,ovx,floor);
        if(!b->hp)++dead;
        if(b->hp&&b->vx)moving|=1u<<i;
    }
    active|=gh_phys_cargo_pairs_selected(p,moving,dead,reference);
    active|=gh_phys_frame_tick(p,&p->frame,floor);
    active|=gh_phys_frame_tick(p,&p->frame_b,floor);
    active|=gh_phys_loft_tick(p,floor);
    /* A frame can tip earlier in this same tick. Decide after the
       supports and loft have stepped, once for the entire shard pool. */
    int open_air=!reference && l>r && wall<0 &&
        (!p->loft.phase || p->frame.phase!=GH_FRAME_STANDING);
    /* Visit only occupied debris slots, in the original index order. */
    for(uint32_t bits=p->shard_mask;bits;bits&=bits-1){
        unsigned i=(unsigned)__builtin_ctz(bits);
        GhBody *b=&p->shards[i];
        if(--b->life==0){p->shard_mask&=~(1u<<i);continue;}
        active=1;
        if(!reference && !b->vx && !b->vy && b->y==(floor-b->size)*GH_PHYS_Q)continue;
        if(open_air && gh_phys_free_shard(b,width,floor))continue;
        gh_phys_body_step(p,b,width,floor,roof,l,r,wall);
    }
    p->active=(uint8_t)!!active;
}
static inline void gh_phys_tick(GhPhysics *p,int width,int floor,int roof,int l,int r,int wall){
    gh_phys_tick_impl(p,width,floor,roof,l,r,wall,0);
}
#endif
