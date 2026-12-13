#ifndef GH_SLING_MODEL_H
#define GH_SLING_MODEL_H
#include "sling_pose.h"

/* Sling camera. Work in the proportions of the street cels. X runs
   shoulder to shoulder, Y up, Z toward the nose. Project the same solid
   model to a PowerVR strip or a packed WebGL triangle buffer. */
typedef struct { float x,y,z; } SlingPoint;
static inline void sling_quad(SlingPoint a,SlingPoint b,SlingPoint c,SlingPoint d,unsigned rgb);
typedef struct {
    float sn,cs,turn,across,side,lift;
    SlingPoint origin;
} SlingFrame;
static inline SlingPoint sling_point(const SlingFrame *f,float x,float y,float z){
    float h=y*f->cs-z*f->sn,k=y*f->sn+z*f->cs;
    float d=k*f->across-x*f->turn;
    return (SlingPoint){f->origin.x+x*f->across+k*f->turn+f->side,
        f->origin.y+h-.12f*d+f->lift,f->origin.z+d+.12f*h};
}
static inline void sling_face(SlingPoint a,SlingPoint b,SlingPoint c,SlingPoint d,unsigned color){
    if((b.x-a.x)*(c.y-a.y)>(b.y-a.y)*(c.x-a.x))sling_quad(a,b,c,d,color);
}
static inline unsigned sling_dark(unsigned c){
    return ((c&0xfcfcfc)>>2)*3;
}
static inline void sling_box(const SlingFrame *f,float x,float y,float z,float w,float h,float d,unsigned color){
    w*=.5f;h*=.5f;d*=.5f;
    SlingPoint a=sling_point(f,x-w,y-h,z+d),b=sling_point(f,x+w,y-h,z+d);
    SlingPoint c=sling_point(f,x-w,y+h,z+d),e=sling_point(f,x+w,y+h,z+d);
    SlingPoint g=sling_point(f,x-w,y-h,z-d),j=sling_point(f,x+w,y-h,z-d);
    SlingPoint k=sling_point(f,x-w,y+h,z-d),l=sling_point(f,x+w,y+h,z-d);
    sling_face(a,b,c,e,color);sling_face(g,a,k,c,sling_dark(color));
    sling_face(c,e,k,l,color);sling_face(g,j,a,b,sling_dark(sling_dark(color)));
}
/* Connected eight-sided sections. The next belt shares the exact rim
   of the last one, including during inflation and spring recoil. */
typedef struct { SlingPoint edge[8]; } SlingRim;
static inline void sling_ring(const SlingFrame *f,SlingRim *rim,float x,float y,float z,
                              float w,float d,unsigned light,unsigned mid,unsigned low){
    static const float around[]={-.42f,.42f,1,1,.42f,-.42f,-1,-1,-.42f,.42f};
    SlingPoint first={0},last={0},previous=rim->edge[7],start=rim->edge[0];
    for(int i=0;i<8;i++){
        SlingPoint next=sling_point(f,x+w*around[i],y,z+d*around[i+2]);
        if(i==0)first=next;
        if(i && mid)sling_face(rim->edge[i-1],rim->edge[i],last,next,i==1?light:i>=6?low:mid);
        if(i)rim->edge[i-1]=last;
        last=next;
    }
    if(mid)sling_face(previous,start,last,first,mid);
    rim->edge[7]=last;
}
static void sling_model(const SlingPose *p,float charge,int diving,unsigned cuff,int reduced){
    const unsigned ink=0x321e31,hair=0x542c28,skin=0xf5ab78,light=0xffcf98,low=0xc36c52;
    const unsigned red=0xed3449,wine=0x922343,pink=0xff6196,gold=0xffc656;
    float fly=reduced?0:p->lean,wind=charge*(1-fly);
    float belly=reduced?0:p->belly.x,hip=reduced?0:p->hip.x,sway=reduced?0:p->sway.x;
    float cloth=reduced?0:p->towel.x,air=p->inflate;
    /* Normalized half-angle rotation keeps length constant throughout
       the transition from the crouch to a horizontal launch. */
    float a=fly*.76f-wind*.145f,inv=1/(1+a*a);
    float turn=.42f+.18f*fly,side=1/(1+turn*turn);
    SlingFrame body={2*a*inv,(1-a*a)*inv,2*turn*side,(1-turn*turn)*side,
                     .8f*sway,hip*.36f-1.5f*wind,{0,0,0}};
    const SlingFrame *f=&body;
    SlingRim r={0};
    float waist=-5+hip*.38f;
    /* Towel is pinned to both shoulders. Successive folds trail the
       launch, lifting away from the shorts as the body pitches over. */
    for(int i=0;i<6;i++){
        float u=i/6.f,v=(i+1)/6.f;
        float za=-4.6f-u*(3+8*fly+2*wind-cloth*2),zb=-4.6f-v*(3+8*fly+2*wind-cloth*2);
        float ya=7.6f-u*23+u*u*cloth,yb=7.6f-v*23+v*v*cloth;
        for(int j=-1;j<=1;j++){
            float x=j*4.7f;
            SlingPoint l=sling_point(f,x-2.35f,ya,za),m=sling_point(f,x+2.35f,ya,za);
            SlingPoint n=sling_point(f,x-2.35f,yb,zb),o=sling_point(f,x+2.35f,yb,zb);
            sling_quad(n,o,l,m,i==5?0xff9eba:j==0?0xdc356b:j==1?wine:pink);
        }
    }
    for(int s=1;s>=-1;s-=2){
        float x=s*3.3f,kick=s*(1.2f+fly*2.6f+wind*1.4f);
        float foot=-16+(s>0?1.6f*fly:0)+wind;
        sling_ring(f,&r,x,foot,kick,1.65f,1.8f,0,0,0);
        sling_ring(f,&r,x,-12,kick*.57f,2.1f,2.1f,light,skin,low);
        sling_ring(f,&r,x,-7+hip*.36f,kick*.15f,2.95f,3.1f,skin,low,low);
        sling_box(f,x,foot,kick+.65f,4.7f,2.7f,6.1f,hair);
        sling_box(f,x,foot-1.25f,kick+.65f,4.9f,.7f,6.3f,ink);
        sling_box(f,x,foot+1,kick+1.6f,4.6f,.6f,3.8f,gold);
    }
    sling_ring(f,&r,0,waist-4.7f,0,4.9f,3.7f,0,0,0);
    sling_ring(f,&r,0,waist-1,-.52f*hip,6.95f,5.8f,red,red,wine);
    sling_ring(f,&r,0,waist+.55f,0,7.05f,5.9f,0xffafa4,pink,wine);
    sling_box(f,0,waist-.08f,6,2.7f,1.75f,.55f,gold);
    sling_box(f,0,waist-.08f,6.32f,1.1f,.8f,.15f,red);
    float soft=.78f*belly,wide=air*3.5f-.32f*belly;
    float front=1.55f+air*2+.42f*belly;
    sling_ring(f,&r,sway*.4f,-2.65f+soft*.55f,front*.72f,7.8f+wide*.55f,6.9f+wide*.5f,skin,skin,low);
    sling_ring(f,&r,sway*.5f,.15f+soft,front,8.15f+wide,7.2f+wide,light,skin,low);
    sling_box(f,sway*.5f,-.15f+soft,front+7.24f+wide,1.4f,.72f,.36f,0xa45247);
    sling_ring(f,&r,sway*.24f,3.45f+soft*.55f,1,7.65f+wide*.75f,6+wide*.8f,light,skin,low);
    sling_ring(f,&r,0,4.08f+soft*.45f,1,7.25f+wide*.61f,5.7f+wide*.63f,skin,skin,low);
    sling_ring(f,&r,0,4.58f+soft*.34f,1,7.64f+wide*.52f,5.93f+wide*.55f,low,low,low);
    sling_ring(f,&r,0,7.1f,0,7.25f,5.25f,light,skin,low);
    sling_ring(f,&r,0,8.65f,0,4.2f,3.8f,skin,skin,low);
    for(int s=1;s>=-1;s-=2){
        /* The arms swing independently about the shoulder. Reach out
           ahead during flight, then draw both fists in for a slam. */
        SlingPoint joint=sling_point(&body,s*7.15f,5.85f,0);
        float bend=wind*.31f-fly*(diving?.45f:s>0?.92f:.68f);
        float k=1/(1+bend*bend);
        SlingFrame arm={2*bend*k,(1-bend*bend)*k,body.turn,body.across,0,0,joint};
        float x=s*1.1f,hand=-8.35f+wind*1.45f-(s>0?2.4f:0)*fly;
        f=&arm;
        sling_ring(f,&r,x,hand,.72f,1.9f,2.15f,0,0,0);
        sling_ring(f,&r,x*1.6f,hand*.48f,-1.1f,2.45f,2.35f,light,skin,low);
        sling_ring(f,&r,0,0,0,2.8f,2.8f,light,skin,low);
        sling_ring(f,&r,-s*.72f,1.75f,0,1.95f,2.05f,light,skin,low);
        sling_ring(f,&r,-s*.72f,2.1f,0,.08f,.08f,light,light,skin);
        sling_box(f,x,hand+.84f,.54f,4.7f,2.1f,4.8f,cuff);
        sling_box(f,x,hand+.4f,.54f,4.8f,.62f,4.9f,gold);
        sling_box(f,x,hand-1.55f,1.05f,4.7f,4.2f,5.1f,skin);
        sling_box(f,x-s*1.75f,hand-.9f,3.3f,1.8f,2.4f,1.8f,light);
    }
    f=&body;
    /* Anchor the head between the shoulders. Keep the aviators level
       enough to read during a glide. */
    SlingFrame head={0,1,.69f,.724f,0,0,sling_point(f,0,8.1f,1.32f+fly*1.7f)};
    f=&head;
    sling_box(f,0,.12f,-1.3f,11.3f,2,7.3f,pink);
    sling_box(f,0,.05f,3,2.6f,2.5f,2,gold);
    sling_ring(f,&r,0,.3f,.8f,3.35f,3.6f,0,0,0);
    sling_ring(f,&r,0,2.45f,.68f,5.5f,4.65f,skin,skin,low);
    sling_ring(f,&r,0,6.4f,0,5.65f,4.93f,light,skin,low);
    sling_ring(f,&r,0,8.55f,0,5.1f,4.5f,skin,skin,low);
    sling_box(f,0,8.85f,-.8f,10.7f,3.2f,9.5f,hair);
    sling_box(f,-.6f,10.52f,.2f,8.4f,1.5f,8.6f,hair);
    sling_box(f,-1.4f,10.92f,1.2f,4.15f,1,7.1f,0x884630);
    sling_box(f,0,5.7f,4.99f,10.75f,1.3f,1.1f,ink);
    for(int s=-1;s<=1;s+=2){
        sling_box(f,s*5.1f,6.5f,.85f,1.6f,3.6f,4.8f,hair);
        sling_box(f,s*5.56f,4.3f,.25f,1.55f,2.35f,2.35f,skin);
        sling_box(f,s*5.2f,5.65f,2.45f,1.3f,1,5.65f,ink);
        sling_box(f,s*2.55f,5.15f,5.25f,4.27f,2.5f,1.1f,0x231e32);
        sling_box(f,s*2.55f-.65f,5.54f,5.85f,1.18f,.77f,.3f,0xffedba);
        sling_box(f,s*1.75f,2.65f,5.76f,3.85f,1.24f,1.35f,hair);
    }
    sling_box(f,0,3.88f,5.8f,2.2f,1.78f,2.52f,0xffb07c);
    sling_box(f,0,1.78f,5.49f,3.15f,.68f,.78f,0xffebbc);
}
#endif
