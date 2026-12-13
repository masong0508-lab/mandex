#ifndef GH_WRECK_ART_H
#define GH_WRECK_ART_H
/* Shared RGB555 street furniture. All positions here are in screen pixels.
   The rails, damage targets and falling pieces use their simulation anchors. */
static void wreck_axle(int x,int y,int r,Color rim) {
    disk(x,y,r,INK);disk(x,y,r-1,rim);
    disk(x,y,r-3,DEEP);rect(x-1,y-1,3,3,BRASS);
    plot(x-1,y-1,MILK);plot(x-2,y-r+2,CREAM);
}

static void wreck_plate(int x,int y,int kind,int charge,int frame) {
    static const char *const verbs[]={"BLAST","FLING","DROP","SLING"};
    Color paint=kind==GH_FABLED?GOLD:AQUA;
    rect(x-17,y-7,35,14,INK);rect(x-19,y-4,39,8,INK);
    rect(x-16,y-6,33,1,paint);rect(x-17,y-5,1,9,TEAL);
    rect(x+16,y-5,1,9,TEAL);rect(x-15,y-4,31,7,SHADOW_TEAL);
    sign(x-(kind==GH_DROP?7:9),y-3,verbs[kind],MILK);
    for(int i=0;i<6;++i){
        Color c=charge>i*6?GOLD:!charge&&i==frame/9%6?paint:TEAL;
        rect(x-14+5*i,y+4,4,2,c);
    }
    for(int side=-1;side<=1;side+=2){
        int a=x+side*13;
        line(a-side,y-3,a+side,y-1,paint);
        line(a+side,y-1,a-side,y+1,paint);
    }
}

static void wreck_boiler(int x,int y,int frame,int charge) {
    /* The kettle feeds two upturned pipes. Steam rises faster under load. */
    int k=x-20;
    rect(k-2,y-9,39,8,INK);rect(k-2,y-8,38,4,BRASS);
    rect(k-1,y-8,37,1,CREAM);
    rect(k-7,y-32,15,31,INK);rect(k-9,y-27,19,22,INK);
    rect(k-6,y-31,13,29,TEAL);rect(k-8,y-26,17,20,TEAL);
    rect(k-5,y-30,8,25,JADE);rect(k-4,y-30,2,20,AQUA);
    for(int i=0;i<2;++i) {
        int ry=y-28+17*i;
        rect(k-9,ry,19,4,INK);rect(k-8,ry+1,17,2,BRASS);
        rect(k-6,ry+1,8,1,GOLD);plot(k+6,ry+1,MILK);
    }
    rect(k-4,y-36,9,5,INK);rect(k-3,y-35,7,4,BRASS);
    rect(k-5,y-37,11,2,GOLD);
    smoke(k-4,y-38,frame,CREAM);
    disk(k,y-18,7,INK);disk(k,y-18,6,GOLD);disk(k,y-18,5,MILK);
    rect(k+2,y-21,2,3,VERMILION);
    line(k,y-17,k-4+charge/4,y-22+gh_phys_abs(18-charge)/6,WINE);
    rect(k-1,y-18,2,2,INK);
    for(int i=0;i<2;++i){
        int a=x-9+i*24;
        rect(a-3,y-13,7,12,INK);rect(a-2,y-12,5,10,TEAL);
        rect(a-1,y-12,2,10,JADE);rect(a-5,y-15,11,5,INK);
        rect(a-4,y-14,9,3,BRASS);rect(a-4,y-14,9,1,CREAM);
        for(int j=0;j<3;++j){
            int rise=(frame/(charge?2:4)+j*7+i*9)%21;
            int px=a+rise/3,py=y-16-rise;
            disk(px,py,rise<12?2:1,rise<12?AQUA:JADE);
            plot(px,py-1,MILK);
        }
    }
}

static void wreck_spoon(int x,int y,int charge) {
    /* The bowl rests at the foot anchor as the counterweight winds up. */
    int a=x+17,b=y-10,tip=x+27,rise=y-26-charge/3;
    rect(a-7,y-10,15,10,INK);rect(a-5,y-9,11,8,TEAL);
    for(int i=-3;i<=3;++i) {
        Color c=i==-3||i==3?INK:i<0?LILAC:SLATE;
        line(a+i,b,tip+i,rise,c);
    }
    disk(tip,rise,7,INK);disk(tip,rise,6,WINE);
    disk(tip-1,rise-1,4,VERMILION);rect(tip-3,rise-4,3,2,CREAM);
    rect(tip-7,rise-1,15,3,BRASS);rect(tip-6,rise-1,12,1,GOLD);
    rect(x-14,y-7,22,7,INK);rect(x-17,y-11,28,9,INK);
    rect(x-18,y-14,30,6,INK);rect(x-18,y-14,30,2,MILK);
    rect(x-16,y-12,26,5,TEAL);rect(x-13,y-7,20,5,JADE);
    rect(x-10,y-4,15,2,TEAL);rect(x-17,y-12,28,1,AQUA);
    line(x-16,y-10,x-10,y-5,AQUA);line(x-15,y-10,x-9,y-5,CREAM);
    for(int i=0;i<4;++i)line(x+8,y-11+i,a,b+i, i==1?MILK:STONE);
    wreck_axle(a,b,7,GOLD);
}

static void wreck_hoist(int x,int frame,int charge){
    if(!sees(x-19,39))return;
    const int feet=GH_WRECK_LIFT;
    for(int side=-1;side<=1;side+=2){
        int a=x+side*15;
        line(a,22,a,feet,INK);line(a+1,22,a+1,feet,BRASS);
        line(a,feet-11,a-side*8,feet,BRASS);
        rect(a-3,19,8,5,INK);rect(a-2,20,6,2,GOLD);
        rect(a-2,24,5,5,TEAL);rect(a-1,24,2,4,AQUA);
        rect(a-1,feet-7,4,7,INK);rect(a,feet-6,2,6,GOLD);
    }
    rect(x-19,feet,39,6,INK);rect(x-18,feet,37,1,MILK);
    rect(x-18,feet+1,37,4,SHADOW_TEAL);
    for(int i=-17;i<=14;i+=5){
        line(x+i,feet+4,x+i+3,feet+1,GOLD);line(x+i+1,feet+4,x+i+4,feet+1,BRASS);
    }
    rect(x-5,feet+5,11,3,INK);rect(x-3,feet+6,7,1,charge?MILK:JADE);
    /* Lights chase the load downward as the platform travels. */
    for(int j=0;j<3;++j){
        int cy=feet+11+7*j;
        Color c=j==frame/6%3?MILK:JADE;
        line(x-4,cy,x,cy+3,c);line(x+4,cy,x,cy+3,c);
    }
}

static void wreck_sling(int x,int y,int frame,int charge) {
    /* Enamel inlaid forks, a bright elastic and a moving leather saddle. */
    int pull=x-5-charge/3, low=y-22+charge/6;
    rect(x-6,y-23,13,22,INK);rect(x-4,y-22,9,21,BRASS);
    rect(x-3,y-22,3,21,GOLD);
    for(int side=-1;side<=1;side+=2){
        int a=x+side*18,by=y-40;
        for(int i=-5;i<=5;++i){
            Color c=i==-5||i==5?INK:i==-3?MILK:i<0?GOLD:BRASS;
            line(x+i,y-17,a+i,by,c);
        }
        line(x,y-18,a,by,TEAL);
        rect(a-6,by-4,13,10,INK);rect(a-5,by-3,11,8,GOLD);
        rect(a-5,by-2,11,1,CREAM);rect(a-4,by,9,4,TEAL);
        rect(a-2,by-1,5,5,AQUA);rect(a-1,by,3,3,MILK);
        for(int i=0;i<4;++i)
            line(a,by+2+i,pull,low+i,i==0?INK:i==1?PINK:i==2?VERMILION:WINE);
        int age=(frame/3+(side+1)*6)%23;
        int sx=x+side*(24+age/4),sy=y-16-age;
        line(sx-1,sy,sx+1,sy,GOLD);line(sx,sy-2,sx,sy+2,GOLD);plot(sx,sy,MILK);
    }
    rect(pull-5,low-1,11,7,INK);rect(pull-4,low,9,5,WINE);
    rect(pull-4,low,9,1,PINK);plot(pull-3,low+2,GOLD);plot(pull+3,low+2,GOLD);
}

static inline void wreck_pad_art(int x,int y,int kind,int frame,int charge) {
    if(!sees(x-32,68))return;
    rect(x-23,y-3,47,6,INK);rect(x-21,y-2,43,4,TEAL);
    rect(x-19,y-2,39,1,kind==GH_FABLED?GOLD:AQUA);
    for(int i=-18;i<=18;i+=6)plot(x+i,y+1,CREAM);
    wreck_plate(x,y-52,kind,charge,frame);
}

static void wreck_launcher(int x,int y,int kind,int frame,int charge) {
    if(!sees(x-32,68))return;
    wreck_pad_art(x,y,kind,frame,charge);
    if(kind==GH_BLAST)wreck_boiler(x,y,frame,charge);
    else if(kind==GH_FLING)wreck_spoon(x,y,charge);
    else if(kind==GH_DROP)wreck_hoist(x,frame,charge);
    else wreck_sling(x,y,frame,charge);
}

static void wreck_exit(int x,int y,int open,int frame) {
    if(!sees(x-31,63))return;
    Color lit=open?AQUA:VERMILION,shade=open?TEAL:WINE;
    rect(x-27,y-66,55,66,INK);rect(x-20,y-54,41,54,DEEP);
    rect(x-30,y-68,61,6,INK);rect(x-28,y-67,57,2,BRASS);
    rect(x-26,y-67,27,1,CREAM);
    for(int side=-1;side<=1;side+=2){
        int a=x+side*24;
        rect(a-3,y-61,7,61,SLATE);rect(a-2,y-59,1,55,LILAC);
        rect(a-5,y-9,11,9,INK);rect(a-4,y-8,9,5,STONE);
        rect(a-4,y-8,9,1,LILAC);rect(a-4,y-60,9,6,INK);
        rect(a-3,y-59,7,4,shade);rect(a-2,y-59,5,2,lit);
        for(int k=0;k<3;++k){
            int b=y-18-k*12;
            rect(a-3,b,7,3,INK);rect(a-3,b,7,1,BRASS);plot(a-1,b+1,CREAM);
        }
        line(a,y-69,a-side*5,y-77,BRASS);
        line(a-side*10,y-69,a-side*5,y-77,BRASS);
    }
    rect(x-19,y-62,39,9,shade);
    sign(x-7,y-60,open?"NEXT":"LOCK",MILK);
    if(open){
        rect(x-17,y-48,35,48,SHADOW_TEAL);rect(x-14,y-46,29,46,TEAL);
        rect(x-11,y-42,23,42,SHADOW_TEAL);
        for(int i=0;i<3;++i){
            int a=x-13+9*i;
            Color c=frame/7%3==i?MILK:AQUA;
            for(int k=0;k<3;++k){
                line(a+k,y-34,a+k+6,y-26,c);
                line(a+k+6,y-26,a+k,y-18,c);
            }
        }
        for(int i=0;i<3;++i)rect(x-14-2*i,y-7+3*i,29+i*4,1,JADE);
    }else{
        for(int i=0;i<10;++i){
            int yy=y-50+i*5;
            rect(x-19,yy,39,4,SLATE);rect(x-19,yy,39,1,STONE);
            rect(x-16,yy,6,1,LILAC);
        }
        rect(x-20,y-31,41,10,INK);
        for(int a=-18;a<=12;a+=7){
            line(x+a,y-23,x+a+5,y-29,RUST);
            line(x+a+1,y-23,x+a+6,y-29,VERMILION);
        }
        disk(x,y-26,11,INK);disk(x,y-26,9,WINE);
        rect(x-4,y-32,9,6,CREAM);rect(x-2,y-30,5,4,WINE);
        rect(x-6,y-27,13,7,GOLD);rect(x-6,y-27,13,1,MILK);
        rect(x-1,y-25,3,2,INK);plot(x,y-23,INK);
    }
    rect(x-20,y-76,41,3,INK);rect(x-18,y-75,37,1,BRASS);
    rect(x-5,y-80,11,11,INK);rect(x-4,y-79,9,9,shade);
    disk(x,y-75,3,lit);rect(x-1,y-77,3,2,(frame/18&1)||open?MILK:lit);
}

/* Match the four material families of the movable cargo and debris. */
typedef struct {Color dark,mid,edge;} WreckPaint;
static const WreckPaint wreck_paint[]={
    {WOOD,C(0xb27750),C(0xffce81)}, {SLATE,C(0x8493a0),C(0xcbdde4)},
    {WINE,C(0xc86b4d),C(0xffac75)}, {TEAL,C(0x58bbcf),C(0xd3f6ee)}
};

/* The software ports light a tiny repeating normal field per material.
   Precompute left/right grazing light in RGB555 so moving the camera
   never means shading the whole screen. 4 * 2 * 8 * 16 * 2 = 2 KiB. */
static int wreck_height(int material,int x,int y){
    x&=15;y&=7;
    switch(material){
    case GH_MAT_BRICK:return y%4==3 || (x+(y&4))%8==7?0:4;
    case GH_MAT_WOOD:return x%8==7?0:2+((x*7+y/3+x*y/7)%3);
    case GH_MAT_METAL:return (x&3)==0?0:(x&3)==2?4:3;
    default:return (x+y)%8==0?1:3;
    }
}
static void wreck_relief(int l,int top,int w,int h,int material,int reverse){
    static Color lit[4][2][8][16];
    Color (*tile)[16]=lit[material][!!reverse];
    if(!tile[0][0]){
        Color paint=wreck_paint[material].mid;
        for(int v=0;v<8;v++)for(int u=0;u<16;u++){
            int nx=wreck_height(material,u-1,v)-wreck_height(material,u+1,v);
            int ny=wreck_height(material,u,v-1)-wreck_height(material,u,v+1);
            int light=((reverse?3:-3)*nx-4*ny)/4;
            unsigned pixel=0x8000u;
            for(int bit=0;bit<15;bit+=5){
                int c=((paint>>bit)&31)+light;
                pixel|=(unsigned)(c<0?0:c>31?31:c)<<bit;
            }
            tile[v][u]=(Color)pixel;
        }
    }
    int left=l<0?0:l,right=l+w>GH_WIDTH?GH_WIDTH:l+w;
    int end=top+h>GH_HEIGHT?GH_HEIGHT:top+h;
    for(int y=top<0?0:top;y<end;y++){
        const Color *row=tile[(y-top)&7];
        Color *dst=surface+GH_WIDTH*y;
        for(int x=left;x<right;x++)dst[x]=row[(x-l)&15];
    }
}

static void wreck_pier(const GhBlock *b,int x,int y,WreckPaint p,int frame) {
    int l=x-b->w/2,r=l+b->w-1,top=y-b->h/2,w=b->w,h=b->h;
    rect(l,top,w,h,INK);rect(l+1,top+1,w-2,h-2,p.dark);
    wreck_relief(l+1,top+1,w-5,h-2,b->material,(b->x>>7)&1);rect(l+1,top+1,1,h-2,p.edge);
    if(b->material==GH_MAT_BRICK){
        for(int i=4;i<h;i+=4){
            rect(l+1,top+i,w-3,1,p.dark);
            for(int j=(i&4)?4:8;j<w-3;j+=9)rect(l+j,top+i-3,1,3,p.dark);
        }
    }else if(b->material==GH_MAT_GLASS){
        for(int j=4;j<w-2;j+=6){
            line(l+j,top+2,l+j-2,top+5,p.edge);
            line(l+j,top+h-6,l+j-2,top+h-3,p.edge);
        }
    }else if(b->material==GH_MAT_WOOD){
        for(int j=5;j<w-3;j+=6)rect(l+j,top+1,1,h-2,p.dark);
        line(l+1,top+h-4,r-2,top+2,p.edge);
    }else{
        rect(l+3,top+1,w-7,h-3,p.dark);
        line(l+3,top+2,r-4,top+h-3,p.mid);line(l+3,top+h-3,r-4,top+2,p.mid);
    }
    for(int i=0;i<2;++i){
        int a=top+(i?h-3:0);
        rect(l-1,a,w+2,3,INK);rect(l,a+1,w,1,p.mid);
        plot(l+1,a+1,p.edge);plot(r-1,a+1,p.edge);
    }
    /* The only blocking pieces carry a brass target. Each pip is a hit. */
    disk(x,y,6,INK);disk(x,y,5,GOLD);disk(x,y,4,WINE);
    disk(x,y,2,(frame/21&1)?MILK:PEACH);plot(x,y,MILK);
    rect(x-2*b->hp,y+5,4*b->hp,3,INK);
    for(int j=0;j<b->hp;++j)rect(x-2*b->hp+4*j+1,y+6,2,1,CREAM);
}

static void wreck_room(const GhBlock *b,int x,int y,WreckPaint p,int style,
                       int theme,int frame) {
    int w=b->w,h=b->h,l=x-w/2,r=l+w-1,t=y-h/2;
    Color trim=work_trim[theme],shade=work_wall[theme];
    rect(l,t,w,h,INK);rect(l+1,t,w-2,h-1,shade);
    rect(l+1,t+2,w-2,h-4,p.dark);rect(l+2,t+2,w-6,h-4,p.mid);
    rect(l+1,t+2,1,h-4,p.edge);rect(r-2,t+2,1,h-4,p.mid);
    rect(l+3,t+2,w-7,h-4,INK);
    if(style>=6){
        /* Sash windows, shutters and lintels on actual destructible rooms. */
        rect(l+3,t+3,w-7,h-6,shade);rect(x-5,t+4,11,h-9,INK);
        rect(x-4,t+5,9,h-11,CREAM);rect(x,t+5,1,h-11,WOOD);
        rect(x-4,y,9,1,WOOD);rect(l+1,t+1,w-2,2,trim);
        rect(x-6,t+h-4,13,2,BRASS);
    }else if(style==0||style==1){
        int arches=style==1?2:1;
        int half=style==1?3:w/2-6;
        for(int i=0;i<arches;++i){
            int a=style==1?x-5+9*i:x-1;
            rect(a-half,t+6,half*2+1,h-10,shade);
            rect(a-half+1,t+4,half*2-1,h-8,GOLD);
            rect(a-half,t+7,half*2+1,h-11,BRASS);
            rect(a-half+1,t+6,half*2-1,h-12,PEACH);
            rect(a-half+1,t+6,half*2-1,3,CREAM);
            rect(a,t+4,1,h-7,DEEP);rect(a-half,y,half*2+1,1,DEEP);
        }
        rect(l+2,t+h-4,w-4,2,shade);rect(l+3,t+h-4,w-6,1,trim);
        if(style==0)rect(x-2,t+2,3,3,trim);
    }else if(style==2){
        /* Crossbraced crane cage and pinned hub. */
        for(int i=-1;i<=1;++i){
            line(l+3,t+2+i,r-4,t+h-3+i,i<0?trim:shade);
            line(l+3,t+h-3+i,r-4,t+2+i,i<0?p.edge:p.mid);
        }
        wreck_axle(x,y,5,BRASS);
    }else if(style==3){
        rect(l+4,t+3,w-9,h-6,shade);
        wreck_axle(x-1,y,7,trim);
        line(x-5,y,x+3,y,BRASS);line(x-1,y-4,x-1,y+4,BRASS);
        rect(x-2,y-1,3,3,CREAM);
        for(int i=-1;i<=1;i+=2){
            plot(x-1+i*7,t+4,p.edge);plot(x-1+i*7,t+h-5,p.edge);
        }
    }else if(style==4){
        rect(l+4,t+3,w-9,h-6,WINE);
        for(int i=5;i<w-5;i+=4){
            int height=4+((i+frame/6+b->x)%7);
            rect(l+i,t+h-4-height,2,height,VERMILION);
            rect(l+i,t+h-7,2,3,GOLD);
        }
        rect(l+3,t+5,w-7,1,INK);
        rect(l+2,t+h-3,w-5,2,BRASS);rect(l+3,t+h-3,9,1,GOLD);
    }else{
        rect(l+4,t+3,w-9,h-7,TEAL);
        rect(l+4,t+4,w-9,h/2-4,JADE);
        for(int j=5;j<w-5;j+=6){
            line(l+j+2,t+4,l+j,t+7,AQUA);
            rect(l+j-1,t+3,1,h-6,SHADOW_TEAL);
        }
        rect(l+4,y,w-9,1,SHADOW_TEAL);
        rect(l+3,t+h-4,w-7,1,trim);
    }
}

/* Walkable surfaces keep a continuous bright lip. District-specific roof
   ornaments sit behind the actor and leave the contact edge readable. */
static void wreck_slab(const GhBlock *b,int x,int y,WreckPaint p,int style,
                       int theme,int frame) {
    int l=x-b->w/2,w=b->w,t=y-3;
    Color trim=work_trim[theme],shade=work_wall[theme];
    if(b->kind==GH_CAP){
        if(style>=6){
            for(int j=0;j<9;++j){int d=2+j*(w/2-2)/8;rect(x-d,t-9+j,2*d+1,1,j%3?RUST:BRASS);}
            rect(l,t-1,w,1,CREAM);
        }else if(style==0||style==2){
            for(int i=-1;i<=1;++i){
                int a=x+i*10;
                rect(a-1,t-8,3,8,INK);rect(a,t-7,1,7,trim);
            }
            rect(l,t-8,w,2,INK);rect(l,t-8,w,1,style==0?trim:GOLD);
            if(style==2){
                rect(x-2,t-13,5,6,INK);rect(x-1,t-12,3,4,frame/18&1?PINK:RED);
            }
        }else if(style==1){
            for(int i=0;i<7;++i){
                int d=2+i*2;
                rect(x-d,t-7+i,2*d,1,i==6?INK:i%3==0?trim:shade);
            }
            rect(x-1,t-10,2,4,BRASS);plot(x-1,t-10,MILK);
        }else if(style==3){
            rect(l+1,t-5,w-2,5,INK);rect(l+3,t-7,w-6,6,INK);
            rect(l+3,t-4,w-6,4,shade);rect(l+4,t-6,w-8,2,trim);
            rect(x-3,t-8,6,8,INK);rect(x-2,t-7,4,7,BRASS);rect(x-1,t-7,1,7,GOLD);
        }else if(style==4){
            int h=9+(b->x&4);
            rect(x-6,t-h,12,h,INK);rect(x-5,t-h+2,10,h-2,RUST);
            rect(x-4,t-h+2,3,h-2,PEACH);
            rect(x-7,t-h-1,14,4,INK);rect(x-6,t-h,12,1,BRASS);
            smoke(x-4,t-h-2,frame,STONE);
        }else{
            for(int i=0;i<9;++i){
                static const uint8_t widths[]={2,4,5,6,7,8,8,9,9};
                int d=widths[i];
                rect(x-d,t-9+i,2*d,1,INK);
                rect(x-d+1,t-9+i,2*d-2,1,i<5?JADE:TEAL);
            }
            rect(x-1,t-9,2,9,SHADOW_TEAL);rect(x-5,t-5,2,2,AQUA);
        }
    }
    rect(l,t,w,6,INK);rect(l+1,t+1,w-2,3,p.dark);
    rect(l,t,w,1,MILK);rect(l+1,t+1,w-2,1,p.edge);
    wreck_relief(l+3,t+2,w-6,2,b->material,(b->x>>7)&1);plot(l+1,t+3,trim);plot(l+w-2,t+3,trim);
}

/* Integer scanlines follow the physical tilt. A second span at a step in
   the horizontal shear closes the seam between adjacent diagonal lines. */
static void wreck_falling(const GhBlock *b,int x,int y,WreckPaint p) {
    int turn=b->tilt,cosine=32-turn*turn/12;
    int w=(b->w*cosine+32)/64,h=(b->h*cosine+32)/64,slant=b->w*turn/28;
    int end=h*turn/14,prev=end;
    for(int j=-h;j<h;++j){
        int dx=-j*turn/14;
        Color c=j==-h||j==h-1?INK:j==-h+1?p.edge:j>=h-3?p.dark:p.mid;
        if(b->kind==GH_ROOM && j>=-h+3 && j<h-3)c=j==-h+3?INK:p.dark;
        if(b->kind==GH_PIER && b->material==GH_MAT_BRICK && j%4==0)c=p.dark;
        if(dx!=prev)line(x-w+prev,y+j-slant,x+w+prev,y+j+slant,c);
        line(x-w+dx,y+j-slant,x+w+dx,y+j+slant,c);
        prev=dx;
    }
    line(x-w+end,y-h-slant,x-w-end,y+h-slant,INK);
    line(x+w+end,y-h+slant,x+w-end,y+h+slant,INK);
    if(b->kind==GH_ROOM){
        /* Keep a broken window and the split mullion in the rotating
           facade. The last shards catch the same light as the deck. */
        int u=w/2,v=h/2,a=slant/2,d=end/2;
        for(int i=-v;i<=v;++i){
            int m=x-i*turn/14;
            line(m-u,y+i-a,m+u,y+i+a,i<-v+2?p.edge:i<1?p.mid:SHADE);
        }
        line(x+d,y-v,x-d,y+v,INK);
        line(x-u,y-a,x+u,y+a,INK);
        line(x-w+end,y-h-slant,x-2,y-1,INK);
        line(x-2,y-1,x-3-d,y+v,INK);
    }else if(b->kind==GH_PIER){
        line(x+w+end,y-h+slant,x,y,INK);
        line(x,y,x+3-end,y+h-2,INK);
        line(x-w+end+1,y-h-slant,x-w-end+1,y+h-slant,p.edge);
        disk(x,y,4,p.dark);disk(x,y,3,INK);
        line(x-2,y+1,x+2,y-1,p.edge);
    }
}

static void wreck_building(const GhCollapse *c,int camera,int theme,int frame) {
    for(int i=0;i<c->count;++i){
        const GhBlock *b=&c->block[i];
        int x=b->x-camera,y=b->y;
        if(!sees(x-23,47))continue;
        WreckPaint p=wreck_paint[b->material];
        if(b->phase==GH_RUBBLE){
            int l=x-b->w/2,t=y-b->h/2;
            rect(l,t,b->w,b->h,INK);rect(l+1,t,b->w-2,b->h-1,p.dark);
            wreck_relief(l+2,t,b->w-4,b->h>3?2:1,b->material,(b->x>>7)&1);
            line(l+1,t+1,x,t-1,p.mid);rect(x,t-1,3,2,p.mid);plot(x,t-1,p.edge);
            line(x+2,t,x+4,t+1,p.dark);
        }else if(b->phase==GH_TUMBLE || b->phase==GH_HELD)wreck_falling(b,x,y,p);
        else{
            if(c->open_frame && (b->kind==GH_PIER||b->kind==GH_ROOM)){
                int l=x-b->w/2,t=y-b->h/2;
                rect(l,t,b->w,b->h,INK);
                rect(l+1,t+1,b->w-2,b->h-2,p.mid);
                rect(l+1,t+1,2,b->h-2,p.edge);
                for(int j=5;j<b->h-2;j+=7)rect(l+2,t+j,b->w-3,1,p.dark);
                rect(l-2,t,b->w+4,3,SLATE);
                rect(l-2,t+b->h-3,b->w+4,3,SLATE);
                if(b->kind==GH_PIER){
                    disk(x,y,4,INK);disk(x,y,3,GOLD);
                    for(int j=0;j<b->hp;j++)plot(x-b->hp+1+j*2,y+6,CREAM);
                }
            }else if(b->kind==GH_PIER){
                wreck_pier(b,x,y,p,frame);
                if(c->style>=6){
                    int t=y-b->h/2,l=x-b->w/2;
                    rect(l+2,t+2,b->w-4,3,work_trim[theme]);
                    rect(x-4,t+b->h-9,9,7,WOOD);plot(x+2,t+b->h-6,GOLD);
                }
            }
            else if(b->kind==GH_ROOM)wreck_room(b,x,y,p,c->style,theme,frame);
            else if(c->open_frame){
                int l=x-b->w/2,t=y-b->h/2;
                rect(l,t,b->w,b->h,INK);rect(l+1,t+1,b->w-2,b->h-2,p.mid);
                rect(l,t,b->w,1,p.edge);
                for(int k=3;k<b->w-2;k+=7)plot(l+k,t+b->h-2,p.dark);
            }else wreck_slab(b,x,y,p,c->style,theme,frame);
            if(b->hp<b->max_hp){
                int t=y-b->h/2;
                line(x-3,t,x+1,t+3,INK);line(x+1,t+3,x-4,y,INK);
                line(x-4,y,x+1,y+2,INK);
                if(b->h>6){
                    line(x+1,y+2,x-4,y+b->h/2-1,INK);
                    line(x-3,y,x-b->w/2,y+2,INK);
                }
            }
        }
    }
}
#endif
