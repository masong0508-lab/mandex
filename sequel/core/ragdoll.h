#ifndef GH_RAGDOLL_H
#define GH_RAGDOLL_H
#include <stdint.h>
#include "physics.h"
/* Active ragdoll: a constrained full-body rig attached to the live
   locomotion anchor. Q4 coordinates relative to the actor's feet.
   Only active for strong impacts; no dynamic allocations. */
enum { GH_R_HIP,GH_R_CHEST,GH_R_HEAD,GH_R_SHOULDER_A,GH_R_ELBOW_A,GH_R_HAND_A,
       GH_R_SHOULDER_B,GH_R_ELBOW_B,GH_R_HAND_B,GH_R_KNEE_A,GH_R_FOOT_A,
       GH_R_KNEE_B,GH_R_FOOT_B,GH_R_COUNT, GH_R_TICKS=36 };
typedef struct { int16_t x,y,vx,vy; } GhJoint;
typedef struct { GhJoint j[GH_R_COUNT]; uint8_t ticks,cooldown; } GhRagdoll;
static const int8_t gh_r_target[GH_R_COUNT][2]={
    {0,-12},{0,-23},{0,-31},{-6,-23},{-10,-18},{-7,-13},
    {6,-23},{10,-18},{7,-13},{-4,-6},{-5,-2},{4,-6},{5,-2}
};
static const uint8_t gh_r_parent[GH_R_COUNT]={
    0,GH_R_HIP,GH_R_CHEST,GH_R_CHEST,GH_R_SHOULDER_A,GH_R_ELBOW_A,
    GH_R_CHEST,GH_R_SHOULDER_B,GH_R_ELBOW_B,GH_R_HIP,GH_R_KNEE_A,
    GH_R_HIP,GH_R_KNEE_B
};
static inline int gh_r_norm(int x,int y){
    int a=gh_phys_abs(x),b=gh_phys_abs(y);
    return a>b?a+b/2:b+a/2;
}
static inline void gh_r_reset(GhRagdoll *r){
    r->ticks=r->cooldown=0;
}
static inline void gh_r_hit(GhRagdoll *r,int impulse_x,int impulse_y){
    if(!r->ticks){
        for(int i=0;i<GH_R_COUNT;++i)
            r->j[i]=(GhJoint){.x=gh_r_target[i][0]*GH_PHYS_Q,.y=gh_r_target[i][1]*GH_PHYS_Q};
    }
    for(int i=1;i<GH_R_COUNT;++i){
        int weight=i==GH_R_HEAD?3:i==GH_R_CHEST?2:4;
        int spread=gh_r_target[i][0];
        GhJoint *j=&r->j[i];
        j->vx=(int16_t)gh_phys_clamp(j->vx+impulse_x*weight+spread,-112,112);
        j->vy=(int16_t)gh_phys_clamp(j->vy+impulse_y*weight,-112,112);
    }
    r->ticks=GH_R_TICKS;r->cooldown=16;
}
/* Exact original approximate-norm lengths, in pixels. The target
   positions and parent tree are immutable. Keep a reference path for
   complete joint-by-joint regression tests. */
static const uint8_t gh_r_rest_pixels[GH_R_COUNT]={
    0,11,8,6,7,6,6,7,6,8,4,8,4
};
/* A coincident link or a link already at rest has zero correction.
   Axis-aligned links have len=abs(nonzero component), so cancellation
   gives exactly the original signed truncated quotient. */
static inline void gh_r_correction(int dx,int dy,int len,int rest,int *cx,int *cy){
    const int stretch=len-rest;
    if(!len||!stretch){*cx=*cy=0;return;}
    if(!dx){*cx=0;*cy=dy<0?-stretch:stretch;return;}
    if(!dy){*cy=0;*cx=dx<0?-stretch:stretch;return;}
    *cx=dx*stretch/len;*cy=dy*stretch/len;
}
/* Keep the recovery divisor constant at each optimized call site.
   The always-inline attribute lets ARM9 use a shift or constant
   multiply instead of two software divisions for every joint. */
static inline __attribute__((always_inline)) void gh_r_integrate(GhRagdoll *r,int move_x,int move_y,int bottom,int spring){
    for(int i=1;i<GH_R_COUNT;++i){
        GhJoint *j=&r->j[i];
        int tx=gh_r_target[i][0]*GH_PHYS_Q,ty=gh_r_target[i][1]*GH_PHYS_Q;
        int vx=gh_phys_clamp((j->vx*7)/8+(tx-j->x)/spring-move_x*3,-112,112);
        int vy=gh_phys_clamp((j->vy*7)/8+(ty-j->y)/spring+3-move_y*3,-112,112);
        j->x=(int16_t)gh_phys_clamp(j->x+vx,-24*GH_PHYS_Q,24*GH_PHYS_Q);
        j->y=(int16_t)gh_phys_clamp(j->y+vy,-49*GH_PHYS_Q,bottom-2*GH_PHYS_Q);
        j->vx=(int16_t)vx;j->vy=(int16_t)vy;
        if(j->y==bottom-2*GH_PHYS_Q && j->vy>0)j->vy=(int16_t)(-j->vy/4);
    }
}
/* Reference 1 is the original length calculation; reference 2 retains
   the prior optimized lengths but uses the old division path for A/B. */
static inline void gh_r_tick_passes(GhRagdoll *r,int move_x,int move_y,int floor_offset,int reference,int passes){
    if(r->cooldown)--r->cooldown;
    if(!r->ticks)return;
    /* Late recovery attracts the rig to its standing pose. Before that,
       inertia, spring links, floor contact and gravity dominate. */
    int spring=r->ticks>14?12:4;
    int bottom=gh_phys_clamp(floor_offset,0,80)*GH_PHYS_Q;
    if(reference)gh_r_integrate(r,move_x,move_y,bottom,spring);
    else if(spring==4)gh_r_integrate(r,move_x,move_y,bottom,4);
    else gh_r_integrate(r,move_x,move_y,bottom,12);
    /* Fixed three-pass length constraints. The hip remains anchored.
       No square root, trig, heap or unconstrained world-space drift. */
    for(int pass=0;pass<passes;++pass){
        for(int i=1;i<GH_R_COUNT;++i){
            int parent=gh_r_parent[i];
            GhJoint *a=&r->j[parent],*b=&r->j[i];
            int dx=b->x-a->x,dy=b->y-a->y,len=gh_r_norm(dx,dy);
            int rest=reference==1?
                gh_r_norm(gh_r_target[i][0]-gh_r_target[parent][0],
                          gh_r_target[i][1]-gh_r_target[parent][1])*GH_PHYS_Q:
                gh_r_rest_pixels[i]*GH_PHYS_Q;
            if(reference!=1 && len==rest)continue;
            int cx,cy;
            if(!reference){
                if(!len)continue; /* original fallback has len=rest */
                gh_r_correction(dx,dy,len,rest,&cx,&cy);
            }else{
                if(!len){dx=(gh_r_target[i][0]-gh_r_target[parent][0])*GH_PHYS_Q;
                    dy=(gh_r_target[i][1]-gh_r_target[parent][1])*GH_PHYS_Q;len=rest;}
                cx=dx*(len-rest)/len;cy=dy*(len-rest)/len;
            }
            if(parent){int ax=cx/3,ay=cy/3;a->x=(int16_t)(a->x+ax);a->y=(int16_t)(a->y+ay);cx-=ax;cy-=ay;}
            b->x=(int16_t)(b->x-cx);b->y=(int16_t)(b->y-cy);
        }
        for(int i=1;i<GH_R_COUNT;++i){
            GhJoint *j=&r->j[i];
            j->x=(int16_t)gh_phys_clamp(j->x,-24*GH_PHYS_Q,24*GH_PHYS_Q);
            j->y=(int16_t)gh_phys_clamp(j->y,-49*GH_PHYS_Q,bottom-2*GH_PHYS_Q);
        }
    }
    if(--r->ticks==0){
        for(int i=0;i<GH_R_COUNT;++i)
            r->j[i]=(GhJoint){.x=gh_r_target[i][0]*GH_PHYS_Q,.y=gh_r_target[i][1]*GH_PHYS_Q};
    }
}
static inline void gh_r_tick_impl(GhRagdoll *r,int move_x,int move_y,int floor_offset,int reference){
    gh_r_tick_passes(r,move_x,move_y,floor_offset,reference,3);
}
static inline void gh_r_tick_quality(GhRagdoll *r,int move_x,int move_y,int floor_offset,int quality){
    if(!quality){gh_r_reset(r);return;}
    gh_r_tick_passes(r,move_x,move_y,floor_offset,0,quality==1?1:3);
}
static inline void gh_r_tick(GhRagdoll *r,int move_x,int move_y,int floor_offset){
    gh_r_tick_impl(r,move_x,move_y,floor_offset,0);
}
/* Moving props transfer a real impulse only while approaching the body.
   Contact recoil damps the prop, so it cannot repeatedly hit at rest. */
static inline int gh_r_cargo_contact(GhRagdoll *r,GhPhysics *p,int x,int y){
    if(r->cooldown)return 0;
    for(int i=0;i<p->prop_count;++i){
        GhBody *b=&p->props[i];
        int dx=x-b->x/GH_PHYS_Q,by=b->y/GH_PHYS_Q;
        if(!b->hp||gh_phys_abs(dx)>8+b->size ||
           by+b->size<y-33 || by-b->size>y ||
           gh_phys_abs(b->vx)<32 || dx*b->vx<=0)continue;
        gh_r_hit(r,b->vx/3,-9);
        b->vx=(int16_t)(-b->vx/3);
        p->active=1;
        return 1;
    }
    return 0;
}
/* Beam crossing is based on current height and one-tick swept descent. */
static inline int gh_r_beam_contact(GhRagdoll *r,const GhFrame *f,int x,int y){
    int dx=x-f->x;
    if(r->cooldown||f->phase!=GH_FRAME_FALLING||f->vy<16||gh_phys_abs(dx)>22)return 0;
    int beam=f->y/GH_PHYS_Q+dx*f->tilt/22+2,head=y-28;
    if(beam<head || beam-(f->vy+15)/GH_PHYS_Q-2>head)return 0;
    gh_r_hit(r,(dx<0?-1:1)*18,15);
    return 1;
}
#endif
