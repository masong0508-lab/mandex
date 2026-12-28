/* Original pixel-art second invitation. All motion is evaluated from the
   story clock, including on a skipped frame or a replay seek. */
#ifndef GH_CLASSIC_INVITATION
#define GH_CLASSIC_INVITATION 0
#endif
static void ld_oval(int x,int y,int w,int h,Color c){
    int r=w;
    for(int j=0;j<=h;j++){
        while(r>0 && r*r*h*h+j*j*w*w>w*w*h*h)--r;
        rect(x-r,y+j,2*r+1,1,c);
        if(j)rect(x-r,y-j,2*r+1,1,c);
    }
}
static void ld_mass(int x,int y,int w,int h,const Color *p){
    ld_oval(x,y,w+1,h+1,INK);
    ld_oval(x,y,w,h,p[MID]);
    ld_oval(x,y-h/6,w-1,h-h/6,p[SKIN]);
    ld_oval(x-w/3,y-h/2,w/4,h/7,p[LIGHT]);
}
static void ld_arm(int x,int y,int u,int v,int w,const Color *p){
    stroke(x,y,u,v,w+3,INK);stroke(x,y,u,v,w,p[MID]);
    stroke(x,y-2,u,v-2,w-4,p[SKIN]);
}
#include "lantern_stage.h"
#include "lantern_cast.h"

static void ld_pair(int t,int bare){
    int end=t>=1156,local=end?t-1156:t-240;
    int approach=end?ease(15,9,local,80):ease(0,23,local,134);
    int hands=end?28-ease(0,28,local-80,19)+ease(0,28,local-124,14):
        24-ease(0,24,local-68,60);
    int hand_y=108-swell(t,74,6)-(end?0:ease(0,19,local-118,69));
    int sway=swell(t+11,85,6)-3;
    int center=128+(end?0:sway);
    ld_set(t,end?ease(-6,8,local,140):ease(8,-7,local,240),end);
    for(int i=0;i<2;i++){
        const Color *p=i?ld_pewter:ld_brunette;
        int d=i?-1:1;
        int bob=swell(t+i*48,85,4),x=center-d*(67-approach);
        int lean=end?ease(4,-2,local,80):ease(0,10,local-94,88);
        int hx=x+d*(6+lean),hy=57+bob+swell(t+i*11,59,3);
        int hip=x-d*5;
        ld_arm(hip-d*10,133,hip-d*15,187,25,p);
        ld_arm(hip+d*10,133,hip+d*14,187,24,p);
        line(hip-d*21,145,hip-d*24,175,p[MID]);
        line(hip+d*19,145,hip+d*21,175,p[LIGHT]);
        ld_arm(x,102,hx-d*6,73+bob,26,p);
        ld_torso(x,83+bob,hip,2,d,i,t+i*17);
        ld_mass(hip+2*d,119+bob/2,21,16,p);
        ld_face(hx,hy,d,i,2,1+lean/2,t+i*14,!end&&local%120<51&&i==(local<120),0);
        for(int j=-24;j<=24;j++){
            int h=j*j/111;
            int u=hip+j,y=127-h/2+bob/2;
            if(!bare||i){
                int f=(j+24)*d+48;
                rect(u,y,1,26-h,LD_NIGHT);
                rect(u,y+1,1,24-h,i?LD_LACQUER:LD_TIDE);
                if(f%13<5)rect(u,y+4,1,18-h-(f%13)*2,i?WINE:LD_SHORE);
                if(f%13==5)rect(u,y+5,1,10,i?RED:LD_AZURE);
                rect(u,y+1,1,3,i?RED:LD_AZURE);plot(u,y+1,i?LD_AMBER:LD_FOAM);
                plot(u,y+21-h,i?LD_GILT:LD_FOAM);
            }else rect(u,y-2,1,12-h,p[SKIN]);
        }
        int out=hip-21*d;
        int rest=8+swell(t+i*37,91,5);
        /* Offset the weight shift between the two actors. */
        int dip=ease(0,7,local-12-i*18,35)-ease(0,7,local-95-i*14,37);
        int shrug=swell(t+i*37,93,3);
        ld_bend(x-16*d,93+bob-shrug,out-d*(12+dip/2),111+bob+dip/2,out+d*5,122+rest+dip,15,p);
        ld_palm(out+d*6,123+rest+dip,d,3,p);
        int wx=center-d*(hands+4),wy=hand_y+2*i;
        ld_bend(x+10*d,90+bob+shrug,(x+wx)/2+d*6,116+bob-dip,wx,wy,14,p);
        ld_palm(wx,wy,d,hands<6?3:1,p);
    }
    ld_mist(t);
}

static void ld_kiss(int t,int duration){
    int release=ease(0,24,t-duration+15,15);
    int pause=ease(0,5,t-33,7)-ease(0,5,t-40,8);
    int seat=128+swell(t,61,5)-2;
    int y=75+swell(t+12,55,4);
    ld_set(t,ease(7,-6,t,duration),0);
    int left=seat-42-ease(25,0,t-5,17)-release-pause;
    int right=seat+42+ease(22,0,t,19)+release+pause;
    ld_bust(right,y-1,-1,1,4,-7,t+5);
    ld_bust(left,y,1,0,4,6,t);
    ld_face(right,y-1,-1,1,4,-3,t+25,0,t>12&&t<duration-9);
    ld_face(left,y,1,0,4,-7,t,0,0);
    int touch=ease(0,33,t,24)-ease(0,21,t-duration+18,18);
    int palm=left+14,py=y+67-touch;
    ld_bend(right+39,144,right+13,168,palm+16,py+13,25,ld_pewter);
    caress(left+6,y+7,touch,t);
    ld_mist(t);
}
/* The two hips slide on independent arcs. The inner edges part as the
   knees open. Fingers and folds travel with their own side, never the camera. */
static void ld_reverse(int t,int bare){
    const Color *p=ld_brunette;
    int open=ease(0,13,t-18,55)-ease(0,13,t-184,54);
    int sway=swell(t,113,16)-8,breathe=swell(t+8,71,4);
    int x=128+sway,y=112-swell(t+12,43,7);
    int neck=128+sway/2+ease(0,7,t-144,46);
    nov_close_cel(neck-27,14+breathe,nov_nape_face,15,3,sway/3,0,p);
    line(neck+16,38+breathe,neck+25,34+breathe,INK);
    rect(neck+22,34+breathe,6,3,INK);plot(neck+26,34+breathe,AQUA);
    nov_close_cel(x-35,48+breathe,nov_back_close,18,3,-sway/2,0,p);
    ld_oval(x,95,31,16,p[SKIN]);line(x,78,x,93,p[MID]);
    for(int s=-1;s<=1;s+=2){
        line(x+s*4,67+breathe,x+s*19,62+breathe,p[MID]);
        line(x+s*19,62+breathe,x+s*23,74+breathe,p[MID]);
        line(x+s*9,76+breathe,x+s*19,71+breathe,p[LIGHT]);
    }
    ld_oval(x,y+2,31,22,p[MID]);
    ld_oval(x,y-4,30,21,p[SKIN]);
    if(bare){
        int split=1+open/4;
        for(int s=-1;s<=1;s+=2){
            line(x+s*2,y-12,x+s*(5+open/2),y-6,p[MID]);
            line(x+s*split,y+5,x+s*(6+open/2),y+14,p[LOW]);
            line(x+s*split,y+1,x+s*(8+open/2),y-4,p[LOW]);
        }
        ld_oval(x,y+3,split+2,5,p[BLUSH]);
        ld_oval(x,y+3,split,3,WINE);
    }
    for(int s=-1;s<=1;s+=2){
        int lag=swell(t+(s<0?6:0),43,4);
        int cx=x+s*(23+open*3/4+lag/2),cy=y+lag+s*sway/4;
        int knee=128+s*(41+open*2),palm=cx+s*17;
        ld_arm(x+s*29,66+breathe,128+s*58,87+lag,17,p);
        ld_arm(cx,cy+5,knee,166,36,p);
        ld_mass(cx,cy,26+lag/2,26-lag/2,p);
        if(!bare){
            ld_oval(cx,cy,26+lag/2,26-lag/2,JADE);
            ld_oval(cx,cy-5,25,17,TEAL);
            rect(cx-20,cy-19,41,3,AQUA);
        }
        if(bare){
            ld_oval(cx+s*3,cy-9,9,4,p[LIGHT]);
            line(cx-s*11,cy+17,cx,cy+20,p[MID]);
            line(cx,cy+20,cx+s*10,cy+18,p[MID]);
        }
        ld_arm(128+s*58,87+lag,palm,cy+3,13,p);
        ld_mass(palm,cy+2,10,11,p);
        for(int k=0;k<4;k++)ld_arm(palm-s*2,cy-4+k*4,palm-s*(13-k),cy-6+k*5,5,p);
        ld_oval(x+s*10,88+breathe,2,2,p[LOW]);
    }
    if(!bare){rect(x-19,y-12,39,27,TEAL);rect(x-19,y-12,39,3,AQUA);}
}
static void ld_lap(int t,int bare){
    const Color *p=ld_brunette,*g=ld_pewter;
    int fast=ease(0,6,t-45,35)-ease(0,6,t-125,42);
    int beat=t<128?t:128+(t-128)*3/5;
    int rock=swell(beat,64,12)+swell(beat,32,fast);
    int settle=ease(0,12,t,52)-ease(0,12,t-302,55);
    int hip=139+rock/2,seat=105+settle-rock;
    int shoulder=hip+8+swell(t+14,64,6),rise=seat-36+swell(t+51,64,5);
    int reach=94+swell(beat+7,64,6)+ease(0,9,t-162,63);
    ld_arm(94,130,170,145,26,g);
    ld_arm(170,145,173,171,20,g);
    ld_mass(94,103,26,40,g);
    ld_arm(92,93,reach,59,24,g);
    ld_face(reach,52+swell(beat,83,4),1,1,2,4,beat,t>=132&&t<171,t>205&&t<279);
    ld_arm(102,80,shoulder+14,rise+12,13,g);
    ld_arm(hip+6,seat,hip+52,seat+22,23,p);
    ld_arm(hip+52,seat+22,180,169,19,p);
    ld_arm(shoulder,rise+7,hip,seat-4,38,p);
    nov_close_cel(shoulder-22,rise-6,nov_chest_close,19,2,-rock/5,0,p);
    int lag=swell(t+55,64,6);
    ld_mass(hip+19+lag,seat-14+lag/2,26+lag/2,24-lag/2,p);
    ld_oval(hip+40+lag,seat-10,2,3,p[LOW]);
    ld_face(shoulder+lag/2,rise-22,-1,0,2,1+swell(beat,72,4),beat+42,t>260&&t<303,0);
    ld_mass(100,130,22,14,g);
    if(bare){
        ld_arm(108,128,hip-12,seat+3,10,g);
        line(109,125,hip-13,seat+1,g[LIGHT]);
        ld_oval(111,136,8,6,g[MID]);
    }
    ld_mass(hip-4,seat,19,17+lag/2,p);
    line(hip-17,seat+10,hip-8,seat+14,p[LOW]);
    ld_arm(hip,seat+5,hip+44,seat+27,24,p);
    ld_arm(hip+44,seat+27,159,171,19,p);
    if(!bare){
        for(int j=0;j<91;j++){
            int fold=swell(j+beat/7,19,5),top=121+fold/2+(seat-117)*j/90;
            rect(86+j,top,1,24+fold,SHADOW_TEAL);
            rect(86+j,top,1,19+fold,fold>1?TEAL:JADE);
            rect(86+j,top,1,3,JADE);plot(86+j,top,AQUA);
        }
    }
    int wrist=hip+42-ease(0,68,t-131,66)+ease(0,68,t-254,52);
    int lift=ease(0,32,t-126,36)-ease(0,32,t-287,27);
    ld_bend(shoulder+5,rise+6,hip+31,seat-5-lift/3,wrist,seat+20-lift,14,p);
    ld_palm(wrist,seat+20-lift,lift>7?-1:1,1,p);
    ld_bend(77,80,86,99+lag,hip-13,seat-10,15,g);
    ld_palm(hip-13,seat-10,1,2,g);
    for(int k=0;k<3;k++)line(hip-13,seat-13+k*3,hip-6,seat-12+k*3,g[MID]);
}
/* The original four camera cuts run on their authored 152-tick clock.
   The extra December material sits on either side of that interval. */
static void ld_scene(const GhState *s){
    const int t=GH_BENCH_TOTAL-s->bench_ticks;
    if(t<60){
        ld_set(t,ease(-12,9,t,60),0);
        int y=77+ease(10,0,t,38);
        int spread=ease(0,18,t,24);
        rect(44,y-10,168,35,LD_NIGHT);
        for(int d=-1;d<=1;d+=2){
            int x=128+d*83;
            rect(45,y+7+d*16,166,1,BRASS);
            line(x,y-6,x,y+20,LD_GILT);
            line(x,y-6,x-d*3,y-9,LD_GILT);
            line(x,y+20,x-d*3,y+23,LD_GILT);
            line(x,y+7,x+d*spread,y+7,LD_CORAL);
            disk(x+d*spread,y+7,2,LD_GILT);
            ld_oval(128,y+7+d*16,6,3,LD_NIGHT);
            line(124,y+7+d*16,128,y+7+d*16-2,LD_GILT);
            line(128,y+7+d*16-2,132,y+7+d*16,LD_GILT);
            line(124,y+7+d*16,128,y+7+d*16+2,LD_GILT);
            line(128,y+7+d*16+2,132,y+7+d*16,LD_GILT);
        }
        gh_text(surface,52,y+1,"LAST LANTERNS",LD_LACQUER,2);
        gh_text(surface,51,y,"LAST LANTERNS",CREAM,2);
        ld_mist(t);
    }else if(t<240){
        ld_portrait(t<150?t-60:t-150,t<150);
    }else if(t<480){
        ld_pair(t,s->bath_bare);
    }else if(t<536){
        baths(s);bench_scene(s);
    }else if(t<644){
        ld_set(t,ease(-7,8,t-536,108),0);
        ld_reverse((t-536)*240/108,s->bath_bare);ld_mist(t);
    }else if(t<796){
        nov_close_dance(s);
    }else if(t<1060){
        ld_set(t,ease(8,-11,t-796,264),0);
        ld_lap(t-796,s->bath_bare);ld_mist(t);
    }else if(t<1156){
        ld_kiss(t-1060,96);
    }else if(t<1296){
        ld_pair(t,s->bath_bare);
    }else{
        GhState shot=*s;
        shot.bench_ticks=0;shot.vx=shot.vy=0;shot.walk_distance=0;
        baths(&shot);actors(&shot);
    }
    bath_letterbox(s);
}
