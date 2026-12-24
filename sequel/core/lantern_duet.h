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
static void ld_head(int x,int y,int dir,int guest,int scale,int t,int tilt){
    const Color *p=guest?lover_colors:man_colors;
    const char *const *celrows=guest?lover_head:head_cel;
    for(int j=0;j<13;j++){
        int off=dir*(6-j)*tilt/6;
        for(int i=0;celrows[j][i];i++){
            char c=celrows[j][i];if(c==' ')continue;
            if(guest&&j==6&&i>=6&&i<=10&&t%91<7)c='d';
            rect(x+dir*(i-6)*scale+off-scale/2,y+(j-6)*scale,scale,scale,p[ink_index(c)]);
        }
    }
}
static void ld_pair(int t,int bare){
    const Color *a=man_colors,*b=lover_colors;
    int end=t>=1156,local=end?t-1156:t;
    int goodbye=local-80;
    int approach=end?29-ease(0,14,local-98,98):ease(0,35,t-169,196);
    int kiss=end?swell(local+30,105,3):swell(t,87,3);
    int hands=end?22-ease(0,22,goodbye,20)+ease(0,22,goodbye-45,13):ease(26,0,t-54,74);
    int lead=swell(t,77,4),follow=swell(t+62,77,4);
    int left=62+approach,right=194-approach;
    for(int i=0;i<2;i++){
        const Color *p=i?b:a;
        int d=i?-1:1,x=i?right:left,bob=i?follow:lead;
        int lean=end?0:ease(0,5,t-382,45)-ease(0,5,t-474,45);
        int hx=x+d*(5+approach/6+kiss+lean),hy=51+bob;
        ld_arm(x-10*d,119,x-17*d,166,22,p);
        ld_arm(x+9*d,120,x+17*d,166,22,p);
        ld_arm(x,91,hx,68+bob,25,p);
        nov_close_cel(x-24,76+bob,nov_chest_close,19,2,d*2,1,p);
        ld_oval(x+3*d,116+bob,22,15,p[SKIN]);
        rect(x-24,126,49,18,i?PLUM:JADE);
        rect(x-24,126,49,3,i?ROSE:AQUA);
        if(bare && !i)ld_oval(x,132,22,10,p[SKIN]);
        ld_arm(x-16*d,85+bob,x-28*d,112+bob,12,p);
        ld_arm(x-28*d,112+bob,x-17*d,128+bob,11,p);
        ld_head(hx,hy,d,i,3,t,i?-1:2);
        nov_close_hand(x-17*d,128+bob,d,0,p);
    }
    int y=98+follow-lead+swell(t+4,44,7);
    for(int i=0;i<2;i++){
        int d=i?-1:1,x=i?right:left,hand=128-d*hands;
        const Color *p=i?b:a;
        int ex=(x+hand)/2,ey=y+16+swell(t+i*11,54,4);
        ld_arm(x+d*15,84+(i?follow:lead),ex,ey,12,p);
        ld_arm(ex,ey,hand,y+i*3,10,p);
        ld_mass(hand,y+i*3,7,6,p);
        nov_close_hand(hand,y+i*3,d,0,p);
    }
}
/* The two hips slide on independent arcs. The inner edges part as the
   knees open. Fingers and folds travel with their own side, never the camera. */
static void ld_reverse(int t,int bare){
    const Color *p=man_colors;
    int open=ease(0,13,t-18,55)-ease(0,13,t-184,54);
    int sway=swell(t,86,16)-8,breathe=swell(t+8,67,4);
    int x=128+sway,y=112-swell(t+12,43,7);
    int neck=128+sway/2;
    nov_close_cel(neck-19,20+breathe,nov_nape_face,15,2,sway/3,0,p);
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
    const Color *p=man_colors,*g=lover_colors;
    int fast=ease(0,6,t-99,44)-ease(0,6,t-255,52);
    int rock=swell(t,64,12)+swell(t,32,fast);
    int settle=ease(0,12,t,52)-ease(0,12,t-302,55);
    int hip=139+rock/2,seat=105+settle-rock;
    int shoulder=hip+8+swell(t+14,64,6),rise=seat-36+swell(t+51,64,5);
    int reach=90+swell(t+7,64,6);
    ld_arm(94,130,170,145,26,g);
    ld_arm(170,145,173,171,20,g);
    ld_mass(94,103,26,40,g);
    ld_arm(92,93,reach,59,24,g);
    nov_portrait_face(reach-18,34+swell(t,83,3),1,t,2);
    ld_arm(102,80,shoulder+14,rise+12,13,g);
    ld_arm(hip+6,seat,hip+52,seat+22,23,p);
    ld_arm(hip+52,seat+22,180,169,19,p);
    ld_arm(shoulder,rise+7,hip,seat-4,38,p);
    nov_close_cel(shoulder-22,rise-6,nov_chest_close,19,2,-rock/5,0,p);
    int lag=swell(t+55,64,6);
    ld_mass(hip+19+lag,seat-14+lag/2,26+lag/2,24-lag/2,p);
    ld_oval(hip+40+lag,seat-10,2,3,p[LOW]);
    nov_portrait_face(shoulder-18+lag/2,rise-36,0,t,2);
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
        ld_oval(131,123,47,21,TEAL);
        rect(90,116,86,5,JADE);rect(91,117,84,2,AQUA);
    }
    ld_arm(shoulder-11,rise+5,hip+20,seat-4,13,p);
    ld_arm(hip+20,seat-4,hip+44,seat+23,12,p);
    ld_mass(hip+44,seat+23,8,6,p);
    ld_arm(77,80,86,99+lag,15,g);ld_arm(86,99+lag,hip-13,seat-10,13,g);
    ld_mass(hip-13,seat-10,9,7,g);
    for(int k=0;k<3;k++)line(hip-13,seat-13+k*3,hip-6,seat-12+k*3,g[MID]);
}
/* The original four camera cuts run on their authored 152-tick clock.
   The extra December material sits on either side of that interval. */
static void ld_scene(const GhState *s){
    const int t=GH_BENCH_TOTAL-s->bench_ticks;
    if(t<60){
        GhState shot=*s;
        shot.camera=ease(s->camera>16?s->camera-16:0,s->camera,t,60);
        baths(&shot);
        rect(0,108,256,60,DEEP);rect(0,108,256,2,BRASS);rect(0,113,256,1,TEAL);
        sign(15,126,"AFTER HOURS",CREAM);sign(15,138,"THE LAST LANTERNS",GOLD);
    }else if(t<240){
        baths(s);
        nov_invitation_portrait(t<150,t<150?t-60:t-150,90,0);
    }else if(t<480){
        nov_close_backdrop(0,t);
        ld_pair(t,s->bath_bare);
    }else if(t<536){
        baths(s);
        bench_scene(s);

    }else if(t<644){
        nov_close_backdrop(1,t);
        ld_reverse((t-536)*240/108,s->bath_bare);
    }else if(t<796){
        nov_close_dance(s);
    }else if(t<1156){
        nov_close_backdrop(0,t);
        ld_lap(t-796,s->bath_bare);
    }else if(t<1296){
        nov_close_backdrop(0,t);
        ld_pair(t,s->bath_bare);
    }else{
        GhState shot=*s;
        shot.bench_ticks=0;shot.vx=shot.vy=0;shot.walk_distance=0;
        baths(&shot);actors(&shot);
    }
    bath_letterbox(s);
}
