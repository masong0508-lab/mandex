#ifndef GH_SLING_HANDS_H
#define GH_SLING_HANDS_H
#include "sling_model.h"

/* Camera-space half shells. Each profile shares a rim with the next.
   Positive local X runs toward the little finger on either hand. */
typedef struct { float x,y,side,scale,c,s; } Fist;
static inline SlingPoint fist_point(const Fist *f,float x,float y,float z){
    return (SlingPoint){-f->x-f->side*f->scale*(x*f->c-y*f->s),
        f->y+f->scale*(x*f->s+y*f->c),z};
}
typedef struct { SlingPoint p[6]; } FistRim;
static inline void fist_ring(const Fist *f,FistRim *last,float x,float y,float z,
                             float w,float d,unsigned light,unsigned mid,unsigned dark){
    static const float edge[]={-1,-.81f,-.39f,.37f,.81f,1};
    static const float rise[]={0,.61f,.94f,1,.69f,0};
    SlingPoint a=fist_point(f,x-w,y,z);
    for(int i=1;i<6;i++){
        SlingPoint b=fist_point(f,x+w*edge[i],y,z+d*rise[i]);
        if(mid)sling_quad(last->p[i-1],last->p[i],a,b,i==2?light:i==3 || i==1?mid:dark);
        last->p[i-1]=a;a=b;
    }
    last->p[5]=a;
}
static inline void sling_hands(const SlingPose *pose,float reach,unsigned cuff,int reduced,float aspect){
    const unsigned ink=0x542638,low=0xab4841,skin=0xe87e57,warm=0xffaa70,light=0xffcf96;
    float scale=aspect<1?aspect:1;
    for(int side=-1;side<=1;side+=2){
        float t=side>0?reach:0;
        float stretch=reduced?0:t;
        float sn=.31f-.22f*stretch;
        Fist f={side*(43*aspect-29*stretch*scale)+(reduced?0:pose->sway.x*1.3f),
            -62.5f+scale*(31+stretch*17)+(reduced?0:pose->hip.x*1.6f),
            side,scale*(1-.12f*stretch),1-.5f*sn*sn,sn};
        FistRim r;
        /* Forearm and tapered palm. */
        fist_ring(&f,&r,0,-52,0,13,7,0,0,0);
        fist_ring(&f,&r,0,-16,0,9,6,warm,skin,low);
        fist_ring(&f,&r,0,-8,0,10,6,warm,skin,low);
        fist_ring(&f,&r,0,-3,0,14,7,skin,skin,low);
        fist_ring(&f,&r,0,6,0,14,8,light,warm,skin);
        fist_ring(&f,&r,0,10,0,12,6,skin,low,ink);
        /* Band and gold piping. */
        unsigned shade=sling_dark(cuff);
        fist_ring(&f,&r,0,-21,2,10,6,0,0,0);
        fist_ring(&f,&r,0,-20,2,11,7,ink,ink,ink);
        fist_ring(&f,&r,0,-18,2,11,7,0xffed98,0xf8a12b,0xb44d31);
        fist_ring(&f,&r,0,-11,2,11,7,cuff,cuff,shade);
        fist_ring(&f,&r,0,-10,2,11,7,0xffed98,0xf8a12b,0xb44d31);
        fist_ring(&f,&r,0,-9,2,10,6,ink,ink,ink);
        sling_quad(fist_point(&f,-4,-14.5f,10),fist_point(&f,0,-18,10),
                   fist_point(&f,0,-11,10),fist_point(&f,4,-14.5f,10),0xffdb79);
        /* Four curled fingers. Arched metacarpals and shorter outer
           joints keep the knuckles distinct from the back of the hand. */
        for(int i=0;i<4;i++){
            float x=-10.25f+6.85f*i,h=i==0?13:i==1?14.2f:i==2?13.4f:11;
            float w=i==3?3.14f:3.42f;
            fist_ring(&f,&r,x,2,5,w*.78f,2.5f,0,0,0);
            fist_ring(&f,&r,x,5,6.2f,w,3.4f,skin,skin,low);
            fist_ring(&f,&r,x,h-6.3f,6,w,3.5f,warm,warm,skin);
            fist_ring(&f,&r,x,h-5.65f,6,w,3.5f,warm,0xc85f45,low);
            fist_ring(&f,&r,x,h-2,5,w,4.3f,light,warm,skin);
            fist_ring(&f,&r,x-.32f,h,3,w*.78f,2.9f,0xffe2b1,light,warm);
        }
        /* Inward hook of the thumb across the index finger. */
        fist_ring(&f,&r,-9,-8,4,2,1,0,0,0);
        fist_ring(&f,&r,-11,-4,5,5,4,skin,skin,low);
        fist_ring(&f,&r,-13,1,6,5.2f,5,light,warm,skin);
        fist_ring(&f,&r,-12,5,8,5,4,light,warm,skin);
        fist_ring(&f,&r,-9,8,9,4.2f,3.6f,light,warm,low);
        fist_ring(&f,&r,-8,9.2f,9,2.6f,2.3f,light,light,warm);
        sling_quad(fist_point(&f,-12,6,13),fist_point(&f,-9.4f,4.5f,13),
                   fist_point(&f,-9.4f,8.2f,13),fist_point(&f,-7,6.8f,13),0xffd19f);
    }
}
#endif
