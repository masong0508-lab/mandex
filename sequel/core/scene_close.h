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
#include "conversation.h"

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
/* Shade a tapered limb on the same warm ramp as the painted torso. The
   rounded ends overlap at the joint without a second outline at the knee. */
static Color skin_mix(Color a,Color b,int t) {
    int r=((a&31)*(16-t)+(b&31)*t+8)>>4;
    int g=(((a>>5)&31)*(16-t)+((b>>5)&31)*t+8)>>4;
    int blue=(((a>>10)&31)*(16-t)+((b>>10)&31)*t+8)>>4;
    return (Color)(0x8000|r|(g<<5)|(blue<<10));
}
static void skin_segment(int x,int y,int ex,int ey,int r0,int r1,const Color *ramp) {
    int vx=ex-x,vy=ey-y,length=vx*vx+vy*vy,margin=r0>r1?r0:r1;
    int left=(x<ex?x:ex)-margin,right=(x>ex?x:ex)+margin;
    int top=(y<ey?y:ey)-margin,bottom=(y>ey?y:ey)+margin;
    for(int py=top;py<=bottom;++py)for(int px=left;px<=right;++px) {
        int along=(px-x)*vx+(py-y)*vy;
        int t=along<=0 || !length?0:along>=length?32:32*along/length;
        int dx=(px-x)*32-vx*t,dy=(py-y)*32-vy*t,r=r0*(32-t)+r1*t;
        int distance=dx*dx+dy*dy;
        if(distance>r*r)continue;
        int light=10-5*(dx+dy)/r-5*distance/(r*r);
        if(light<0)light=0;
        if(light>16)light=16;
        plot(px,py,ramp[light]);
    }
}
static void close_leg(int x,int y,int kx,int ky,int fx,int fy,int wide,
                      const Color *p,int far) {
    Color ramp[17];
    for(int i=0;i<=16;++i)
        ramp[i]=skin_mix(p[LOW],far?p[SKIN]:skin_mix(p[SKIN],p[LIGHT],6),i);
    int calf_x=(2*kx+fx)/3,calf_y=(2*ky+fy)/3;
    skin_segment(x,y,kx,ky,wide/2+1,wide/2-1,ramp);
    skin_segment(kx,ky,calf_x,calf_y,wide/2-1,wide/2-2,ramp);
    skin_segment(calf_x,calf_y,fx,fy,wide/2-2,3,ramp);
    skin_segment(fx,fy,fx-7,fy+2,3,2,ramp);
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

/* The same painted models at half size. The knees and feet keep their
   stage anchors as the rib cage turns. At the towel hook only Mandex's
   clothing changes. The fabric is teal throughout this set of cels. */
static const Color dance_skin[]={
    C(0x422d32),C(0x422d32),C(0x8b5039),C(0xaf6847),C(0xca8055),
    C(0xecaa70),C(0xb97256),C(0xf3ba82),C(0x815353),C(0x944f49)
};
static const Color guest_skin[]={
    C(0x493237),C(0x524449),C(0x854c36),C(0xa05d40),C(0xba754e),
    C(0xe1aa84),C(0xb77352),C(0xf3bf89),C(0xb3a4a1),C(0x944f49)
};

static void seated_paint(int model,int x,int hip,int flip,const CloseBeat *b,int tick,
                         int bare,int hand_only) {
    int guest=model==PORTRAIT_GUEST;
    int top=hip-67, sway=guest?-b->shoulders:b->shoulders;
    for(int sy=hand_only?134:0;sy<170;sy+=2) {
        int y=top+sy/2;
        int shear=sway*(140-sy)/140;
        int first=hand_only?(guest?65:128):0,last=hand_only?(guest?110:157):160;
        for(int sx=first;sx<last;sx+=2) {
            int forearm=guest && sx<57 && sy>74 && sy<130;
            int lift=forearm?b->hand*(57-sx)/80:0;
            unsigned char ink=(unsigned char)portrait_sample(model,sx,sy,
                guest && tick%65<4?2:0);
            if(ink<='@')continue;
            Color c=portrait_palette[model][ink-'@'];
            int cloth=sy>108 && (c&31)<((c>>5)&31);
            if(cloth && (bare || hand_only))continue;
            if(bare && model!=PORTRAIT_GUEST && sy>=120) {
                const unsigned char *hem=mandex_wrap[model==PORTRAIT_BACK][(sy-120)/2];
                if(sx>=hem[0] && sx<=hem[1])continue;
            }
            /* Bare lower back ends against the separately animated seated
               silhouette. Only the outside arms extend past the seat line. */
            if(sy>=140 && !hand_only && sx>30 && sx<125)continue;
            int dx=flip?(80-sx)/2:(sx-80)/2;
            plot(x+dx+shear,y-lift,c);
        }
    }
}
static TowelGrip front_towel_grip(const CloseBeat *b) {
    return (TowelGrip){94+b->travel,174-b->travel/3,131-b->rise,132};
}
static void close_guest(int gx,int py,const CloseBeat *b,int tick,int facing) {
    const Color *p=guest_skin;
    close_leg(gx+5,py-1,gx+18,py+7,gx+22,162,14,p,1);
    close_leg(gx-4,py,gx-18,py+8,gx-20,162,15,p,0);
    seated_paint(PORTRAIT_GUEST,gx,py,facing>0,b,tick,0,0);
}
static void front_shot(const GhState *s,int tick,const CloseBeat *b) {
    int hx=114+b->travel,hip=131-b->rise;
    close_guest(157-b->travel/3,132,b,tick,-1);
    close_leg(hx-6,hip+1,hx+24-b->rise,hip+8,136,161,15,dance_skin,1);
    seated_paint(PORTRAIT_MAN,hx,hip,0,b,tick,s->bath_bare,0);
    /* His near thigh crosses the frontal sightline as he finds his seat. */
    close_leg(hx+6,hip-1,hx-20-b->rise,hip+6,88,159,17,dance_skin,0);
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
/* Keep the seated outline connected to the lower back. Width changes
   with the supported weight, and the highest rows share the back lighting. */
static void seated_hips(int hx,int hip,int settle) {
    static const unsigned char half_width[]={14,15,16,17,17,18,18,18,18,18,18,17,17,16,15,13,10};
    Color ramp[17];
    for(int i=0;i<=16;++i)ramp[i]=skin_mix(C(0x74432f),C(0xd78b58),i);
    int weight=ease(0,2,settle,26);
    for(int j=0;j<17;++j) {
        int half=half_width[j]+weight*(j>2 && j<14);
        for(int i=-half;i<=half;++i) {
            int side=gh_phys_abs(i);
            if(j>=14 && side<(j-13)*2)continue;
            int plane=i+(i<0?11:-8);
            int light=14-(plane+2)*(plane+2)/28-(j-6)*(j-6)/20-(i+half)/12;
            if(side<3 && j>5)light-=(3-side)*(j-5)/7;
            if(light<0)light=0;
            if(light>16)light=16;
            int x=hx+i,y=hip-5+j;
            Color color=ramp[light];
            if(j<3 && (unsigned)x<GH_WIDTH && (unsigned)y<GH_HEIGHT) {
                Color back=surface[y*GH_WIDTH+x];
                if((back&31)>((back>>5)&31)+3)color=skin_mix(back,color,(j+1)*4);
            }
            plot(x,y,color);
        }
    }
}
static void rear_shot(const GhState *s,int tick,const CloseBeat *b,int settle) {
    int hip=130-b->rise,hx=136-b->travel;
    const Color *p=dance_skin;
    int guest=settle<0?109:(s->bath_bare?hx-18:118);
    close_guest(guest,132,b,tick,1);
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
    seated_paint(PORTRAIT_BACK,hx,hip,0,b,tick,s->bath_bare,0);
    if(s->bath_bare)seated_hips(hx,hip,settle<0?0:settle);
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
    if(settle>=0) {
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
static void shoulder_shot(const GhState *s,int tick,const CloseBeat *b) {
    int local=tick-86;
    conversation_actor(PORTRAIT_GUEST,89-b->travel/3,7,local,34,0);
    conversation_actor(PORTRAIT_BACK,-17+b->travel/2,s->bath_bare?58:45,local,34,0);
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
    if(left_thumb)line(g.left,g.top_left,g.left+3,g.top_left+1,left_thumb);
    if(right_thumb)line(g.right,g.top_right,g.right-3,g.top_right+1,right_thumb);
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
    else shoulder_shot(s,tick,&beat);
    if(steam>=0) {
        TowelGrip grip=towel_grip(136-beat.travel,130-beat.rise,settle,s->bath_bare);
        close_towel(grip,steam,lover_colors[LIGHT],lover_colors[LIGHT]);
        int center=(grip.left+grip.right)/2;
        drifting_steam(center-14,steam); drifting_steam(center+14,steam-3);
    }
}
