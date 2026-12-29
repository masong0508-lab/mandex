/* The district cast wear distinctive work clothes in medium close-ups.
   All drawing uses the shared RGB555 surface, without an extra buffer. */
typedef struct {Color skin,light,shadow,hair,hairlight,coat,collar;int style;} GhCineLook;
static const GhCineLook cine_looks[GH_CINE_COUNT]={
    {C(0xd89368),C(0xf3ba85),C(0x95534b),C(0x4c2230),C(0x994335),C(0x9a2047),RED,3},
    {BRASS,GOLD,RUST,INK,WOOD,TEAL,JADE,0},
    {C(0xb58066),C(0xe0ac83),C(0x80504a),C(0x50506a),C(0x999bb0),TEAL,BRASS,2},
    {C(0xb98061),C(0xe3ac7d),C(0x795044),C(0x302529),C(0x59423c),C(0x2e4d68),JADE,3},
    {C(0xe1a887),C(0xf1ca9a),C(0x99625f),C(0xa43f46),C(0xf47a47),C(0x36596e),AQUA,1},
    {C(0xc49578),C(0xe8bb8d),C(0x845f52),C(0x342d38),C(0x655264),C(0x444d66),LILAC,4},
    {C(0xab7458),C(0xdca37a),C(0x714940),C(0x352a31),C(0x664b43),C(0x3a3555),GOLD,2},
    {C(0x99624d),C(0xd2936a),C(0x673f40),C(0x292733),C(0x554252),C(0x335b60),JADE,1},
    {C(0xc58d6b),C(0xe6ae7c),C(0x884a40),C(0x674538),C(0xa66c4a),C(0x5d3837),RUST,3},
    {C(0xe3b08d),C(0xffd5ab),C(0xa96d5b),C(0x5b342d),C(0xb36846),C(0x416052),JADE,5},
    {C(0xb37a68),C(0xe2ab8a),C(0x875350),C(0x453465),C(0x9288be),C(0x61356e),C(0x91e3f0),4},
    {C(0xd2a082),C(0xf2c49a),C(0x96645a),C(0x68616b),C(0xb5a7a1),C(0xbdb3a1),WINE,6}
};

/* Draw relative to the bridge of the nose. Mirroring the entire local
   space keeps the hands, eyeline, highlights and silhouettes aligned. */
typedef struct { int x,y,f; } CineAnchor;
static void cine_band(CineAnchor a,int l,int y,int r,int h,Color color){
    rect(a.x+(a.f>0?l:-r),a.y+y,r-l+1,h,color);
}
static void cine_line(CineAnchor a,int x,int y,int u,int v,Color color){
    line(a.x+x*a.f,a.y+y,a.x+u*a.f,a.y+v,color);
}
static void cine_round(CineAnchor a,int x,int y,int r,Color color){
    disk(a.x+x*a.f,a.y+y,r,color);
}
static void cine_ink(CineAnchor a,int x,int y,int u,int v,int w,Color c){
    stroke(a.x+x*a.f,a.y+y,a.x+u*a.f,a.y+v,w,c);
}

/* A cel is a series of horizontal silhouette keys {y,left,right}.
   Join both edges using fixed-point steps and paint an opaque span
   directly into the destination plane. No polygons or temporary atlas
   need to be expanded into RAM. Keys are ordered, maximum gap 32. */
typedef struct {int8_t y,l,r;} CineKey;
enum {
    CK_INK=C(0x180f2b),CK_DUSK=C(0x352344),CK_BLUE=C(0x495386),
    CK_CYAN=C(0x71e1d4),CK_ICE=C(0xccffff),CK_WHITE=C(0xfff7d3),
    CK_ROSE=C(0xff788a),CK_COPPER=C(0xcc505c),CK_SUN=C(0xffc852)
};
static CineAnchor cine_offset(CineAnchor a,int x,int y){
    a.x+=a.f*x;a.y+=y;return a;
}
static void cine_span(CineAnchor a,Color color,const CineKey *keys,int count){
    static const uint16_t step[33]={0,4096,2048,1365,1024,819,683,585,512,455,410,372,341,315,293,273,256,241,228,216,205,195,186,178,171,164,158,152,146,141,137,132,128};
    for(int k=1;k<count;k++){
        int y=keys[k-1].y,dy=keys[k].y-y;
        if((unsigned)dy>32u)continue;
        int d=step[dy];
        int l=(keys[k-1].l+64)*4096+2048,r=(keys[k-1].r+64)*4096+2048;
        int dl=(keys[k].l-keys[k-1].l)*d,dr=(keys[k].r-keys[k-1].r)*d;
        for(int j=0;j<dy;++j,l+=dl,r+=dr)
            cine_band(a,(l>>12)-64,y+j,(r>>12)-64,1,color);
    }
    cine_band(a,keys[count-1].l,keys[count-1].y,keys[count-1].r,1,color);
}
#define CINE_CEL(a,c,...) do {static const CineKey strip[]={__VA_ARGS__}; \
    cine_span((a),(c),strip,(int)(sizeof strip/sizeof *strip));}while(0)

static void cine_lips(CineAnchor a,int x,int y,int mouth,int smile,Color shadow){
    a=cine_offset(a,x,y);
    if(!mouth){
        cine_line(a,-6,-smile,-2,smile,CK_INK);
        cine_line(a,-2,smile,5,0,CK_INK);
        cine_line(a,-2,2+smile,2,2,shadow);
        if(smile)cine_line(a,-7,0,-5,-2,shadow);
    }else if(mouth==2){
        CINE_CEL(a,CK_INK,{-3,-1,2},{-1,-3,4},{2,-3,4},{4,-1,2});
        cine_band(a,0,-2,2,1,CK_WHITE);cine_band(a,-1,2,2,1,CK_ROSE);
    }else{
        int h=mouth==3?5:2;
        cine_line(a,-7,-1-smile,-4,-2,CK_INK);
        cine_band(a,-5,-2,5,h+1,CK_INK);
        cine_band(a,-4,-3,4,1,CK_INK);cine_band(a,-3,h-1,4,2,CK_INK);
        cine_band(a,-4,-2,4,1,CK_WHITE);cine_band(a,-2,-1,3,1,CREAM);
        if(h>2)cine_band(a,-1,h-2,3,2,CK_ROSE);
        cine_line(a,-3,h+2,3,h+1,shadow);
    }
}

/* The far eye is shorter and tucked under the bridge. The brow arches,
   iris and eyelid each follow a different part of the phrase. */
static void cine_eyes(CineAnchor a,const GhCineLook *p,int role,GhCinePose q){
    int glasses=role==GH_CINE_KIT||role==GH_CINE_ELIAS;
    int shades=role==GH_CINE_MANDEX;
    int lashes=p->style==1||role==GH_CINE_IVY||role==GH_CINE_TESS;
    int y=q.nod/2;
    for(int i=0;i<2;i++){
        int x=i?15:-5,w=i?5:7;
        int tilt=q.brow>2?(i?-2:2):0;
        int b=y-9-(i?q.brow/2:q.brow);
        cine_ink(a,x-w,b+tilt,x-2,b-2,2,p->hair);
        cine_ink(a,x-2,b-2,x+w,b-tilt,3,p->hair);
        cine_line(a,x-2,b-3,x+2,b-2,p->hairlight);
        if(shades){
            CineAnchor l=cine_offset(a,x,y);
            int m=w+2;
            cine_band(l,-m,-5,m,9,CK_INK);
            cine_band(l,-m+1,4,m-1,2,CK_INK);cine_band(l,-m+3,6,m-3,1,CK_INK);
            cine_band(l,-m+2,-3,m-2,6,CK_DUSK);
            cine_band(l,-m+3,3,m-3,2,CK_BLUE);
            cine_band(l,-m+1,-5,0,1,CK_COPPER);
            int dx=(q.phase+9*i)%82;
            int c=dx>52?0:(dx*(2*w-5))/52;
            cine_ink(l,-w+4+c,-3,-w+c,1,2,dx>52?LILAC:CK_ICE);
            cine_line(l,-w+6+c,-3,-w+4+c,-1,CK_CYAN);
            cine_line(l,1,4,w-2,4,CK_ROSE);
        }else{
            int h=q.blink==2?0:q.blink?1:(q.question&&q.phase>72?4:3);
            if(h){
                cine_band(a,x-w+1,y-h+1,x+w-1,h*2,CK_WHITE);
                cine_band(a,x-w,y,x+w,2,CK_WHITE);
                int pupil=x+q.gaze*3-1;
                cine_band(a,pupil-2,y-h,pupil+2,h*2+1,CK_INK);
                cine_band(a,pupil-1,y+h-1,pupil+1,1,glasses?CK_BLUE:TEAL);
                cine_band(a,pupil,y-h+2,pupil+1,1,CK_ICE);
            }
            int tilt2=lashes?2:0;
            cine_ink(a,x-w-tilt2,y-h+1-tilt2,x-2,y-h,2,CK_INK);
            cine_ink(a,x-2,y-h,x+w,y-h+1,2,CK_INK);
            cine_line(a,x-w+2,y+h+1,x+2,y+h+1,p->shadow);
            if(lashes)cine_line(a,x-w-1,y-h-2,x-w+3,y-h,CK_INK);
            if(glasses){
                Color metal=role==GH_CINE_KIT?CK_CYAN:CK_SUN;
                cine_band(a,x-w-1,y-6,x+w+1,1,CK_INK);
                cine_band(a,x-w-1,y-5,x+w+1,1,metal);
                cine_band(a,x-w-1,y+5,x+w+1,1,CK_INK);
                cine_band(a,x-w,y+6,x+w,1,metal);
                for(int j=-1;j<=1;j+=2){
                    cine_band(a,x+j*(w+2),y-5,x+j*(w+2),10,CK_INK);
                    cine_band(a,x+j*(w+1),y-4,x+j*(w+1),9,metal);
                }
                cine_line(a,x-w,y-3,x-w+1,y-4,CK_ICE);
            }
        }
    }
    if(glasses||shades){
        cine_ink(a,-23,y-4,-13,y-3,2,CK_INK);
        cine_ink(a,3,y-3,8,y-3,2,CK_INK);
        if(glasses)cine_band(a,4,y-3,7,1,CK_SUN);
    }
}


static void cine_hat(CineAnchor a,const GhCineLook *p,int role){
    if(role==GH_CINE_CROWN){
        /* Rolled toque with an inset pleat, shaped like a little crown. */
        for(int band=0;band<2;band++)for(int i=-1;i<=1;i++){
            int x=-2+i*17,y=i?-30:-36;
            cine_round(a,x,y,12-2*band,band?C(0xb8aac3):CK_INK);
            if(band)cine_round(a,x+2,y-2,8,CK_WHITE);
        }
        CINE_CEL(a,CK_INK,{-24,-26,23},{-12,-23,22});
        CINE_CEL(a,MILK,{-27,-23,20},{-14,-21,20});
        CINE_CEL(a,C(0xb8aac3),{-29,-23,-19},{-22,-22,-16},{-14,-21,-14});
        cine_band(a,-21,-18,20,3,p->collar);
        cine_line(a,-8,-31,-6,-21,CREAM);cine_line(a,4,-30,3,-20,CREAM);
        cine_band(a,9,-17,20,1,CK_ROSE);
    }else if(role==GH_CINE_FOREMAN){
        /* Salt-stained tarpaulin cap. */
        CINE_CEL(a,CK_INK,{-41,-20,3},{-37,-29,18},{-30,-34,25},{-20,-27,21},{-14,-22,17});
        CINE_CEL(a,TEAL,{-39,-20,3},{-34,-29,19},{-30,-31,22},{-21,-26,18});
        CINE_CEL(a,SHADOW_TEAL,{-39,-20,-16},{-34,-28,-13},{-30,-31,-9},{-21,-26,-15});
        cine_line(a,-31,-31,-23,-37,CK_CYAN);
        cine_line(a,-28,-31,-18,-36,JADE);cine_line(a,5,-38,18,-34,AQUA);
        CINE_CEL(a,CK_INK,{-26,-24,21},{-19,-24,29},{-13,1,31},{-11,21,28});
        cine_band(a,-23,-23,19,4,BRASS);cine_band(a,-18,-23,19,2,CK_SUN);
        cine_line(a,1,-17,29,-14,CK_BLUE);
        cine_round(a,8,-26,7,CK_INK);cine_round(a,8,-26,5,CK_SUN);
        cine_band(a,8,-29,8,7,WOOD);cine_band(a,6,-28,10,1,WOOD);
        cine_line(a,5,-25,8,-23,WOOD);cine_line(a,11,-25,8,-23,WOOD);
    }else if(role==GH_CINE_TESS){
        CINE_CEL(a,CK_INK,{-40,8,15},{-36,-18,23},{-32,-28,26},{-18,-25,22});
        CINE_CEL(a,p->coat,{-38,8,15},{-33,-22,22},{-30,-26,23},{-20,-23,20});
        CINE_CEL(a,CK_BLUE,{-38,8,15},{-34,-10,22},{-29,-5,22},{-26,-3,19});
        cine_line(a,-24,-32,9,-38,CK_ROSE);
        cine_line(a,10,-38,16,-38,CREAM);
        CINE_CEL(a,CK_INK,{-27,6,22},{-23,-25,22},{-18,-22,31},{-15,11,29});
        cine_ink(a,-22,-20,19,-24,3,GOLD);cine_line(a,0,-23,19,-25,MILK);
        cine_line(a,2,-18,29,-18,p->hairlight);
        cine_round(a,9,-26,6,CK_INK);cine_round(a,9,-26,4,GOLD);
        cine_band(a,0,-27,18,2,CK_SUN);cine_round(a,9,-26,2,WINE);
    }
}

static void cine_hair(CineAnchor a,const GhCineLook *p,int role,GhCinePose q){
    Color hair=p->hair,light=p->hairlight;
    int sweep=role==GH_CINE_MANDEX||role==GH_CINE_RAFE||role==GH_CINE_KIT;
    CINE_CEL(a,CK_INK,{-34,-14,5},{-30,-24,14},{-22,-30,20},{-12,-31,21},{-8,-30,-14},{5,-27,-19});
    CINE_CEL(a,hair,{-32,-14,5},{-28,-23,14},{-21,-28,19},{-13,-29,18},{-10,-28,-16},{4,-25,-19});
    CINE_CEL(a,CK_DUSK,{-20,-28,-25},{-13,-29,-17},{-3,-25,-18});
    cine_line(a,-29,-12,-26,-23,CK_CYAN);
    cine_line(a,-26,-23,-21,-28,AQUA);
    if(sweep){
        CineAnchor top=cine_offset(a,-q.follow/2,0);
        if(role==GH_CINE_RAFE){
            /* A flat, clipped quiff and twin shaved stripes. */
            CINE_CEL(top,CK_INK,{-38,5,18},{-34,-19,24},{-24,-25,25},{-15,-17,16});
            CINE_CEL(top,hair,{-36,5,18},{-32,-19,22},{-24,-23,23},{-17,-17,16});
            CINE_CEL(top,light,{-34,1,18},{-31,-12,14},{-25,-18,-10});
            cine_line(top,10,-36,19,-34,CK_ROSE);
            cine_line(a,-26,-13,-17,-17,light);
            cine_line(a,-26,-9,-17,-13,light);
        }else{
            /* Slicked curl for Mandex, shorter asymmetric fringe for Kit. */
            if(role==GH_CINE_MANDEX){
                CINE_CEL(top,CK_INK,{-40,-1,10},{-38,-16,22},{-30,-24,28},{-22,-23,27},{-14,-18,19},{-12,8,14});
                CINE_CEL(top,hair,{-38,-1,10},{-36,-16,21},{-30,-22,26},{-22,-21,25},{-16,-16,19},{-14,8,14});
                CINE_CEL(top,light,{-36,5,17},{-33,-10,20},{-31,-16,-4},{-26,-20,-17});
                cine_line(top,-20,-30,-11,-35,CK_CYAN);
                cine_line(top,-11,-35,4,-38,AQUA);
                cine_line(top,18,-35,23,-31,CK_ROSE);
                cine_line(top,24,-30,25,-25,CK_SUN);
                cine_line(top,1,-30,18,-32,C(0xd48049));
                cine_line(top,5,-28,11,-29,light);
                CINE_CEL(top,CK_INK,{-23,2,4},{-15,-5,2},{-11,-9,-7});
                CINE_CEL(top,hair,{-24,-1,6},{-18,-6,1},{-13,-8,-8});
                cine_line(top,-10,-23,3,-28,light);
            }else{
                CINE_CEL(top,CK_INK,{-43,-10,-8},{-34,-14,3},{-32,-23,22},{-21,-25,26},{-12,-15,11},{-7,-6,-4});
                CINE_CEL(top,hair,{-39,-10,-8},{-32,-14,2},{-30,-21,21},{-22,-23,24},{-14,-15,11},{-9,-6,-4});
                CINE_CEL(top,light,{-30,8,20},{-25,-4,14},{-14,-7,-4});
                cine_line(top,11,-30,-5,-20,CK_ICE);cine_line(top,15,-30,5,-23,CK_CYAN);
                cine_line(top,-21,-23,-14,-30,CK_ROSE);
            }
        }
    }else if(role==GH_CINE_MARA||role==GH_CINE_NELL||role==GH_CINE_IVY){
        CineAnchor top=cine_offset(a,-q.follow,0);
        if(role==GH_CINE_MARA){
            /* Frost's mass of copper hair, twisted into a bun. */
            cine_round(top,-22,-29,15,CK_INK);cine_round(top,-22,-29,13,hair);
            cine_round(top,-20,-32,9,light);
            cine_line(top,-34,-32,-28,-39,CK_CYAN);cine_line(top,-27,-40,-22,-41,CK_ICE);
            cine_ink(top,-30,-19,-15,-34,5,CK_INK);cine_ink(top,-30,-19,-15,-34,3,AQUA);
            cine_line(top,-27,-21,-15,-33,CK_ICE);
            CINE_CEL(a,CK_INK,{-38,0,8},{-34,-14,19},{-25,-23,25},{-17,-21,22},{-12,-21,-4},{-4,-20,-17});
            CINE_CEL(a,hair,{-36,0,8},{-32,-14,19},{-24,-21,23},{-18,-20,20},{-14,-20,-4},{-6,-20,-18});
            CINE_CEL(a,light,{-34,0,10},{-31,-11,13},{-25,-17,-7},{-17,-20,-18});
            cine_line(a,8,-35,17,-31,CK_ROSE);cine_line(a,17,-31,22,-26,CK_SUN);
            cine_line(a,-13,-17,5,-26,light);
        }else if(role==GH_CINE_NELL){
            for(int i=-2;i<=2;i++){
                int y=-32+i*i*2;
                cine_round(top,i*10-5,y,11,CK_INK);cine_round(top,i*10-5,y,9,hair);
                cine_line(top,i*10-9,y-6,i*10-4,y-8,light);
            }
            CINE_CEL(a,CK_INK,{-29,-12,17},{-24,-27,22},{-17,-27,23},{-11,-23,-10});
            CINE_CEL(a,p->collar,{-27,-12,17},{-22,-25,20},{-18,-24,21},{-13,-23,-10});
            cine_line(a,-21,-22,9,-27,CK_CYAN);
            for(int i=0;i<6;i++)cine_round(a,-21+i*7,-16-i,1,MILK);
            cine_round(a,-25,-15,6,CK_INK);cine_round(a,-25,-15,4,JADE);
        }else{
            /* Fringe swept from right to left, flower at the temple. */
            for(int i=-1;i<=1;i++){
                cine_round(top,-3+i*13,-26,12,CK_INK);cine_round(top,-3+i*13,-26,10,hair);
                cine_line(top,-9+i*13,-32,-1+i*13,-35,light);
            }
            CINE_CEL(a,hair,{-28,-20,20},{-19,-23,15},{-13,-21,-2},{-8,-18,-16});
            cine_line(a,-15,-16,4,-25,light);cine_line(a,-19,-18,-3,-26,light);
            cine_line(a,-19,-20,-7,-26,CK_SUN);
            for(int k=0;k<2;k++)for(int i=0;i<4;i++){
                int x=-24+((i==0)-(i==1))*5,y=-20+((i==2)-(i==3))*5;
                cine_round(top,x,y,6-2*k,k?(i<2?RED:CK_ROSE):CK_INK);
            }
            cine_round(top,-24,-20,4,WINE);cine_round(top,-24,-20,3,CK_SUN);
            cine_round(top,-23,-21,1,MILK);
        }
    }else if(role==GH_CINE_ELIAS){
        CINE_CEL(a,CK_INK,{-37,-23,-16},{-34,-21,10},{-29,-25,21},{-23,-26,25},{-15,-21,23},{-12,15,21});
        CINE_CEL(a,hair,{-35,-20,-16},{-32,-18,10},{-27,-23,21},{-23,-24,23},{-16,-20,21},{-14,15,20});
        CINE_CEL(a,light,{-31,-17,-6},{-28,-7,9},{-24,5,18},{-18,18,20});
        cine_line(a,-14,-30,6,-28,CK_CYAN);cine_line(a,8,-27,18,-22,LILAC);
        cine_line(a,-5,-24,13,-20,light);
    }else if(role==GH_CINE_ORIN){
        CINE_CEL(a,CK_INK,{-40,0,2},{-34,-17,10},{-32,-18,18},{-25,-28,18},{-18,-28,15});
        CINE_CEL(a,hair,{-37,0,2},{-32,-16,9},{-30,-17,16},{-24,-26,16},{-19,-26,14});
        cine_line(a,-25,-24,-16,-31,CK_ROSE);
        cine_ink(a,-26,-15,22,-24,7,CK_INK);cine_line(a,-25,-15,20,-23,BRASS);
        for(int j=0;j<2;j++){
            int x=-5+22*j,y=-23-3*j;
            cine_round(a,x,y,11,CK_INK);cine_round(a,x,y,9,RUST);
            cine_round(a,x,y,7,CK_DUSK);cine_round(a,x+1,y+1,5,CK_BLUE);
            cine_line(a,x-5,y,x,y-5,CK_CYAN);cine_line(a,x-3,y+1,x+1,y-3,CK_ICE);
            cine_line(a,x,y+4,x+4,y+4,CK_ROSE);
        }
    }else cine_hat(a,p,role);
}

static void cine_head(CineAnchor a,const GhCineLook *p,int role,GhCinePose q){
    int broad=p->style==3||role==GH_CINE_FOREMAN||role==GH_CINE_CROWN;
    int beard=role==GH_CINE_RAFE||role==GH_CINE_FOREMAN||role==GH_CINE_ORIN;
    int jaw=q.mouth>=2?2:q.mouth;
    CineAnchor j=cine_offset(a,0,jaw);
    if(broad){
        CINE_CEL(j,CK_INK,{-24,-17,14},{-16,-24,23},{-6,-26,25},{7,-26,26},{19,-18,24},{27,-6,18},{30,0,12});
        CINE_CEL(j,p->shadow,{-22,-17,14},{-15,-22,21},{-6,-24,23},{7,-24,24},{19,-16,22},{26,-4,16},{28,0,11});
        CINE_CEL(j,p->skin,{-17,-14,17},{-10,-17,22},{6,-17,24},{17,-9,22},{24,-1,18},{26,3,13});
        CINE_CEL(j,p->light,{6,11,23},{15,16,22},{23,10,18},{25,4,13});
        cine_line(j,14,25,19,21,CREAM);
    }else{
        CINE_CEL(j,CK_INK,{-24,-17,14},{-16,-24,22},{-6,-26,25},{7,-22,24},{14,-16,22},{24,-1,16},{28,6,11});
        CINE_CEL(j,p->shadow,{-22,-17,14},{-15,-22,20},{-6,-24,23},{7,-20,22},{15,-12,20},{22,0,15},{26,6,10});
        CINE_CEL(j,p->skin,{-17,-16,17},{-11,-17,21},{7,-13,22},{13,-10,20},{20,1,16},{25,7,10});
        CINE_CEL(j,p->light,{6,10,21},{13,14,20},{21,8,15},{24,6,10});
        cine_line(j,9,24,13,21,CREAM);
    }
    CINE_CEL(a,p->light,{-20,-6,11},{-17,-13,17},{-8,-9,21},{1,4,21},{6,0,19},{10,4,11});
    CINE_CEL(a,p->shadow,{-7,-14,-7},{-4,-15,4},{0,-14,-4},{3,-13,-10});
    CINE_CEL(a,p->skin,{-7,12,21},{-2,7,21},{3,8,17});
    CINE_CEL(a,p->shadow,{3,-15,-13},{7,-15,-1},{11,-9,-5});
    cine_line(a,-13,4,-7,5,p->skin);cine_line(a,-11,5,-8,6,p->skin);
    cine_line(a,16,6,21,5,CREAM);
    if(role==GH_CINE_IVY||role==GH_CINE_MARA){
        for(int x=-9;x<=-3;x+=3)cine_band(a,x,6+(x==-6?2:0),x,1,RUST);
        cine_band(a,18,6,18,1,RUST);cine_band(a,15,7,15,1,RUST);
    }
    if(role==GH_CINE_ORIN){
        cine_ink(a,-12,5,-6,7,3,WOOD);cine_line(a,-12,9,-8,10,WOOD);
        cine_line(a,15,7,20,5,p->shadow);
    }
    cine_hair(a,p,role,q);
    CineAnchor e=cine_offset(a,-24,3);
    CINE_CEL(e,CK_INK,{-8,-4,3},{-5,-8,7},{2,-8,7},{8,-3,6},{9,0,4});
    CINE_CEL(e,p->skin,{-6,-4,3},{-4,-6,5},{2,-6,6},{7,0,4});
    cine_line(e,-6,-3,-6,1,CK_CYAN);
    cine_ink(e,-3,-1,1,-3,3,p->shadow);cine_ink(e,1,-3,3,2,3,p->shadow);
    cine_ink(e,-1,1,1,2,2,p->shadow);cine_line(e,-2,5,1,6,p->light);
    if(p->style==1||p->style==5||role==GH_CINE_KIT||role==GH_CINE_RAFE){
        int cx=-23+q.follow/2;
        cine_round(a,-23,10,3,CK_INK);cine_round(a,-23,10,2,GOLD);
        if(role==GH_CINE_MARA||role==GH_CINE_KIT){
            cine_line(a,-23,11,cx,17,CK_SUN);
            cine_round(a,cx,17,4,CK_INK);cine_round(a,cx,17,3,p->collar);
            cine_line(a,cx-1,16,cx,15,CK_ICE);
        }
        cine_round(a,-23,9,1,CK_WHITE);
    }
    if(beard){
        CINE_CEL(j,CK_INK,{4,-20,-17},{10,-19,-14},{18,-14,0},{22,-11,18},{29,-4,17},{33,1,12});
        CINE_CEL(j,p->hair,{4,-19,-16},{12,-17,-8},{17,-14,-3},{22,-9,19},{27,-5,17},{31,1,12});
        CINE_CEL(j,p->hair,{10,22,23},{14,20,22},{19,16,21},{22,10,19});
        CINE_CEL(j,p->hairlight,{12,-16,-15},{21,-10,-5},{28,-1,4});
        cine_line(j,-14,19,0,30,CK_BLUE);
        cine_line(j,13,28,18,23,p->hairlight);
        cine_line(j,6,25,9,25,p->hairlight);
        if(role==GH_CINE_FOREMAN){
            cine_line(j,-11,18,-8,22,LILAC);cine_line(j,-9,17,-7,20,LILAC);
            cine_line(j,12,29,15,26,LILAC);cine_line(j,15,28,17,26,SLATE);
        }
    }else if(role==GH_CINE_MANDEX){
        CINE_CEL(a,p->hair,{-6,-20,-16},{6,-19,-15},{13,-17,-10},{19,-10,-5},{21,-4,-3});
        cine_line(a,-17,12,-10,17,p->hairlight);
    }
    /* Bridge, nostril and a single hard glint on the tip. */
    int nose=role==GH_CINE_ELIAS?3:role==GH_CINE_FOREMAN?2:0;
    cine_ink(a,5,0,6,7,3,p->shadow);
    cine_ink(a,7,0,12+nose,6,4,p->light);
    cine_line(a,4,7,10+nose,9,p->shadow);
    cine_line(a,10+nose,9,13+nose,6,WOOD);
    cine_line(a,10,4,12+nose,6,CK_WHITE);
    cine_line(a,5,7,7,8,WOOD);
    cine_eyes(a,p,role,q);
    if(p->style==3||role==GH_CINE_CROWN||role==GH_CINE_FOREMAN){
        Color c=role==GH_CINE_MANDEX?C(0x412237):p->hair;
        CINE_CEL(a,c,{9,4,8},{10,0,14},{13,-5,19},{14,-4,16});
        cine_line(a,-4,13,-6,15,c);cine_line(a,18,13,19,15,c);
        cine_line(a,-3,12,4,10,p->hairlight);cine_line(a,11,10,15,11,p->hairlight);
        if(role==GH_CINE_CROWN){
            cine_ink(a,-3,13,-9,10,3,c);cine_ink(a,16,13,21,9,3,c);
        }
    }
    cine_lips(a,8,broad?16:14,q.mouth,q.smile,p->shadow);
}


/* The forearm goes through the same low rest pose on both sides of a
   speech beat. Fingers uncurl first, then the wrist follows the elbow. */
static void cine_hand(CineAnchor a,const GhCineLook *p,GhCinePose q){
    int lift=q.gesture;
    int listen=!q.speaking&&(q.question||q.hand==GH_CINE_POINT||q.hand==GH_CINE_FIST);
    if(listen){
        /* A listener rests their chin on a knuckle and lets go before
           the next line. Their speaking gesture and mouth stay idle. */
        lift=gh_cine_pulse(q.phase,10,44,116,20);
        q.hand=GH_CINE_FIST;
    }else if(q.phase>=65&&q.phase<119){
        if(q.hand==GH_CINE_POINT)q.hand=GH_CINE_FIST;
        else if(q.hand==GH_CINE_FIST)q.hand=GH_CINE_HEART;
    }
    int heart=q.hand==GH_CINE_HEART;
    int ex=31-lift/5,ey=34-3*lift/4;
    int wx=heart?34-9*lift/10:listen?34-lift:34+lift/2;
    int wy=41-(listen?41:43)*lift/20;
    if(listen)wy+=q.nod/2;
    cine_ink(a,21,4,ex,ey,19,CK_INK);cine_ink(a,21,4,ex,ey,15,p->coat);
    cine_line(a,25,0,ex+7,ey,p->collar);
    cine_ink(a,ex,ey,wx,wy,17,CK_INK);cine_ink(a,ex,ey,wx,wy,13,p->coat);
    cine_ink(a,ex-4,ey,wx-4,wy,3,CK_DUSK);
    cine_line(a,ex+5,ey,wx+5,wy,p->collar);
    cine_ink(a,wx,wy+3,wx,wy+1,15,CK_INK);
    cine_ink(a,wx,wy+3,wx,wy+1,12,p->collar);
    cine_line(a,wx-4,wy+5,wx+1,wy+6,CREAM);
    if(lift<1)return;
    CineAnchor h=cine_offset(a,wx,wy-5);
    if(q.hand==GH_CINE_PALM||heart){
        if(heart)h.f=-h.f;
        int reach=10+lift/6;
        CINE_CEL(h,CK_INK,{-9,-7,-4},{-4,-9,4},{2,-7,7},{7,-5,5});
        CINE_CEL(h,p->shadow,{-7,-6,-5},{-3,-7,4},{2,-6,5},{5,-4,3});
        for(int i=0;i<3;i++){
            int x=reach+(i==1?1:0)-i*2,y=i*3-5;
            cine_ink(h,1,y+1,x,y-2,5,CK_INK);
            cine_ink(h,1,y+1,x,y-2,3,i?p->skin:p->light);
            cine_line(h,3,y,x-1,y-3,p->light);
        }
        CINE_CEL(h,p->skin,{-4,-4,4},{-1,-5,4},{3,-3,5});
        cine_ink(h,-5,-2,-7,-8,6,CK_INK);
        cine_ink(h,-4,-1,-7,-8,3,p->skin);
        cine_line(h,-5,-3,-7,-8,p->light);
        cine_line(h,-2,-3,1,-1,p->shadow);
    }else{
        CINE_CEL(h,CK_INK,{-8,-5,3},{-5,-8,7},{3,-7,7},{7,-5,3});
        CINE_CEL(h,p->shadow,{-6,-4,3},{-4,-6,5},{3,-6,5},{5,-4,2});
        CINE_CEL(h,p->skin,{-6,-3,3},{-4,-5,5},{1,-5,5},{4,-1,4});
        cine_line(h,-5,-4,-3,-6,p->light);cine_line(h,-3,-6,3,-6,p->light);
        if(q.hand==GH_CINE_POINT){
            int x=6+lift/2,y=-4-lift/4;
            cine_ink(h,2,-5,x,y,7,CK_INK);
            cine_ink(h,1,-5,x,y,4,p->skin);
            cine_line(h,2,-7,x,y-2,p->light);
        }
        for(int j=0;j<3;++j){
            cine_band(h,2,-3+j*3,5,1,p->shadow);
            cine_band(h,3,-4+j*3,5,1,p->light);
        }
        cine_ink(h,-4,-3,1,-1,4,p->shadow);
        cine_ink(h,-4,-4,1,-2,3,p->skin);
        cine_line(h,-4,-5,1,-3,p->light);
    }
}


/* Seams and lapels lead back towards the face. The cape, the sailor's
   collar, the chef's double buttons and the folded scarf keep their
   separate silhouettes even when the characters blink together. */
static void cine_jacket(CineAnchor a,const GhCineLook *p,int role,GhCinePose q,Color trim){
    int hero=role==GH_CINE_MANDEX,chef=role==GH_CINE_CROWN;
    CINE_CEL(a,CK_INK,{-12,-22,10},{-6,-33,21},{0,-41,28},{14,-47,36},{30,-49,36},{42,-50,36});
    CINE_CEL(a,p->coat,{-10,-22,10},{-4,-32,21},{2,-39,26},{15,-45,34},{30,-47,34},{42,-48,34});
    CINE_CEL(a,CK_DUSK,{0,-36,-34},{11,-42,-26},{22,-46,-20},{40,-48,-16});
    CINE_CEL(a,p->coat,{0,-36,-30},{7,-39,-26},{16,-43,-25},{34,-47,-30});
    CINE_CEL(a,CK_DUSK,{10,-29,-25},{17,-27,-22},{30,-25,-16});
    CINE_CEL(a,CK_DUSK,{18,-31,-29},{27,-35,-31},{34,-40,-33});
    cine_line(a,-45,16,-39,2,CK_CYAN);cine_line(a,-39,2,-28,-5,CK_ICE);
    cine_line(a,-43,16,-39,7,AQUA);cine_line(a,-36,6,-29,4,CK_BLUE);
    cine_line(a,-39,24,-29,15,CK_BLUE);cine_line(a,-18,17,-9,25,CK_DUSK);
    cine_ink(a,-5,-17,-3,2,28,CK_INK);cine_ink(a,-5,-17,-3,2,24,p->shadow);
    CINE_CEL(a,p->skin,{-10,-6,8},{3,-3,9},{11,4,7});
    if(hero){
        /* Huge pink towel with a folded selvedge and a brass M clasp. */
        CineAnchor fold=cine_offset(a,q.follow,0);
        CINE_CEL(fold,CK_INK,{-13,-24,-19},{-5,-39,0},{3,-44,8},{14,-48,11},{30,-50,13});
        CINE_CEL(fold,WINE,{-10,-24,-19},{-4,-38,-1},{3,-42,5},{14,-47,8},{30,-49,10});
        CINE_CEL(fold,RED,{-9,-24,-22},{-4,-35,-14},{4,-40,-22},{14,-44,-36},{26,-47,-46});
        CINE_CEL(fold,CK_ROSE,{-9,-24,-22},{-4,-35,-32},{8,-42,-39},{15,-45,-44});
        CINE_CEL(fold,CK_DUSK,{0,-23,-21},{11,-26,-22},{30,-40,-29});
        cine_line(fold,-43,10,-30,-6,CK_CYAN);
        cine_line(fold,-34,4,-25,-3,PINK);cine_line(fold,-38,14,-32,6,CK_ROSE);
        /* The crest follows the chest, independent of the cape tail. */
        CINE_CEL(a,CK_INK,{-4,-18,-15},{2,-17,3},{12,-8,11},{22,3,14},{30,8,14});
        CINE_CEL(a,RED,{-3,-17,-15},{2,-15,1},{11,-7,9},{22,4,12},{30,10,12});
        cine_ink(a,-18,-5,9,14,7,CK_INK);cine_ink(a,-18,-5,9,14,4,CK_ROSE);
        cine_ink(a,10,13,18,-4,7,CK_INK);cine_ink(a,10,13,18,-4,4,RED);
        cine_line(a,-16,-6,9,12,CREAM);cine_line(a,11,14,18,-2,CK_ROSE);
        cine_round(a,8,15,9,CK_INK);cine_round(a,8,15,7,BRASS);
        cine_round(a,8,14,6,CK_SUN);cine_line(a,3,11,6,9,MILK);
        cine_band(a,4,11,5,7,WINE);cine_band(a,11,11,12,7,WINE);
        cine_ink(a,5,11,8,15,2,WINE);cine_ink(a,8,15,11,11,2,WINE);
    }else if(chef){
        CINE_CEL(a,CK_WHITE,{-2,-20,16},{10,-9,24},{30,-13,24});
        cine_ink(a,-22,-3,7,9,8,WINE);cine_ink(a,7,9,17,-1,7,WINE);
        cine_line(a,-21,-5,6,6,CK_COPPER);
        cine_ink(a,6,11,-1,20,5,RED);cine_ink(a,8,11,8,22,5,WINE);
        for(int i=-1;i<=1;i+=2)for(int j=0;j<=1;j++){
            int x=4+i*12,y=14+10*j;
            cine_round(a,x,y,3,CK_INK);cine_round(a,x,y-1,1,CK_SUN);
        }
    }else if(role==GH_CINE_MARA||role==GH_CINE_NELL){
        /* A cable-knit winter scarf and a split rubber jacket. */
        CINE_CEL(a,CK_INK,{-12,-24,-19},{-3,-28,20},{9,-18,21},{16,-1,15});
        CINE_CEL(a,p->collar,{-9,-23,-20},{-2,-25,18},{6,-17,19},{14,0,15});
        CINE_CEL(a,TEAL,{0,-23,-20},{7,-16,-5},{13,0,10});
        cine_line(a,-15,0,9,9,CK_ICE);cine_line(a,9,9,17,1,MILK);
        cine_line(a,-13,4,-3,9,SHADOW_TEAL);
        if(role==GH_CINE_MARA){
            cine_ink(a,10,12,1+q.follow,32,12,CK_INK);cine_ink(a,10,12,1+q.follow,32,9,JADE);
            cine_line(a,11,12,3+q.follow,32,CK_ICE);
        }else{
            cine_band(a,7,17,9,16,CK_INK);cine_band(a,7,17,7,16,CK_SUN);
            cine_band(a,5,17,9,6,BRASS);cine_band(a,5,17,7,4,CREAM);
        }
    }else{
        CINE_CEL(a,CK_INK,{-5,-20,-14},{-1,-22,17},{12,-12,18},{25,4,10});
        CINE_CEL(a,p->collar,{-4,-18,-14},{0,-20,16},{11,-11,16},{22,4,10});
        CINE_CEL(a,CK_DUSK,{-4,-16,-12},{0,-11,13},{12,6,9});
        cine_line(a,-19,-2,5,20,MILK);cine_line(a,9,20,16,2,trim);
        if(role==GH_CINE_RAFE||role==GH_CINE_ELIAS){
            CINE_CEL(a,CK_WHITE,{-1,-9,11},{9,5,8});
            cine_ink(a,-17,3,1,16,5,CK_DUSK);cine_line(a,-15,2,2,15,p->collar);
        }
        if(role==GH_CINE_FOREMAN||role==GH_CINE_TESS){
            cine_ink(a,-35,2,-23,-4,7,CK_INK);cine_ink(a,-35,2,-23,-4,4,GOLD);
            cine_line(a,-37,2,-24,-5,MILK);
            for(int i=0;i<3;i++)cine_line(a,-34+i*3,1-i,-31+i*3,4-i,BRASS);
        }else if(role==GH_CINE_ORIN){
            cine_ink(a,-24,-3,-9,34,10,CK_INK);cine_ink(a,-24,-3,-9,34,6,WOOD);
            cine_line(a,-26,-1,-12,33,BRASS);
        }
        cine_ink(a,7,23,7,32,3,CK_DUSK);cine_round(a,7,25,2,CK_SUN);
    }
    if(!hero&&!chef){
        CineAnchor pin=cine_offset(a,-17,12);
        cine_round(pin,0,0,7,CK_INK);cine_round(pin,0,0,6,BRASS);
        cine_round(pin,0,0,5,trim);
        cine_line(pin,-5,-3,-2,-6,MILK);
        if(role==GH_CINE_IVY){
            CINE_CEL(pin,SHADOW_TEAL,{-4,2,3},{-2,-1,3},{0,-3,2},{2,-3,0});
            cine_line(pin,-4,4,2,-2,MILK);
        }else if(role==GH_CINE_MARA){
            cine_band(pin,0,-4,0,9,CK_WHITE);
            cine_line(pin,-3,-2,3,2,CK_WHITE);cine_line(pin,-3,2,3,-2,CK_WHITE);
        }else if(role==GH_CINE_KIT){
            cine_line(pin,0,-4,0,0,CK_INK);cine_line(pin,0,0,2,2,CK_INK);
            cine_round(pin,0,0,1,CK_WHITE);
        }else if(role==GH_CINE_FOREMAN||role==GH_CINE_RAFE){
            cine_band(pin,0,-4,0,8,CK_INK);cine_band(pin,-2,-2,2,1,CK_INK);
            cine_line(pin,0,3,3,0,CK_INK);cine_line(pin,0,3,-3,0,CK_INK);
        }else if(role==GH_CINE_ORIN||role==GH_CINE_NELL){
            CINE_CEL(pin,CK_INK,{-4,0,0},{1,-3,3},{4,-1,1});
            CINE_CEL(pin,role==GH_CINE_ORIN?CK_SUN:CK_ICE,{-2,0,0},{1,-2,2},{3,-1,1});
        }else if(role==GH_CINE_ELIAS){
            cine_round(pin,0,0,4,CK_INK);cine_round(pin,0,0,3,CK_BLUE);
            cine_line(pin,-2,1,1,-2,CK_ICE);
        }else{
            cine_band(pin,-4,-1,4,2,CK_INK);cine_round(pin,0,0,3,CK_INK);
            cine_band(pin,-3,-1,3,1,CK_WHITE);cine_band(pin,-1,1,1,1,CK_WHITE);
        }
    }
}

static void cine_actor(int cx,int role,GhCinePose q,Color trim){
    const GhCineLook *p=&cine_looks[role];
    int f=q.facing;
    CineAnchor a={cx+f*q.lean/2,108+q.bob,f};
    CineAnchor head={cx+f*q.lean,72+q.bob+q.nod,f};
    if(role==GH_CINE_IVY||role==GH_CINE_NELL||role==GH_CINE_TESS||role==GH_CINE_KIT){
        CineAnchor back=cine_offset(head,q.follow,0);
        CINE_CEL(back,CK_INK,{-22,-24,-16},{-6,-33,-9},{13,-36,-10},{25,-42,-7},{34,-37,-3});
        CINE_CEL(back,p->hair,{-21,-23,-17},{-5,-31,-10},{13,-34,-11},{25,-40,-8},{32,-36,-4});
        cine_line(back,-39,23,-33,12,CK_CYAN);
        cine_line(back,-34,22,-30,13,p->hairlight);
        cine_line(back,-33,9,-30,-6,CK_BLUE);
    }
    cine_jacket(a,p,role,q,trim);
    cine_head(head,p,role,q);
    cine_hand(a,p,q);
}


/* The lid, the steam and the surface boil are offset from the dialogue.
   The base of the copper pot stays planted on its trivet. */
static void cine_stew(int cx,GhCinePose q,int tick,int beat){
    rect(cx-37,124,75,18,CK_INK);rect(cx-35,126,71,3,BRASS);
    rect(cx-32,126,64,2,GOLD);rect(cx-26,126,52,2,WOOD);
    rect(cx-33,131,67,8,CK_DUSK);rect(cx-29,131,59,2,TEAL);
    CineAnchor a={cx,85,-1};
    int lift=4+q.gesture/2+gh_support_wave(tick%28,28,4);
    for(int i=0;i<3;++i){
        int t=(tick+16*i)%48;
        int x=(i-1)*16+gh_support_wave(t,48,5)-3;
        int y=-21-t/2;
        int drift=gh_support_wave(t,48,6);
        cine_ink(a,x,y,x+drift,y-6,2,LILAC);
        cine_ink(a,x+drift,y-6,x-2,y-13,2,t>31?LILAC:CREAM);
        cine_line(a,x-2,y-13,x+2,y-17,t>31?CK_BLUE:CK_ICE);
        cine_round(a,x-7,y-2,i==1?1:2,CK_ROSE);
    }
    for(int side=-1;side<=1;side+=2){
        cine_round(a,side*34,10,14,CK_INK);cine_round(a,side*34,10,12,RUST);
        cine_round(a,side*34,10,8,CK_INK);
        cine_line(a,side*34,-1,side*42,2,CK_SUN);
        cine_line(a,side*42,2,side*45,9,CK_WHITE);
        cine_line(a,side*42,18,side*37,21,CK_CYAN);
    }
    CINE_CEL(a,CK_INK,{-4,-35,35},{17,-32,32},{29,-28,28},{40,-20,20},{43,-12,12});
    CINE_CEL(a,WINE,{-2,-33,33},{17,-30,30},{28,-26,26},{38,-19,19},{41,-12,12});
    CINE_CEL(a,RUST,{1,-30,30},{17,-28,30},{29,-23,25},{36,-9,20});
    CINE_CEL(a,GOLD,{1,-21,27},{21,-18,27},{30,-11,22},{34,0,15});
    CINE_CEL(a,CK_SUN,{3,-12,25},{15,-9,25},{25,1,22},{30,10,20});
    cine_ink(a,-31,5,-29,19,3,CK_BLUE);cine_line(a,-31,5,-30,13,CK_CYAN);
    cine_line(a,-29,21,-25,28,CK_ROSE);cine_line(a,-24,29,-20,35,CK_ROSE);
    cine_line(a,29,6,28,17,MILK);cine_line(a,27,18,24,26,CK_WHITE);
    cine_band(a,-37,-6,37,11,CK_INK);cine_band(a,-35,-4,35,7,BRASS);
    cine_band(a,-31,-3,31,3,WINE);cine_band(a,-8,1,34,2,CREAM);
    cine_band(a,-34,1,-27,2,CK_CYAN);
    for(int i=0;i<6;++i){
        int t=(tick+8*i)%32;
        int h=gh_support_wave(t,32,7);
        int x=-24+i*9;
        cine_round(a,x,-3-h,3,CK_INK);cine_round(a,x,-3-h,2,i&1?RED:JADE);
        cine_band(a,x,-4-h,x+1,1,i&1?CK_ROSE:CK_CYAN);
    }
    CineAnchor face=cine_offset(a,q.lean,q.bob+q.nod/2);
    for(int i=0;i<2;++i){
        int x=-9+i*22;
        if(q.blink==2||((beat==0||beat==7)&&i==0&&q.phase>16&&q.phase<48)){
            cine_ink(face,x-6,15,x,12,3,CK_INK);cine_ink(face,x,12,x+5,15,3,CK_INK);
        }else{
            cine_round(face,x,15,8,CK_INK);cine_round(face,x,15,6,MILK);
            cine_round(face,x+q.gaze+1,15,4,CK_INK);cine_round(face,x+1,13,1,CK_ICE);
            cine_band(face,x+1,17,x+3,1,TEAL);
        }
        cine_ink(face,x-5,6,x+4,5-q.brow/2,2,WOOD);
    }
    cine_lips(face,3,27,q.mouth,1,BRASS);
    CineAnchor lid=cine_offset(a,q.follow,-8-lift);
    CINE_CEL(lid,CK_INK,{-15,2,9},{-12,-14,19},{-6,-25,27},{-1,-31,31},{2,-32,22});
    CINE_CEL(lid,SHADOW_TEAL,{-13,2,9},{-10,-14,18},{-5,-23,25},{-2,-28,29},{0,-30,20});
    CINE_CEL(lid,TEAL,{-12,5,11},{-7,-9,19},{-4,-15,24},{-2,-18,22});
    cine_ink(lid,7,-10,18,-8,2,JADE);
    cine_line(lid,11,-10,17,-9,CK_CYAN);cine_line(lid,19,-8,22,-6,CK_ICE);
    cine_round(lid,3,-15,7,CK_INK);cine_round(lid,3,-15,5,RUST);
    cine_round(lid,4,-16,4,GOLD);cine_round(lid,5,-18,1,CK_WHITE);
    cine_ink(lid,-35,3,34,-3,8,CK_INK);
    cine_ink(lid,-35,3,34,-3,4,JADE);
    cine_line(lid,2,-2,32,-5,CK_CYAN);
}


static void cinema_speaker(int role,int tick,int duration,Color trim,int beat){
    GhCinePose q=gh_cine_act(role,tick,duration,beat,1,0);
    cine_actor(203,role,q,trim);
}

/* Keep the eyeline across lines and hold both actors in the same
   physical space. Only the current speaker articulates the words. */
static void cinema_chapter(int chapter,int beat,int local,Color trim){
    GhChapterBeat line=gh_chapter_beat(chapter,beat);
    int role=gh_cine_role(line.speaker);
    int other=role;
    if(role==GH_CINE_MANDEX){
        int i=beat-1;
        while(i>=0&&other==GH_CINE_MANDEX)
            other=gh_cine_role(gh_chapter_beat(chapter,i--).speaker);
        if(other==GH_CINE_MANDEX)other=GH_CINE_STEW;
    }
    GhCinePose lead=gh_cine_act(GH_CINE_MANDEX,local,GH_CHAPTER_BEAT,beat,role==GH_CINE_MANDEX,line.line);
    GhCinePose reply=gh_cine_act(other,local,GH_CHAPTER_BEAT,beat,role==other,line.line);
    cine_actor(48,GH_CINE_MANDEX,lead,trim);
    if(other==GH_CINE_STEW)cine_stew(200,reply,beat*GH_CHAPTER_BEAT+local,beat);
    else cine_actor(208,other,reply,trim);
}

#undef CINE_CEL
