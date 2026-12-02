/* Close shots of the two dancers. Coordinates here are in screen pixels.
   The three camera positions keep the same mirror, cushion and ivory piping
   as the street-scale view; the actors have different portrait cels. */
static const char *const front_face[] = {
    "       ######        ",
    "     ##hrhhhh##      ",
    "    #hhrrrhhhhhh#    ",
    "   #hhrrrhhhhhhhh#   ",
    "  #hhhhhddmssmhhhd#  ",
    "  #hhdmsssllllsshd#  ",
    "  #hdmsmssllllsssd#  ",
    "  #h###############  ",
    " #mh##ww###d##w####  ",
    " #msd#####ssl####d   ",
    "  #mmsbbmsslssbbs#   ",
    "   #msbmssmmssmsm#   ",
    "    #mshhhddhhhsm#   ",
    "    #dhmssbbbmmd#    ",
    "     #dhmssmmhd#     ",
    "      #hhhrrhh#      ",
    "       #dmmssd       "
};
static const char *const chest_close[] = {
    "        ddmmmdd         ",
    "    ##dmssllssmd##      ",
    "   #mssllllsssllssm#    ",
    "  #mssllssmsssssllsm#   ",
    " #dsslsmsmsmsmsmsslsm#  ",
    "#dssllssmssmsssllsssm#  ",
    "#mssllmssmsdmssllsssm#  ",
    " #mssbbssmmmdsbbssms#   ",
    "  #mmssmdsssmmdssmd#    ",
    "  #dmmssmssssssmdsm#    ",
    " #dmssssslllllssmssm#   ",
    " #dmsssslllllllsslsm#   ",
    " #dmsssllllllllssllsm#  ",
    "#dmmssslllsllllssslss#  ",
    "#dmmsssllsmdsllssslss#  ",
    " #dmmsssssmdssssslsm#   ",
    "  #dmmssssssssssssm#    ",
    "   #ddmmsssssmmmsm#     ",
    "     ##ddddmmdd###      "
};
#include "bath_portraits.h"

/* Stretch the individual scanlines between shoulder and waist. This lets
   the rib cage lead a turn while the hips and weight arrive a beat later. */
static void close_cel(int x,int y,const char *const *rows,int h,int scale,
                      int lean,int squash,const Color *pal) {
    for(int j=0;j<h;++j) {
        int xx=x+lean*(h-1-j)/h, yy=y+j*scale+j*squash/h;
        int hh=scale+((j+1)*squash/h-j*squash/h);
        const char *row=rows[j];
        for(int i=0;row[i];) {
            int start=i;
            char c=row[i++];
            while(row[i]==c)++i;
            if(c!=' ')rect(xx+start*scale,yy,(i-start)*scale,hh,pal[ink_index(c)]);
        }
    }
}
static void close_hand(int x,int y,int side,int lifted,const Color *p) {
    int dir=side<0?-1:1;
    brush(x,y,7,p[LOW]); brush(x,y-1,6,p[SKIN]);
    if(lifted) {
        for(int i=0;i<3;++i) {
            int fx=x+dir*(i-1), reach=i==1?6:4;
            rect(fx,y-reach,1,reach-1,p[i==1?LIGHT:SKIN]);
            plot(fx,y-reach-1,p[MID]);
        }
        line(x+dir*2,y+1,x+dir*5,y-2,p[MID]); plot(x+dir*5,y-3,p[LIGHT]);
        plot(x-dir*2,y+2,p[LOW]);
    } else {
        for(int i=0;i<3;++i) {
            int reach=i==1?5:4;
            line(x,y+i-1,x+dir*reach,y+i-1,p[i==1?LIGHT:SKIN]);
            plot(x+dir*(reach+1),y+i-1,p[MID]);
        }
        line(x,y-1,x+dir*3,y-4,p[SKIN]); plot(x+dir*3,y-4,p[LIGHT]);
    }
}
static void close_leg(int x,int y,int kx,int ky,int fx,int fy,int wide,
                      const Color *p,int far) {
    Color lit=far?p[MID]:p[SKIN];
    stroke(x,y,kx,ky,wide+2,p[BODY_INK]); stroke(x,y,kx,ky,wide,p[LOW]);
    stroke(x,y-2,kx,ky-2,wide-3,lit);
    stroke(kx,ky,fx,fy,wide-2,p[BODY_INK]); stroke(kx,ky,fx,fy,wide-3,p[LOW]);
    stroke(kx,ky-1,fx,fy-1,wide-5,lit);
    brush(kx,ky,wide-2,p[MID]); brush(kx-1,ky-2,wide-5,lit);
    rect(kx-3,ky-4,4,1,p[LIGHT]); line(kx-1,ky+2,kx+3,ky+1,p[MID]);
    line((kx+fx)/2-2,(ky+fy)/2-1,fx-2,fy-4,far?p[SKIN]:p[LIGHT]);
    line(fx-1,fy-2,fx+2,fy-3,p[MID]); stroke(fx,fy,fx-7,fy+2,6,p[LOW]);
    rect(fx-8,fy+1,6,2,lit); plot(fx-8,fy+1,p[LIGHT]);
}
/* A shared neck origin keeps all three camera scales on the same model.
   Scale is measured in half-pixels. A row shift lets the rib cage turn
   against the lap while the jaw travels with the neck. */
static void portrait_cel(int cx,int y,int dir,int size,int pivot,
                         const char *const *rows,int count,int lean,int bottom,
                         const Color *p,int blink) {
    for(int j=0;j<count;++j) {
        int yy=y+j*size/2, end=y+(j+1)*size/2;
        if(yy>=bottom)break;
        if(end>bottom)end=bottom;
        int center=cx+lean*(count-1-j)/(count-1);
        const char *row=rows[j];
        for(int i=0;row[i];) {
            int start=i;
            char c=row[i++];
            while(row[i]==c)++i;
            if(c==' ')continue;
            int left=start*size/2,right=i*size/2;
            int offset=pivot*size/2;
            int x=dir>0?center+left-offset:center+offset-right;
            Color color=c=='t'?DEEP:c=='v'?TEAL:c=='f'?MILK:p[ink_index(c)];
            if(blink && ((j==13 && start>=11 && start<=14) ||
                         (j==12 && start>=20)))color=p[MID];
            rect(x,yy,right-left,end-yy,color);
        }
    }
}

static void portrait_torso(int cx,int neck_y,int dir,int size,int lean,int bottom,
                           int guest,int back,int tick) {
    const Color *p=guest?lover_colors:man_colors;
    const char *const *body=back?mandex_back:guest?bather_chest:mandex_chest;
    const char *const *head=back?mandex_nape:guest?bather_profile:mandex_profile;
    portrait_cel(cx,neck_y,dir,size,34,body,50,lean,bottom,p,0);
    portrait_cel(cx+lean,neck_y-23*size/2,dir,size,13,head,29,0,bottom,p,
                 guest && tick%61<5);
}

/* The upper arms are painted into the torso. Taper their moving forearms
   from elbow to wrist along the same integer line used by the main cels. */
static void tapered_arm_segment(int x,int y,int tx,int ty,int thick,int thin,Color color) {
    int dx=gh_phys_abs(tx-x),dy=-gh_phys_abs(ty-y);
    int sx=x<tx?1:-1,sy=y<ty?1:-1,error=dx+dy;
    int steps=dx>-dy?dx:-dy,delta=thick-thin,carry=steps/2;
    for(;;) {
        brush(x,y,thick,color);
        if(x==tx && y==ty)return;
        int twice=2*error;
        if(twice>=dy){error+=dy;x+=sx;}
        if(twice<=dx){error+=dx;y+=sy;}
        carry+=delta;
        while(carry>=steps && thick>thin){--thick;carry-=steps;}
    }
}

/* Fingers seen from the side on the end of an open, slightly cupped palm. */
static const char *const portrait_palm[]={
    "         ls", "     l  slm", "     slsslm", "   mssllsm",
    " mmsslllss", "msssssmmmd", " mmmmd", "  dd"
};
static void portrait_forearm(int ex,int ey,int wx,int wy,int width,int dir,
                             const Color *p) {
    int wrist=width*2/3;
    tapered_arm_segment(ex,ey,wx,wy,width,wrist,INK);
    tapered_arm_segment(ex,ey,wx,wy,width-2,wrist-2,p[MID]);
    tapered_arm_segment(ex,ey-1,wx,wy-1,width-3,wrist-3,p[SKIN]);
    int size=width>=15?3:width>=10?2:1;
    portrait_cel(wx,wy-5*size/2,dir,size,1,portrait_palm,8,0,GH_HEIGHT,p,0);
}
static void close_backdrop(int view,int tick) {
    static const Color tile[]={C(0x765664),C(0x805d69),C(0x855f68),C(0x795865)};
    rect(0,0,256,192,C(0x544653));
    int shift=view==0?0:view==1?17:28;
    for(int j=0;j<8;++j) for(int i=-1;i<9;++i) {
        int x=i*37+(j&1)*18-shift,y=j*21-5;
        Color c=tile[((unsigned)(i+2+j*3))%4];
        rect(x+1,y+1,36,20,c); rect(x+2,y+1,34,1,C(0x96707a));
    }
    rect(0,44,256,8,SHADOW_TEAL); rect(0,44,256,2,JADE); rect(0,51,256,1,BRASS);
    for(int x=-shift;x<256;x+=13) {
        line(x,47,x+2,49,JADE); line(x+2,49,x+4,47,JADE); plot(x+2,46,GOLD);
    }
    int mirror=view==0?202:view==1?44:216;
    rect(mirror-25,18,51,71,WOOD); rect(mirror-28,22,57,63,WOOD);
    rect(mirror-24,20,49,67,BRASS); rect(mirror-26,24,53,59,BRASS);
    rect(mirror-22,23,45,61,TEAL); rect(mirror-24,27,49,53,TEAL);
    line(mirror-16,53,mirror+5,32,JADE); line(mirror-16,60,mirror+12,32,JADE);
    line(mirror-9,61,mirror+14,38,JADE); rect(mirror-17,85,35,2,GOLD);
    int lamp=view==1?213:27;
    sconce(lamp,64,tick); rect(lamp-5,78,11,2,WOOD);
    rect(0,126,256,40,SHADOW_TEAL); rect(0,125,256,2,JADE);
    for(int x=-shift;x<256;x+=23) { rect(x,129,1,33,TEAL); rect(x+3,130,8,1,TEAL); }
    rect(0,164,256,28,C(0x725866)); rect(0,164,256,2,PEACH);
    /* The asymmetric rolled arm changes side in the reverse angle. */
    int left=view==1?38:54, right=view==2?227:211;
    rect(left+3,137,right-left-6,14,WINE); rect(left,141,right-left,8,WINE);
    rect(left+4,137,right-left-8,2,RED); rect(left+2,147,right-left-4,2,ROSE);
    rect(left,150,right-left,4,WOOD); rect(left+1,150,right-left-2,1,BRASS);
    for(int x=left+6;x<right-4;x+=10) plot(x,152,GOLD);
    for(int side=0;side<2;++side) {
        int leg=side?right-8:left+5;
        rect(leg,154,5,8,WOOD); rect(leg+1,159,3,6,BRASS); rect(leg-1,165,7,2,INK);
    }
    int arm=view==1?left:right;
    rect(arm-4,126,6,20,WOOD); rect(arm-3,126,2,17,BRASS);
    rect(arm-7,124,12,5,WINE); rect(arm-5,123,9,2,RED);
}
/* Offset the rocking motion of the shoulders and hands from the change of
   weight at the seat. Short and long musical phrases share the same path. */
typedef struct { int travel, rise, shoulders, hand; } CloseBeat;
static CloseBeat close_beat(int t) {
    static const int lengths[]={39,31,45,37};
    int beat=0,local=t;
    while(beat<3 && local>=lengths[beat]) local-=lengths[beat++];
    int n=lengths[beat], quarter=local*4/n, part=local*4-quarter*n;
    static const int sideways[]={-4,1,5,1,-4}, up[]={0,5,2,-1,0};
    CloseBeat b;
    b.travel=ease(sideways[quarter],sideways[quarter+1],part,n);
    b.rise=ease(up[quarter],up[quarter+1],part,n);
    b.shoulders=swell(local+n/3,n,5)-2;
    b.hand=swell(local+n/5,n,6);
    return b;
}
typedef struct { int left, right, top_left, top_right; } TowelGrip;

static TowelGrip front_towel_grip(const CloseBeat *b) {
    int hip=131-b->rise;
    return (TowelGrip){96+b->travel,157-b->travel/3,
                       hip-2+b->hand/3,131+b->rise/3};
}

static void close_guest(int gx,int py,const CloseBeat *b,int tick) {
    const Color *p=lover_colors;
    int lean=-b->shoulders,neck=py-48+b->rise/3;
    close_leg(gx+5,py-1,gx+18,py+7,gx+22,162,14,p,1);
    close_leg(gx-4,py,gx-18,py+8,gx-20,162,15,p,0);
    portrait_torso(gx,neck,-1,2,lean,py+1,1,0,tick);
    /* His ordinary teal wrap bunches across the hips onto the near thigh. */
    stroke(gx-12,py-2,gx+12,py-1,10,SHADOW_TEAL);
    stroke(gx-12,py-4,gx+12,py-3,6,TEAL);
    line(gx-13,py-6,gx+10,py-5,JADE);
    line(gx-10,py-2,gx-3,py,JADE);
}

static void front_shot(const GhState *s,int tick,const CloseBeat *b) {
    const Color *p=man_colors;
    int hx=114+b->travel,hip=131-b->rise,neck=hip-45;
    int guest=157-b->travel/3,guest_neck=84+b->rise/3;
    int covered_duet=s->bench_ticks<=GH_BENCH_STEAM;
    TowelGrip g=front_towel_grip(b);
    close_guest(guest,132,b,tick);
    portrait_forearm(guest+27,guest_neck+37,
                     covered_duet?g.right+3:guest+8,covered_duet?g.top_right:128,
                     7,-1,lover_colors);
    close_leg(hx+9,hip,hx+24-b->rise,hip+6,136,161,15,p,1);
    close_leg(hx-8,hip,hx-21-b->rise,hip+7,88,159,17,p,0);
    portrait_torso(hx,neck,1,2,b->shoulders,hip+2,0,0,tick);
    stroke(hx-12,hip-1,hx+11,hip+2,11,s->bath_bare?p[LOW]:STONE);
    stroke(hx-13,hip-2,hx+11,hip+1,8,s->bath_bare?p[MID]:CREAM);
    stroke(hx-14,hip,hx-22,hip+7,12,p[SKIN]);
    if(!s->bath_bare)line(hx-12,hip,hx+12,hip+3,TEAL);
    portrait_forearm(hx-27,neck+37,covered_duet?g.left-3:hx-17,
                     covered_duet?g.top_left:hip-8-b->hand,8,1,p);
    portrait_forearm(hx+26,neck+37,hx+9,hip-11-b->hand/2,7,-1,p);
}

/* The two top corners stay in the hands. The lower edge takes longer
   to catch up, so the weight of the wet towel reads through the lift. */
static TowelGrip towel_grip(int hx,int hip,int settle,int bare) {
    int steam=settle-(GH_BENCH_ROCK-GH_BENCH_STEAM-120);
    /* For the bare visit, let the two visible palms follow the original
       outward gesture for 26 ticks, then carry the towel from those anchors. */
    int open=bare?ease(0,4,settle,26)+ease(0,12,steam,17)
                 :ease(0,10,settle,25)+ease(0,6,steam,17);
    int y=hip-4+swell(settle,27,1);
    return (TowelGrip){hx-10-open,hx+10+open,
        y-ease(0,13,steam,16),y+1-ease(0,15,steam-2,17)};
}
/* Follow the outward hand beat down the silhouette. The waist stays
   anchored while the lower rows settle a few ticks later. Positive and
   negative pulses finish at zero, recovering the authored pose exactly. */
static void seated_hips(int hx,int hip,int settle) {
    for(int j=0;j<8;++j) {
        int t=settle-gh_phys_abs(j-2);
        int follow=ease(0,7,t,26)-ease(0,7,t-6,26);
        int recoil=ease(0,3,t-8,26)-ease(0,3,t-14,26);
        int half=16+gh_phys_clamp(follow-recoil,-1,2);
        const char *row=hip_cel[j];
        for(int i=0;row[i];) {
            int start=i;
            char c=row[i++];
            while(row[i]==c)++i;
            if(c==' ')continue;
            int left=(start*half+4)/8,right=(i*half+4)/8;
            rect(hx-half+left,hip-8+2*j,right-left,2,man_colors[ink_index(c)]);
        }
    }
}
static void rear_shot(const GhState *s,int tick,const CloseBeat *b,int settle) {
    int hip=130-b->rise,hx=136-b->travel,chest=hx-b->shoulders;
    const Color *p=man_colors;
    int guest=settle<0?109:(s->bath_bare?hx-18:118);
    close_guest(guest,132,b,tick);
    if(settle>=0) {
        /* The outer elbows sit just beyond Mandex. Both upper arms are on
           the far side of his torso, with only hands and forearms in front. */
        stroke(guest-14,106,hx-25,129,9,lover_colors[LOW]);
        stroke(guest-14,105,hx-25,128,6,lover_colors[SKIN]);
        stroke(guest+17,106,hx+22,125,9,lover_colors[LOW]);
        stroke(guest+17,105,hx+22,124,6,lover_colors[SKIN]);
    }
    close_leg(hx-7,hip,hx-23+b->rise,hip+9,113,162,15,p,1);
    close_leg(hx+8,hip,hx+22+b->rise,hip+7,157,161,16,p,0);
    portrait_torso(hx,hip-45,1,2,-b->shoulders,hip+2,0,1,tick);
    if(s->bath_bare && settle>=0 && settle<46)seated_hips(hx,hip,settle);
    else close_cel(hx-16,hip-8,hip_cel,8,2,0,0,p);
    if(!s->bath_bare) {
        /* Seen from behind, the lap towel takes the shape of the seated
           weight. Keep its upper edge at the waist as the base flattens. */
        int press=ease(0,8,settle,24);
        int rows=13-press/3,fold=swell(tick+4,45,4);
        for(int row=0;row<rows;++row) {
            int arch=4*row*(rows-1-row);
            int fullness=(4+press)*arch/((rows-1)*(rows-1));
            int width=13+fullness;
            int x=hx-width,y=hip-7+row+press/3;
            rect(x,y,2*width+1,1,row<2?MILK:row>=rows-2?TEAL:CREAM);
            if(row>=2 && row<rows-2) {
                rect(hx+6+fold-row/3,y,3,1,PEACH);
                plot(x+3+row/3,y,PEACH);
            }
        }
    }
    portrait_forearm(hx+26,hip-8,chest+23,hip-18-b->hand,8,-1,p);
    portrait_forearm(hx-27,hip-8,hx-13,hip-12,7,1,p);
    if(settle<0) {
        portrait_forearm(guest-26,122,guest-13,124,7,1,lover_colors);
    } else {
        /* He guides the final turn with a hand on either outer hip. Present
           both palms in front, then pick up the towel by its two corners. */
        TowelGrip g=towel_grip(hx,hip,settle,s->bath_bare);
        if(s->bath_bare) {
            joint(hx-28,128,g.left-4,g.top_left,8,lover_colors[LOW],lover_colors[SKIN]);
            joint(hx+19,124,g.right-2,g.top_right,8,lover_colors[LOW],lover_colors[SKIN]);
            line(hx-24,126,g.left-1,g.top_left-2,lover_colors[LIGHT]);
            line(hx+23,122,g.right+1,g.top_right-2,lover_colors[LIGHT]);
        } else {
            joint(hx-25,128,g.left,g.top_left,8,lover_colors[LOW],lover_colors[SKIN]);
            joint(hx+22,124,g.right,g.top_right,8,lover_colors[LOW],lover_colors[SKIN]);
        }
        close_hand(g.left,g.top_left,1,0,lover_colors);
        close_hand(g.right,g.top_right,-1,0,lover_colors);
    }
}
static void shoulder_shot(int tick,const CloseBeat *b) {
    /* The lens is just behind Mandex. His near shoulder exits the bottom
       of frame and the bather looks back across the same line of sight. */
    int gx=166-b->travel/2,ny=86-b->rise/2;
    portrait_forearm(gx+54,ny+74,gx+30,ny+77-b->hand,14,-1,lover_colors);
    portrait_forearm(gx-52,ny+74,gx-40,ny+63-b->hand,14,1,lover_colors);
    portrait_torso(gx,ny,-1,4,-b->shoulders,GH_HEIGHT,1,0,tick);
    int cx=56+b->travel,cy=107+b->rise;
    portrait_torso(cx,cy,1,6,b->shoulders,GH_HEIGHT,0,1,tick);
}
static void small_turn_cel(int x,int y,const char *const *rows,int h,int w,const Color *p) {
    for(int j=0;j<h;++j) {
        if(j%4==3) continue;
        int yy=y+j-j/4;
        for(int i=0;i<w && rows[j][i];++i) {
            if(i%4==3 || rows[j][i]==' ') continue;
            plot(x+i-i/4,yy,p[ink_index(rows[j][i])]);
        }
    }
}
static void approach_turn(int x,int hip,int tilt) {
    small_turn_cel(x-9+tilt,hip-17,chest_close,19,24,man_colors);
    small_turn_cel(x-9+tilt,hip-28,front_face,17,21,man_colors);
}
static void close_towel(TowelGrip g,int tick,Color left_thumb,Color right_thumb) {
    int span=g.right-g.left;
    int drop=4+ease(7,0,tick-5,14);
    for(int i=0;i<=span;++i) {
        /* Parabolic drape is zero at each hand and deepest at the centre. */
        int curve=4*i*(span-i), sag=drop*curve/(span*span);
        int fold=swell(i+tick/3,14,4);
        int top=g.top_left+(g.top_right-g.top_left)*i/span+sag;
        int hem=top+5+ease(0,5,tick,12)+fold;
        rect(g.left+i,top,1,hem-top+1,fold>1?CREAM:PEACH);
        plot(g.left+i,top,MILK); plot(g.left+i,hem-2,fold>1?JADE:TEAL);
        if(i%5==0) rect(g.left+i,hem,1,2,CREAM);
    }
    /* Keep the thumbs on the near side of the cloth at each pin. */
    line(g.left,g.top_left,g.left+3,g.top_left+1,left_thumb);
    line(g.right,g.top_right,g.right-3,g.top_right+1,right_thumb);
}
static void close_dance(const GhState *s) {
    int tick=GH_BENCH_ROCK-s->bench_ticks;
    int steam=tick-(GH_BENCH_ROCK-GH_BENCH_STEAM);
    int settle=tick-120;
    int view=tick<44?0:tick<86?1:tick<120?2:1;
    CloseBeat beat=close_beat(steam<0?tick:151);
    if(settle>=0) {
        int sway=swell(settle,45,8);
        beat.travel=sway-4; beat.rise=swell(settle+10,45,3);
        beat.shoulders=2-swell(settle+5,45,4); beat.hand=swell(settle+5,45,5);
    }
    close_backdrop(view,tick);
    if(view==0) front_shot(s,tick,&beat);
    else if(view==1) rear_shot(s,tick,&beat,settle);
    else shoulder_shot(tick,&beat);
    if(steam>=0) {
        TowelGrip grip=towel_grip(136-beat.travel,130-beat.rise,settle,s->bath_bare);
        close_towel(grip,steam,lover_colors[LIGHT],lover_colors[LIGHT]);
        int center=(grip.left+grip.right)/2;
        drifting_steam(center-14,steam); drifting_steam(center+14,steam-3);
    }
}
