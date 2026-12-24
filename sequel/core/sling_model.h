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
/* The mannequin has a smooth front. Each half of the pelvis runs from
   the centre front, over the thigh and around to the centre back. The
   two halves meet at both ends. Extra rear sections round out the seat
   and taper back into the upper legs. No additional animation channels. */
enum { SLING_TRUNKS=1, SLING_CAPE=2, SLING_BOOTS=4, SLING_CUFFS=8,
       SLING_SHADES=16, SLING_CLASSIC=31 };
static const SlingPoint sling_hips[6][9]={
    /* The waist is 84% of the resting belly width. Its intermediate
       points lie on the torso rim, including the two centre seams. */
    {{0,.55f,5.7f},{2.856f,.55f,5.7f},{4.828f,.55f,4.047f},{6.8f,.55f,2.394f},
     {6.8f,.55f,-2.394f},{4.828f,.55f,-4.047f},{2.856f,.55f,-5.7f},{.9f,.55f,-5.7f},{0,.55f,-5.7f}},
    {{0,-.85f,5.46f},{2.92f,-.85f,5.33f},{5.22f,-.8f,3.95f},{6.76f,-.7f,2.13f},
     {6.88f,-.65f,-2.5f},{5.65f,-.68f,-4.93f},{3.5f,-.72f,-6.31f},{.85f,-.78f,-6.08f},{0,-.8f,-5.94f}},
    {{0,-2.38f,4.83f},{2.91f,-2.24f,4.53f},{5.26f,-2.05f,3.7f},{6.66f,-1.94f,1.8f},
     {6.98f,-2.02f,-2.72f},{5.91f,-2.32f,-5.89f},{3.51f,-2.45f,-7.04f},{.76f,-2.38f,-6.52f},{0,-2.36f,-5.99f}},
    {{0,-3.5f,4.03f},{2.9f,-3.25f,3.91f},{5.25f,-2.72f,3.37f},{6.56f,-2.51f,1.55f},
     {6.82f,-2.96f,-2.55f},{5.96f,-3.37f,-5.74f},{3.45f,-3.61f,-6.87f},{.68f,-3.33f,-6.14f},{0,-3.23f,-5.35f}},
    {{0,-4.37f,3.31f},{2.75f,-3.85f,3.4f},{5.23f,-3.2f,2.79f},{6.34f,-3.05f,1.33f},
     {6.54f,-3.6f,-2.32f},{5.58f,-4.07f,-4.92f},{3.41f,-4.46f,-5.78f},{.64f,-4.02f,-4.98f},{0,-3.94f,-4.24f}},
    {{0,-4.83f,1.91f},{2.92f,-4.39f,2.28f},{4.91f,-3.77f,1.75f},{5.53f,-3.59f,.7f},
     {5.54f,-4.21f,-1.42f},{4.86f,-4.87f,-2.79f},{3.33f,-5.04f,-3.46f},{.99f,-4.93f,-3.04f},{0,-4.83f,-1.91f}}
};
/* Project only the outer surface. Opaque clothing follows the same seams
   as the base mesh, with a little ease over the seat and at the leg hems. */
static inline SlingPoint sling_fit(int row,int i,int side,int trunks){
    SlingPoint p=sling_hips[row][i];
    if(trunks && row){
        if(i>0 && i<8)p.x+=.14f;
        p.z+=i<4?.14f:i==8?-.36f:-.18f;
        if(row==5)p.y-=.14f;
    }
    p.x*=side;
    return p;
}
static void sling_pelvis(const SlingFrame *f,float waist,int trunks,float load,float drift,float recoil){
    /* In each panel the upper facets catch more light. Shadow the
       centre seam and the turn under each leg separately. */
    static const unsigned tones[2][5][8]={
        {{0xffcf98,0xffbe86,0xf9b17d,0xe7996c,0xe3976d,0xf9b17d,0xf9b17d,0xe89d70},
         {0xffc78e,0xf5ab78,0xe99a6a,0xe29264,0xf5a977,0xffc38c,0xffbd85,0xd67c5b},
         {0xffbd85,0xeb996d,0xe09161,0xd9875c,0xef9b6b,0xf8ac73,0xf1a275,0xc16750},
         {0xf5ab78,0xe39063,0xd6825c,0xd37c57,0xd9815c,0xe8986b,0xdc875e,0xb35d4d},
         {0xcd7654,0xcf7756,0xc36c52,0xbf674e,0xb95f49,0xb95f49,0xb95f49,0xaf5546}},
        {{0xffafa4,0xff7696,0xff6196,0xed4b78,0xff6196,0xff87a0,0xff87a0,0xff6196},
         {0xff4556,0xf43b4e,0xe82744,0xcb243f,0xf43550,0xff5663,0xff475b,0xdc284a},
         {0xf4364e,0xdc2944,0xcc2347,0xbd213e,0xea2747,0xf53951,0xe52e47,0xb3233f},
         {0xe52e47,0xce2644,0xb82140,0xac1c3c,0xba203b,0xd32946,0xc72742,0x9e203c},
         {0x922343,0x922343,0x922343,0x922343,0x922343,0x922343,0x922343,0x922343}}
    };
    for(int s=-1;s<=1;s+=2){
        SlingPoint edge[9];
        for(int row=0;row<6;row++){
            SlingPoint a={0},b={0};
            for(int i=0;i<9;i++){
                SlingPoint q=sling_fit(row,i,s,trunks);
                /* Anchor waist, centre seam and leg hems. */
                if(row && row<5 && i>3 && i<8){
                    float blend=(row==2||row==3?1.f:.45f)*(i==4?.35f:i==7?.65f:1.f);
                    q.z-=blend*(.54f*load+.19f*recoil);
                    q.x+=blend*(.23f*load*s+.19f*drift);
                    q.y+=blend*(.22f*recoil+.13f*drift*s-.16f*load);
                }
                SlingPoint next=sling_point(f,q.x,waist+q.y,q.z);
                if(row && i){
                    unsigned c=tones[trunks][row-1][i-1];
                    if(s>0)sling_face(b,next,a,edge[i],c);
                    else sling_face(next,b,edge[i],a,c);
                }
                if(row)a=edge[i];
                edge[i]=b=next;
            }
        }
        for(int i=0;i<4;i++){
            unsigned c=tones[trunks][4][i];
            if(s>0)sling_face(edge[8-i],edge[7-i],edge[i],edge[i+1],c);
            else sling_face(edge[i],edge[i+1],edge[8-i],edge[7-i],c);
        }
    }
}

static void sling_dress(const SlingPose *p,float charge,int diving,unsigned cuff,int reduced,unsigned wardrobe){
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
    if(wardrobe&SLING_CAPE)for(int i=0;i<6;i++){
        float u=i/6.f,v=(i+1)/6.f;
        float za=-4.6f-u*(6+5*fly+2*wind-cloth),zb=-4.6f-v*(6+5*fly+2*wind-cloth);
        float ya=7.6f-u*23+u*u*cloth,yb=7.6f-v*23+v*v*cloth;
        for(int j=-1;j<=1;j++){
            float x=j*4.7f;
            SlingPoint l=sling_point(f,x-2.35f,ya,za),m=sling_point(f,x+2.35f,ya,za);
            SlingPoint n=sling_point(f,x-2.35f,yb,zb),o=sling_point(f,x+2.35f,yb,zb);
            sling_quad(n,o,l,m,i==5?0xff9eba:j==0?0xdc356b:j==1?wine:pink);
        }
    }
    for(int s=1;s>=-1;s-=2){
        float x=s*3.24f,kick=s*(1.2f+fly*2.6f+wind*1.4f);
        float foot=-16+(s>0?1.6f*fly:0)+wind;
        sling_ring(f,&r,x,foot,kick,1.65f,1.8f,0,0,0);
        sling_ring(f,&r,x,-12.4f,kick*.57f,2.29f,2.31f,light,skin,low);
        sling_ring(f,&r,x,-10.3f,kick*.32f-.32f,2.81f,2.94f,skin,skin,low);
        sling_ring(f,&r,x,-7+hip*.36f,kick*.15f-.32f,3.12f,3.35f,skin,low,low);
        if(wardrobe&SLING_BOOTS){
            sling_box(f,x,foot,kick+.65f,4.7f,2.7f,6.1f,hair);
            sling_box(f,x,foot-1.25f,kick+.65f,4.9f,.7f,6.3f,ink);
            sling_box(f,x,foot+1,kick+1.6f,4.6f,.6f,3.8f,gold);
        }else{
            sling_box(f,x,foot-.3f,kick+.74f,3.8f,2.22f,5.15f,skin);
            sling_box(f,x,foot-.76f,kick+2.94f,3.65f,1.38f,1.73f,light);
        }
    }
    float load=air*air;
    sling_pelvis(f,waist,(wardrobe&SLING_TRUNKS)!=0,load,sway,hip-.32f*belly);
    sling_ring(f,&r,0,waist+.55f,0,6.8f,5.7f,0,0,0);
    if(wardrobe&SLING_TRUNKS){
        sling_box(f,0,waist-.08f,5.8f,2.7f,1.75f,.55f,gold);
        sling_box(f,0,waist-.08f,6.12f,1.1f,.8f,.15f,red);
    }
    float soft=.78f*belly-.58f*load,wide=air*3.5f-.32f*belly;
    float front=1.55f+air*2+.81f*load+.42f*belly;
    sling_ring(f,&r,sway*.4f,-2.65f+soft*.55f,front*(.72f+.12f*load),7.8f+wide*.64f,6.9f+wide*.71f,skin,skin,low);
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
        if(wardrobe&SLING_CUFFS){
            sling_box(f,x,hand+.84f,.54f,4.7f,2.1f,4.8f,cuff);
            sling_box(f,x,hand+.4f,.54f,4.8f,.62f,4.9f,gold);
        }
        sling_box(f,x,hand-1.55f,1.05f,4.7f,4.2f,5.1f,skin);
        sling_box(f,x-s*1.75f,hand-.9f,3.3f,1.8f,2.4f,1.8f,light);
    }
    f=&body;
    /* Anchor the head between the shoulders. Keep the aviators level
       enough to read during a glide. */
    SlingFrame head={0,1,.69f,.724f,0,0,sling_point(f,0,8.1f,1.32f+fly*1.7f)};
    f=&head;
    if(wardrobe&SLING_CAPE){
        sling_box(f,0,.12f,-1.3f,11.3f,2,7.3f,pink);
        sling_box(f,0,.05f,3,2.6f,2.5f,2,gold);
    }else sling_box(f,0,.1f,-.4f,6.15f,3.12f,5.9f,skin);
    sling_ring(f,&r,0,.3f,.8f,3.35f,3.6f,0,0,0);
    sling_ring(f,&r,0,2.45f,.68f,5.5f,4.65f,skin,skin,low);
    sling_ring(f,&r,0,6.4f,0,5.65f,4.93f,light,skin,low);
    sling_ring(f,&r,0,8.55f,0,5.1f,4.5f,skin,skin,low);
    sling_box(f,0,8.85f,-.8f,10.7f,3.2f,9.5f,hair);
    sling_box(f,-.6f,10.52f,.2f,8.4f,1.5f,8.6f,hair);
    sling_box(f,-1.4f,10.92f,1.2f,4.15f,1,7.1f,0x884630);
    if(wardrobe&SLING_SHADES)sling_box(f,0,5.7f,4.99f,10.75f,1.3f,1.1f,ink);
    for(int s=-1;s<=1;s+=2){
        sling_box(f,s*5.1f,6.5f,.85f,1.6f,3.6f,4.8f,hair);
        sling_box(f,s*5.56f,4.3f,.25f,1.55f,2.35f,2.35f,skin);
        if(wardrobe&SLING_SHADES){
            sling_box(f,s*5.2f,5.65f,2.45f,1.3f,1,5.65f,ink);
            sling_box(f,s*2.55f,5.15f,5.25f,4.27f,2.5f,1.1f,0x231e32);
            sling_box(f,s*2.55f-.65f,5.54f,5.85f,1.18f,.77f,.3f,0xffedba);
        }else{
            sling_box(f,s*2.3f,5.15f,5.2f,1.14f,1.43f,.57f,ink);
            sling_box(f,s*2.3f,6.44f,5,2.44f,.69f,.58f,hair);
        }
        sling_box(f,s*1.75f,2.65f,5.76f,3.85f,1.24f,1.35f,hair);
    }
    sling_box(f,0,3.88f,5.8f,2.2f,1.78f,2.52f,0xffb07c);
    sling_box(f,0,1.78f,5.49f,3.15f,.68f,.78f,0xffebbc);
}
static inline void sling_model(const SlingPose *p,float charge,int diving,unsigned cuff,int reduced){
    sling_dress(p,charge,diving,cuff,reduced,SLING_CLASSIC);
}
#endif
