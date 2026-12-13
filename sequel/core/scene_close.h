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
#include "bench_twist.h"
#include "seated_cast.h"

/* Shade a tapered limb on the same warm ramp as the painted torso. The
   rounded ends overlap at the joint without a second outline at the knee. */
static Color skin_mix(Color a,Color b,int t) {
    int r=((a&31)*(16-t)+(b&31)*t+8)>>4;
    int g=(((a>>5)&31)*(16-t)+((b>>5)&31)*t+8)>>4;
    int blue=(((a>>10)&31)*(16-t)+((b>>10)&31)*t+8)>>4;
    return (Color)(0x8000|r|(g<<5)|(blue<<10));
}
#ifndef GH_REFERENCE_RASTER_CLIP
/* floor(UINT32_MAX / d) undershoots the exact Q32 reciprocal by at
   most one unit. One remainder check therefore recovers integer
   division exactly, even on a band boundary or a rounded end cap. */
static inline int shade_quotient(unsigned n,unsigned d,uint32_t reciprocal){
    unsigned q=(uint32_t)(((uint64_t)n*reciprocal)>>32);
    return (int)(q+(n-q*d>=d));
}
#endif
static void shade_segment(Color *pixels,int width,int height,
                          int x,int y,int ex,int ey,int r0,int r1,const Color *ramp) {
    int vx=ex-x,vy=ey-y,length=vx*vx+vy*vy,margin=r0>r1?r0:r1;
    int left=(x<ex?x:ex)-margin,right=(x>ex?x:ex)+margin;
    int top=(y<ey?y:ey)-margin,bottom=(y>ey?y:ey)+margin;
#ifndef GH_REFERENCE_RASTER_CLIP
    uint32_t along_inv=length?UINT32_MAX/(unsigned)length:0;
    /* Only 33 radius bands can occur along a limb. Reuse the two
       lighting denominators when the limb turns or translates. */
    enum { MAX_RAD=10*32 };
    static uint32_t inv_r[MAX_RAD+1],inv_rr[MAX_RAD+1];
    if(top<0)top=0;
    if(bottom>=height)bottom=height-1;
    if(left<0)left=0;
    if(right>=width)right=width-1;
#endif
    for(int py=top;py<=bottom;++py)for(int px=left;px<=right;++px) {
        int along=(px-x)*vx+(py-y)*vy;
#ifdef GH_REFERENCE_RASTER_CLIP
        int t=along<=0 || !length?0:along>=length?32:32*along/length;
#else
        int t=along<=0 || !length?0:along>=length?32:shade_quotient(32*along,length,along_inv);
#endif
        int dx=(px-x)*32-vx*t,dy=(py-y)*32-vy*t,r=r0*(32-t)+r1*t;
        int distance=dx*dx+dy*dy;
        if(distance>r*r)continue;
        int light;
#ifndef GH_REFERENCE_RASTER_CLIP
        if(r<=MAX_RAD){
            if(!inv_r[r]){
                inv_r[r]=UINT32_MAX/(unsigned)r;
                inv_rr[r]=UINT32_MAX/(unsigned)(r*r);
            }
            int slope=5*(dx+dy);
            int value=shade_quotient(gh_phys_abs(slope),r,inv_r[r]);
            light=10-(slope<0?-value:value)-shade_quotient(5*distance,r*r,inv_rr[r]);
        }else
#endif
        light=10-5*(dx+dy)/r-5*distance/(r*r);
        if(light<0)light=0;
        if(light>16)light=16;
        if((unsigned)px<(unsigned)width && (unsigned)py<(unsigned)height)
            pixels[py*width+px]=ramp[light];
    }
}
static void skin_segment(int x,int y,int ex,int ey,int r0,int r1,const Color *ramp) {
    shade_segment(surface,GH_WIDTH,GH_HEIGHT,x,y,ex,ey,r0,r1,ramp);
}
static const Color dance_skin[]={
    C(0x422d32),C(0x422d32),C(0x8b5039),C(0xaf6847),C(0xca8055),
    C(0xecaa70),C(0xb97256),C(0xf3ba82),C(0x815353),C(0x944f49)
};
static void close_leg(int x,int y,int kx,int ky,int fx,int fy,int wide,
                      const Color *p,int far) {
    Color ramp[17];
    for(int i=0;i<=16;++i)
        ramp[i]=skin_mix(p[LOW],far?p[SKIN]:skin_mix(p[SKIN],p[LIGHT],6),i);
    int calf_x=(2*kx+fx)/3,calf_y=(2*ky+fy)/3;
#ifdef GH_REFERENCE_RASTER_CLIP
    skin_segment(x,y,kx,ky,wide/2+1,wide/2-1,ramp);
#else
    /* Each thigh translates rigidly in this shot. Cache only the two
       fixed hip-to-knee vectors. Knees to feet still flex every frame. */
    enum { W=49,H=24 };
    static Color thigh[2][W*H];
    static unsigned char ready[2];
    int dx=far?30:-23,dy=far?4:5,ox=far?9:32;
    if(kx-x==dx && ky-y==dy && wide==(far?15:17) && p==dance_skin){
        if(!ready[far]){
            shade_segment(thigh[far],W,H,ox,9,ox+dx,9+dy,wide/2+1,wide/2-1,ramp);
            ready[far]=1;
        }
        for(int j=0;j<H;j++)for(int i=0;i<W;i++){
            Color ink=thigh[far][j*W+i];
            if(ink)plot(x-ox+i,y-9+j,ink);
        }
    }else skin_segment(x,y,kx,ky,wide/2+1,wide/2-1,ramp);
#endif
    skin_segment(kx,ky,calf_x,calf_y,wide/2-1,wide/2-2,ramp);
    skin_segment(calf_x,calf_y,fx,fy,wide/2-2,3,ramp);
    skin_segment(fx,fy,fx-7,fy+2,3,2,ramp);
}
static void close_set(int view) {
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
    rect(lamp-5,78,11,2,WOOD);
    rect(0,126,256,40,SHADOW_TEAL); rect(0,125,256,2,JADE);
    for(int x=-shift;x<256;x+=23) { rect(x,129,1,33,TEAL); rect(x+3,130,8,1,TEAL); }
    rect(0,164,256,28,C(0x725866)); rect(0,164,256,2,PEACH);
    /* The asymmetric rolled arm changes side in the reverse angle. */
    int left=view==1?38:54, right=view==2?227:211;
    /* The rear edge of the cushion recedes behind the actors. The front
       handrail and the forward dancer's bracing points stay on the near edge. */
    rect(left+5,121,right-left-10,18,WINE);rect(left+7,121,right-left-14,2,C(0xa66870));
    for(int row=0;row<14;++row) {
        int inset=5-row/4;
        rect(left+inset,124+row,right-left-2*inset,1,row<5?C(0x844a58):C(0x90515d));
    }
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
static void close_backdrop(int view,int tick) {
#if defined(GH_REFERENCE_SCENERY_BOUNDS) || defined(GH_REFERENCE_RASTER_CLIP)
    close_set(view);
#else
    if(!restore_set(SET_BENCH,view,GH_HEIGHT)){
        close_set(view);
        capture_set(GH_HEIGHT);
    }
#endif
    sconce(view==1?213:27,64,tick);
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
/* The crossed-leg entrance and the reverse twist use the same bare
   Mandex cels as the close-up. Only the lower back is needed in the twist. */
static void seated_mandex(int model,int x,int hip,const CloseBeat *beat) {
    int back=model==PORTRAIT_BACK;
    for(int sy=back?96:0;sy<170;sy+=2) {
        int shear=beat->shoulders*(140-sy)/140;
        for(int sx=back?40:0;sx<(back?120:160);sx+=2) {
            unsigned char ink=(unsigned char)portrait_art[model][sy][sx];
            if(ink<='@')continue;
            Color c=portrait_palette[model][ink-'@'];
            if(sy>108 && (c&31)<((c>>5)&31))continue;
            if(sy>=120) {
                const unsigned char *hem=mandex_wrap[back][(sy-120)/2];
                if(sx>=hem[0] && sx<=hem[1])continue;
            }
            if(sy>=140 && sx>30 && sx<125)continue;
            plot(x+(sx-80)/2+shear,hip-67+sy/2,c);
        }
    }
}
/* All of a seated figure shares one painting. The upper body leads each
   sway, the pelvis stays close to the cushion and the soles stay planted. */
typedef struct { int x,y; } SeatPoint;
static SeatPoint seat_shift(int model,int y,const CloseBeat *b) {
    int load=y<=57?32:y>=98?0:(98-y)*32/41;
    int lean=y<54?(54-y)*32/54:0;
    int travel=model==PORTRAIT_GUEST?-b->travel/3:b->travel;
    int shoulders=model==PORTRAIT_GUEST?-b->shoulders:b->shoulders;
    int rise=model==PORTRAIT_GUEST?b->rise/3:b->rise;
    return (SeatPoint){(travel*load+shoulders*lean)/32,-rise*load/32};
}
enum { SEAT_TOP=57, FRONT_MAN_X=68, FRONT_GUEST_X=130, REVERSE_GUEST_X=43 };
static SeatPoint seat_point(int model,int left,int flip,int x,int y,const CloseBeat *b) {
    SeatPoint shift=seat_shift(model,y,b);
    return (SeatPoint){left+(flip?SEAT_W-1-x:x)+shift.x,SEAT_TOP+y+shift.y};
}
static int seat_fingers(int model,int x,int y) {
    if(model==PORTRAIT_GUEST)return x>=47 && x<=58 && y>=51 && y<=58;
    return (x<13 && y>=60 && y<=66) || (x>=56 && x<=68 && y>=51 && y<=60);
}
static void contact_shadow(int x,int y,int radius,Color dark) {
    rect(x-radius+2,y-1,2*radius-3,1,dark);
    rect(x-radius,y,2*radius+1,1,dark);
}
static void seat_figure(int model,int left,int flip,int reaching,int fingers,const CloseBeat *b) {
    const Color *palette=portrait_palette[model];
    if(!fingers) {
        int far=model==PORTRAIT_GUEST?22:28,near=model==PORTRAIT_GUEST?51:63;
        contact_shadow(left+(flip?SEAT_W-1-far:far),162,7,C(0x493b46));
        contact_shadow(left+(flip?SEAT_W-1-near:near),162,7,C(0x493b46));
        contact_shadow(left+SEAT_W/2,SEAT_TOP+69,22,C(0x754451));
    }
    int y0=fingers?51:0,y1=fingers?67:SEAT_H;
    SeatPoint next_shift=seat_shift(model,y0,b);
    for(int y=y0;y<y1;++y) {
        SeatPoint shift=next_shift;
        next_shift=seat_shift(model,y+1,b);
        int top=SEAT_TOP+y+shift.y,next=SEAT_TOP+y+1+next_shift.y;
        if(next<=top)continue;
        int start=0,end=SEAT_W;
#ifndef GH_REFERENCE_RASTER_CLIP
        /* Only the moving hands need a second pass over the towel. The
           two hands share one scanline at y=60, so retain both there. */
        if(fingers){
            if(model==PORTRAIT_GUEST){
                if(y>58)continue;
                start=47;end=59;
            }else if(y<60){start=56;end=69;}
            else if(y>60)end=13;
        }
        /* Clip the reaching arm at the elbow once per row, before
           mirroring. Stretch rows still go through the clipped path. */
        if(reaching && y>=29 && y<=52){
            start=21+(y-41)/3;
            if(start>25)start=25;
        }
        /* Trim transparent margins once for each immutable cel row.
           Intersect with the live forearm and finger clips before mirroring. */
        static unsigned char lo[2][SEAT_H],hi[2][SEAT_H];
        if(!hi[model][y]){
            const char *row=seated_cast[model][y];
            int first=0,last=SEAT_W;
            while(first<last && row[first]<='@')first++;
            while(last>first && row[last-1]<='@')last--;
            lo[model][y]=first;hi[model][y]=last;
        }
        if(start<lo[model][y])start=lo[model][y];
        if(end>hi[model][y])end=hi[model][y];
        int dx=left+shift.x;
        if(!fingers && next==top+1 &&
           (unsigned)top<GH_HEIGHT && dx>=0 && dx<=GH_WIDTH-SEAT_W){
            Color *out=surface+top*GH_WIDTH+dx;
            const char *src=seated_cast[model][y];
            if(flip){
                for(int x=start;x<end;++x)
                    if(src[x]>'@')out[SEAT_W-1-x]=palette[src[x]-'@'];
            }else{
                for(int x=start;x<end;++x)
                    if(src[x]>'@')out[x]=palette[src[x]-'@'];
            }
            continue;
        }
#endif
        for(int x=start;x<end;++x) {
            unsigned char ink=(unsigned char)seated_cast[model][y][x];
            if(ink<='@')continue;
            /* The left upper arm ends at the elbow in the reaching pose.
               Its moving forearm attaches there on the same camera plane. */
            if(reaching && x<25 && y>=29 && y<=52 && x<21+(y-41)/3)continue;
            if(fingers && (!seat_fingers(model,x,y) ||
               (palette[ink-'@']&31)<=((palette[ink-'@']>>5)&31)+3))continue;
            int px=left+(flip?SEAT_W-1-x:x)+shift.x;
            for(int py=top;py<next;++py)plot(px,py,palette[ink-'@']);
        }
    }
}
static TowelGrip front_towel_grip(const CloseBeat *b) {
    SeatPoint a=seat_point(PORTRAIT_MAN,FRONT_MAN_X,0,8,63,b);
    SeatPoint z=seat_point(PORTRAIT_GUEST,FRONT_GUEST_X,0,54,56,b);
    return (TowelGrip){a.x,z.x,a.y,z.y};
}
static void front_shot(const GhState *s,const CloseBeat *b) {
    seat_figure(PORTRAIT_GUEST,FRONT_GUEST_X,0,0,0,b);
    if(!s->bath_bare || s->bench_ticks<=GH_BENCH_STEAM) {
        seat_figure(PORTRAIT_MAN,FRONT_MAN_X,0,0,0,b);
        return;
    }
    /* In the uncovered entrance Mandex has one thigh across his lap.
       Plant the legs on opposite sides of his own seat on this angle. */
    int hx=FRONT_MAN_X+36+b->travel,hip=125-b->rise;
    close_leg(hx-6,hip+1,hx+24,hip+5,FRONT_MAN_X+59,160,15,dance_skin,1);
    seated_mandex(PORTRAIT_MAN,hx,hip,b);
    close_leg(hx+6,hip-1,hx-17,hip+4,FRONT_MAN_X+22,159,17,dance_skin,0);
}

/* The two top corners stay in the hands. The lower edge takes longer
   to catch up, so the weight of the wet towel reads through the lift. */
static TowelGrip towel_grip(int hx,int hip,int settle,int bare) {
    int steam=settle-(GH_BENCH_ROCK-GH_BENCH_STEAM-120);
    /* The near wrist follows the first corner before both corners lift. */
    int open=bare?ease(0,4,settle,26)+ease(0,12,steam,17)
                 :ease(0,10,settle,25)+ease(0,6,steam,17);
    int y=hip-4+swell(settle,27,1);
    return (TowelGrip){hx-10-open,hx+10+open,
        y-ease(0,13,steam,16),y+1-ease(0,15,steam-2,17)};
}
/* Keep the seated outline connected to the lower back. Width changes
   with the supported weight, and the highest rows share the back lighting. */
static void seated_hips(int hx,int hip,int settle) {
    static const signed char edge[][2]={
        {-12,8},{-14,11},{-16,14},{-17,16},{-18,18},{-19,19},
        {-19,20},{-19,21},{-19,21},{-19,21},{-19,20},{-18,19},
        {-17,18},{-16,16},{-14,14},{-11,12},{-8,9}
    };
    Color ramp[17];
    for(int i=0;i<=16;++i)ramp[i]=skin_mix(C(0x77432f),C(0xd18b60),i);
    int load=ease(0,2,settle,26);
    for(int j=0;j<17;++j) {
        int weight=j>3 && j<14?load:0;
        for(int i=edge[j][0]-weight;i<=edge[j][1]+weight;++i) {
            int fold=2-j/4,plane=i<fold?i+10:i-9;
            int light=14-(plane+2)*(plane+2)/30-(j-6)*(j-6)/19-(i+19)/10;
            int middle=3-gh_phys_abs(i-fold);
            if(middle>0 && j>7)light-=middle*(j-7)/6;
            if(light<0)light=0;
            if(light>16)light=16;
            int x=hx+i,y=hip-7+j+(i+19)/13;
            Color color=ramp[light];
            if(j<4 && (unsigned)x<GH_WIDTH && (unsigned)y<GH_HEIGHT) {
                Color back=surface[y*GH_WIDTH+x];
                if((back&31)>((back>>5)&31)+3)color=skin_mix(back,color,3+j*3);
            }
            plot(x,y,color);
        }
    }
}
/* The nearer surface of the raised thigh broadens below the knee. Its
   long highlight follows the quadriceps into the light on the painted knee. */
static void raised_thigh(int hx,int hip) {
    static const unsigned char width[]={3,7,10,11,12,12,12,11,10,9,8};
    Color ramp[17];
    for(int i=0;i<=16;++i)ramp[i]=skin_mix(C(0x854630),C(0xd88851),i);
    for(int y=0;y<40;++y) {
        int i=y/4,part=y%4;
        int span=(width[i]*(4-part)+width[i+1]*part)/4;
        int center=hx+38-(y*35+19)/39;
#ifndef GH_REFERENCE_RASTER_CLIP
        /* The knee profile translates as one piece. Cache its light
           bands, keeping the dither locked to the actual screen x. */
        static signed char bands[40][25];
        static unsigned char ready[40];
        if(!ready[y]){
            for(int dx=-span;dx<=span;++dx){
                int plane=(dx+span/3)*12/span;
                int light=14-plane*plane/22-(y>24?(y-24)/3:0);
                bands[y][12+dx]=(signed char)light;
            }
            ready[y]=1;
        }
        for(int dx=-span;dx<=span;++dx){
            int value=bands[y][12+dx]+(y%3==0 && (center+dx)%3==0);
#else
        for(int dx=-span;dx<=span;++dx) {
            int plane=(dx+span/3)*12/span;
            int value=14-plane*plane/22+(y%3==0 && (center+dx)%3==0);
            if(y>24)value-=(y-24)/3;
#endif
            if(value<0)value=0;
            plot(center+dx,hip-34+y,ramp[value]);
        }
    }
}
/* One hand braces against the seat and the opposite arm lies over the
   raised knee. Keep both support points steady as the spine changes angle. */
#ifndef GH_REFERENCE_RASTER_CLIP
/* The cutout used over the animated lower back depends only on the
   painted cel. Keep the contact blend live where the two layers meet. */
static const char *twist_row(int y,int limbs_only){
    if(!limbs_only)return twist_cel[y];
    static char cutout[TWIST_H][TWIST_W];
    static unsigned char ready[TWIST_H];
    if(!ready[y]){
        for(int x=0;x<TWIST_W;x++){
            char ink=twist_cel[y][x];
            if(ink<='@')continue;
            Color shade=twist_palette[ink-'@'];
            int upper=x<71 && (y<49 || y<72-x/4);
            if(y>=46 && x>=40 && (shade&31)<=((shade>>5)&31)+3)upper=0;
            if(upper || (twist_limb_mask[y][x/8] & (1u<<(x%8))))cutout[y][x]=ink;
        }
        ready[y]=1;
    }
    return cutout[y];
}
#endif

static void twist_figure(const CloseBeat *beat,int limbs_only,int settle) {
    int load=limbs_only?0:ease(0,4,settle,26);
#ifndef GH_REFERENCE_RASTER_CLIP
    int dx[17],dy[17],compression[TWIST_W]={0};
    for(int i=0;i<=16;i++){
        dx[i]=beat->travel*i/16;
        dy[i]=beat->rise*i/16;
    }
    if(load)for(int u=32;u<=88;u++)compression[u]=(u-60)*load/28;
#endif
    for(int v=0;v<109;++v) {
        int sy=v>85?85+(v-85)*4/3:v;
        int body=sy<81?16:sy<109?(109-sy)*16/29:0;
        int support=sy<59?16:sy<78?(78-sy)*16/20:0;
#ifndef GH_REFERENCE_RASTER_CLIP
        Color *out=surface+(59+v)*GH_WIDTH+87;
        /* Across the head and shoulders the whole row translates as
           one. Only the two 15-column transitions into the supports
           need interpolated weights further down the body. */
        int squeeze=load && sy>=57 && sy<=84;
        for(int u=0;u<TWIST_W;){
            int end,weight;
            if(body==support){end=TWIST_W;weight=body;}
            else if(u<20){end=20;weight=support;}
            else if(u>=98){end=TWIST_W;weight=support;}
            else if(u>=35 && u<83){end=83;weight=body;}
            else{
                int inside=u<58?u-19:98-u;
                weight=(support*(16-inside)+body*inside+8)/16;
                end=u+1;
            }
            int y=sy+dy[weight],shift=dx[weight];
            if((unsigned)y>=TWIST_H){u=end;continue;}
            const char *src=twist_row(y,limbs_only);
            int bend=limbs_only && y>=45 && y<65;
            if(!squeeze && !bend){
                int hi=end+shift>TWIST_W?TWIST_W-shift:end;
                if(u+shift<0)u=-shift;
                for(;u<hi;++u){
                    int ink=src[u+shift];
                    if(ink>'@')out[u]=twist_palette[ink-'@'];
                }
            }else for(;u<end;++u){
                int x=u+shift-(squeeze?compression[u]:0);
                if((unsigned)x>=TWIST_W || src[x]<='@')continue;
                Color shade=twist_palette[src[x]-'@'];
                if(bend && x>=70 && x<88){
                    Color under=out[u];
                    int blend=2*(x-70)+52-y;
                    if(blend<16 && (under&31)>((under>>5)&31)+4)
                        shade=skin_mix(under,shade,blend<1?1:blend);
                }
                out[u]=shade;
            }
            u=end;
        }
#else
        for(int u=0;u<TWIST_W;++u) {
            /* Fade torso motion into the braced palm and raised foot across
               the length of the limb. A single column boundary would tear
               the upper arm from the shoulder during a weight change. */
            int inside=u<58?u-19:98-u;
            if(inside<0)inside=0;
            if(inside>16)inside=16;
            int weight=(support*(16-inside)+body*inside+8)/16;
            int x=u+beat->travel*weight/16,y=sy+beat->rise*weight/16;
            if(load && sy>=57 && sy<=84 && u>=32 && u<=88)
                x-=(u-60)*load/28;
            if((unsigned)x>=TWIST_W || (unsigned)y>=TWIST_H)continue;
            unsigned char c=(unsigned char)twist_cel[y][x];
            if(c<='@')continue;
            Color shade=twist_palette[c-'@'];
            if(limbs_only) {
                /* The back and both shoulders share a continuous painting.
                   The lower back meets the animated seated silhouette. */
                int upper=x<71 && (y<49 || y<72-x/4);
                if(y>=46 && x>=40 && (shade&31)<=((shade>>5)&31)+3)upper=0;
                if(!upper && !(twist_limb_mask[y][x/8] & (1u<<(x%8))))continue;
                if(x>=70 && x<88 && y>=45 && y<65) {
                    Color under=surface[(59+v)*GH_WIDTH+87+u];
                    int blend=2*(x-70)+52-y;
                    if(blend<16 && (under&31)>((under>>5)&31)+4)
                        shade=skin_mix(under,shade,blend<1?1:blend);
                }
            }
            plot(87+u,59+v,shade);
        }
#endif
    }
}

static void bather_forearm(int ex,int ey,int wrist_x,int wrist_y) {
    skin_segment(ex,ey,wrist_x,wrist_y,4,2,bench_forearm_ramp);
    /* The wrist goes under the palm, with the bather's original knuckle
       shadows and curled fingertips visible across the end of the forearm. */
    for(int y=0;y<9;++y)for(int x=0;x<13;++x) {
        unsigned char c=(unsigned char)bench_palm[y][x];
        if(c>'@')plot(wrist_x+x-1,wrist_y+y-7,portrait_palette[PORTRAIT_GUEST][c-'@']);
    }
}
/* These two segments translate together without any joint rotation.
   Shade them once relative to the hip. Zero is transparent because
   every RGB555 paint color has its top bit set. */
static void folded_leg(int hx,int hip){
#ifndef GH_REFERENCE_RASTER_CLIP
    enum { W=48,H=26,X=13,Y=6 };
    static Color patch[W*H];
    static int ready;
    if(!ready){
#endif
        Color ramp[17];
        for(int i=0;i<=16;++i)ramp[i]=skin_mix(C(0x854630),C(0xda8a54),i);
#ifdef GH_REFERENCE_RASTER_CLIP
        skin_segment(hx-3,hip+4,hx+19,hip+5,10,9,ramp);
        skin_segment(hx+19,hip+5,hx+25,hip+10,9,7,ramp);
#else
        shade_segment(patch,W,H,X-3,Y+4,X+19,Y+5,10,9,ramp);
        shade_segment(patch,W,H,X+19,Y+5,X+25,Y+10,9,7,ramp);
        ready=1;
    }
    for(int y=0;y<H;y++)for(int x=0;x<W;x++)
        if(patch[y*W+x])plot(hx+x-X,hip+y-Y,patch[y*W+x]);
#endif
}
static void rear_shot(const GhState *s,const CloseBeat *beat,int settle) {
    int hx=136-beat->travel,hip=130-beat->rise;
    seat_figure(PORTRAIT_GUEST,REVERSE_GUEST_X,1,settle>=0,0,beat);
    TowelGrip grip=towel_grip(hx,hip,settle,s->bath_bare);
    SeatPoint elbow=seat_point(PORTRAIT_GUEST,REVERSE_GUEST_X,1,23,47,beat);
    if(s->bath_bare) {
        /* The original uncovered model keeps its own body art. The two
           thighs now leave its pelvis at separate angles in the twist. */
        raised_thigh(hx,hip);
        folded_leg(hx,hip);
        seated_mandex(PORTRAIT_BACK,hx,hip,beat);
    }
    twist_figure(beat,s->bath_bare,settle);
    if(s->bath_bare)seated_hips(hx,hip,settle<0?0:settle);
    if(settle>=0) {
        bather_forearm(elbow.x,elbow.y,grip.left-8,grip.top_left+2);
        /* The second arm goes behind the elevated thigh. Its fingertips
           reappear at the far towel corner as the fabric lifts above it. */
    }
}
static void shoulder_shot(const GhState *s,int tick,const CloseBeat *b) {
    int local=tick-86;
    int reach=swell(local,34,7);
    int lean=swell(local>4?local-4:0,34,11);
    conversation_actor(PORTRAIT_GUEST,89-b->travel/3-reach,7+reach/3,local,34,0);
    conversation_actor(PORTRAIT_BACK,-17+b->travel/2+lean,(s->bath_bare?58:45)-lean/3,local,34,0);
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
    if(view==0) front_shot(s,&beat);
    else if(view==1) rear_shot(s,&beat,settle);
    else shoulder_shot(s,tick,&beat);
    if(steam>=0) {
        TowelGrip grip=towel_grip(136-beat.travel,130-beat.rise,settle,s->bath_bare);
        close_towel(grip,steam,lover_colors[LIGHT],lover_colors[LIGHT]);
        int center=(grip.left+grip.right)/2;
        drifting_steam(center-14,steam); drifting_steam(center+14,steam-3);
    }
}
