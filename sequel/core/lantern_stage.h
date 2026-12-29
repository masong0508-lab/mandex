/* Last Lanterns • layered woodblock colours in the existing RGB555 target.
   Every reflection, curtain and tassel is a pure function of the shot clock.
   No intermediate surface or state shared by the two DS display pages. */
enum {
    LD_NIGHT=C(0x181329), LD_WASH=C(0x2b2146), LD_MAUVE=C(0x573358),
    LD_TIDE=C(0x306385), LD_FOAM=C(0x7ce2cc), LD_AZURE=C(0x458fa5),
    LD_SHORE=C(0x232440), LD_GILT=C(0xffb655), LD_LACQUER=C(0x8c3148),
    LD_COAL=C(0x391b38), LD_CORAL=C(0xf66056), LD_AMBER=C(0xff8954)
};
static void ld_cloud(int x,int y,int wide){
    rect(x,y,wide,2,C(0xab5775));rect(x+wide/3,y-2,wide/2,2,C(0xaa526e));
    rect(x+wide/3+5,y-3,wide/4,1,C(0xc46170));
    rect(x+7,y+2,wide-10,1,C(0xf08480));rect(x-9,y+1,7,1,C(0xd56271));
}
/* The tram crosses behind the lattice. Light from the carriages is
   broken into cool, staggered ribbons in the water below the viaduct. */
static void ld_train(int t,int pan){
    rect(0,89,256,4,LD_NIGHT);rect(0,89,256,1,BRASS);
    for(int i=0;i<7;i++){
        int x=i*42-pan/2;
        rect(x,93,5,12,LD_NIGHT);rect(x+4,93,1,10,LD_TIDE);
        line(x+3,101,x+13,92,LD_NIGHT);line(x,101,x-10,93,LD_NIGHT);
        rect(x-2,104,10,1,LD_AZURE);
    }
    int lead=256-(t-1156)*3;
    for(int i=0;i<3;i++){
        int x=lead+i*46;
        if(x>255||x<-47)continue;
        rect(x,76,45,12,LD_NIGHT);rect(x+1,76,43,9,LD_LACQUER);
        rect(x+2,76,40,1,LD_CORAL);rect(x+1,84,43,1,LD_GILT);
        rect(x+3,74,39,2,LD_NIGHT);
        for(int k=0;k<7;k++){
            int q=x+2+k*6;
            rect(q,78,4,5,(k+i)%3?CREAM:LD_GILT);rect(q,78,4,1,LD_AMBER);
            if((k+i)%2){rect(q+1,81,2,2,WOOD);plot(q+1,80,WOOD);}
            rect(q,96+(k&1)*2,5,1,LD_FOAM);rect(q+1,101+(k%3),4,1,LD_AZURE);
        }
        disk(x+7,87,2,LD_NIGHT);disk(x+37,87,2,LD_NIGHT);
        line(x+14,73,x+19,70,LD_NIGHT);line(x+19,70,x+24,73,LD_NIGHT);
    }
    disk(lead,84,2,MILK);rect(lead-11,84,11,1,CREAM);
}
static void ld_sky(int t,int pan,int train){
    static const Color sky[]={
        C(0x181c41),C(0x27234e),C(0x382964),C(0x532f70),
        C(0x713a74),C(0x8d436e),C(0xb95772),C(0xdf686b),
        C(0xff946a),C(0xffbc70)};
    for(int i=0;i<10;i++)rect(0,i*9,256,9,sky[i]);
    int moon=139-pan/5;
    disk(moon,46,33,C(0x773a6b));disk(moon,46,29,C(0x9f496a));
    disk(moon,46,25,C(0xd05d70));disk(moon,46,23,LD_AMBER);
    disk(moon,45,22,C(0xffcf7d));disk(moon-1,43,20,C(0xffedb2));
    disk(moon-8,39,5,C(0xffdfa1));disk(moon-10,36,4,C(0xffedb2));
    disk(moon+8,53,2,C(0xffdfa1));disk(moon+13,52,1,C(0xffdfa1));
    for(int i=0;i<24;i++){
        int x=(i*53+21)%256,y=15+(i*31)%32;
        if(x<moon-32||x>moon+32){
            plot(x,y,CREAM);
            if((t/12+i)%10==0){line(x-1,y,x+1,y,CREAM);line(x,y-1,x,y+1,CREAM);}
        }
    }
    int drift=t/13%256;
    for(int i=-1;i<=4;i++){
        int x=i*66-66+drift%66-pan/4;
        ld_cloud(x,50+(i*13+39)%17,34+(i+1)*3);
    }
    int bird=111+(t/3)%84-pan/5;
    for(int i=0;i<3;i++){
        int x=bird+8*i, y=38+3*(i&1), wing=swell(t+i*9,26,3);
        line(x-3,y-wing,x,y,LD_MAUVE);line(x,y,x+3,y-3+wing/2,LD_MAUVE);
    }
    for(int j=0;j<2;j++)for(int i=0;i<19;i++){
        int x=14*i-8-pan/(j?2:4),h=(i*17+j*21)%18+4;
        int y=(j?90:82)-h;
        Color c=j?LD_SHORE:LD_MAUVE;
        rect(x,y,14,h+2,c);rect(x+2,y-3,8,4,c);
        if(i%4==1){rect(x+5,y-10,2,10,c);plot(x+5,y-11,PINK);}
        if(j){
            rect(x+1,y,1,h,C(0x4a3557));
            for(int k=2;k<h;k+=5)for(int u=3;u<13;u+=4)
                if((u+k+i*3)%7<4)rect(x+u,y+k,2,2,y+k>=86?LD_AZURE:(u+k+i)%3?C(0xba6272):LD_GILT);
        }
    }
    /* Pagoda and layered, flared roofs break the skyline. */
    for(int d=-1;d<=1;d+=2){
        int x=131+d*47-pan/3, y=d<0?59:64;
        rect(x,y-19,1,20,LD_SHORE);disk(x,y-16,1,GOLD);
        for(int j=0;j<3;j++){
            int r=6+j*3,b=y+9*j;
            rect(x-r+2,b,r*2-3,9,LD_SHORE);
            rect(x-r+3,b+2,r*2-5,3,LD_AMBER);
            for(int k=x-r+4;k<x+r-2;k+=3)rect(k,b+2,1,3,LD_SHORE);
            for(int k=-r-4;k<=r+4;k++){
                int a=k<0?-k:k,top=a>r?(r-a)/2:(a-r)/2;
                rect(x+k,b+top-1,1,3-top,LD_NIGHT);
                if(k>=0)plot(x+k,b+top-1,ROSE);
            }
        }
    }
    rect(0,90,256,28,C(0x1e3b60));
    rect(0,93,256,7,C(0x254b71));rect(0,100,256,5,LD_TIDE);
    rect(0,105,256,13,C(0x337485));
    for(int i=0;i<76;i++){
        int x=(i*47+t/(6+i%4))%272-12,y=91+i*7%25;
        rect(x,y,3+i%9,1,i%3==0?LD_AZURE:i%3==1?LD_SHORE:LD_TIDE);
    }
    for(int j=0;j<10;j++){
        int x=moon+swell(t+8*j,78,15)-8,r=10+j/2;
        rect(x-r,93+j*2,2*r,1,j%2?LD_FOAM:AQUA);
        rect(x+r+3,93+j*2,4,1,LD_AZURE);
    }
    if(train)ld_train(t,pan);
    rect(0,118,256,74,LD_COAL);
}
static void ld_paper_lamp(int x,int y,int d,int t){
    int sway=swell(t,156,6)-3,glow=swell(t,61,3);
    int q=x+sway;
    line(x,10,q,y-16,LD_NIGHT);line(x+1,10,q+1,y-16,GOLD);
    ld_oval(q,y,18+glow,24+glow,C(0x743047));
    ld_oval(q,y,15+glow/2,21+glow/2,C(0xb53d45));
    ld_oval(q,y,14,18,LD_NIGHT);
    ld_oval(q,y,13,17,LD_CORAL);ld_oval(q+d*2,y,10,16,LD_AMBER);
    ld_oval(q+d*2,y-1,8,12+glow,LD_GILT);
    ld_oval(q+d*2,y-1,5,9+glow,CREAM);
    for(int k=-2;k<=2;k++){
        int r=k==0?13:(k==1||k==-1?12:10);
        rect(q-r,y+5*k,2*r+1,1,C(0xe05140));
        rect(q-4,y+5*k,9,1,LD_AMBER);
    }
    for(int j=-1;j<=1;j+=2){
        rect(q-8,y+j*16-1,17,3,LD_NIGHT);rect(q-6,y+j*16-1,13,1,GOLD);
    }
    int tip=q+sway+swell(t+21,85,3)-1;
    line(q,y+17,tip,y+27,LD_CORAL);disk(q,y+20,2,LD_GILT);plot(q,y+19,MILK);
    line(tip-1,y+26,tip-3,y+35,LD_LACQUER);
    line(tip+1,y+26,tip+3,y+35,LD_CORAL);rect(tip-1,y+26,3,10,RED);
    line(tip,y+27,tip,y+34,LD_AMBER);
}
static void ld_set(int t,int pan,int train){
    ld_sky(t,pan,train);
    for(int d=-1;d<=1;d+=2){
        int post=128+d*89-pan, x=d<0?0:post, w=d<0?post:256-post;
        rect(x,0,w,118,LD_NIGHT);
        for(int j=0;j<7;j++){
            int y=13+15*j;
            rect(x,y,w,13,j<4?LD_COAL:LD_WASH);
            rect(x,y,w,1,LD_MAUVE);
        }
        for(int j=0;j<5;j++)rect(post+8*d+j*d*9,14,2,101,LD_NIGHT);
        rect(post-6,0,13,118,LD_NIGHT);rect(post-4,0,9,116,LD_LACQUER);
        rect(post-2,0,3,116,LD_COAL);rect(post-d*4,0,1,116,LD_AMBER);
        for(int j=0;j<3;j++){
            rect(post-7,19+j*41,15,5,LD_NIGHT);rect(post-6,20+j*41,13,2,BRASS);
            rect(post-5,20+j*41,10,1,LD_GILT);plot(post,22+j*41,CREAM);
        }
        for(int i=0;i<49;i++){
            int px=post-d*(i+4),y=12+(48-i)*(48-i)/53;
            rect(px,0,1,y,LD_NIGHT);rect(px,y,1,2,BRASS);plot(px,y+2,GOLD);
            if(i>=7&&i<36)rect(px,14,1,(y-14)/2,LD_MAUVE);
        }
        for(int i=0;i<4;i++){
            int lx=post-d*(13+i*11),ly=32-i*5;
            rect(lx,10,1,ly-8,LD_NIGHT);ld_oval(lx,ly+3,3,4,LD_LACQUER);
            rect(lx-2,ly+1,5,4,LD_CORAL);rect(lx-1,ly+1,3,4,LD_GILT);
            plot(lx,ly+2,CREAM);rect(lx,ly+7,1,4,VERMILION);
        }
        ld_paper_lamp(post+d*20,51+(d>0?4:0),d,t+(d>0?17:0));
    }
    rect(0,115,256,15,LD_SHORE);rect(0,115,256,1,LD_FOAM);
    rect(0,118,256,9,C(0x224958));
    for(int i=0;i<20;i++){
        int x=i*16-pan-20;
        line(x,121,x+4,117,TEAL);line(x+4,117,x+8,121,TEAL);
        line(x,121,x+4,125,TEAL);line(x+4,125,x+8,121,TEAL);
        plot(x+4,121,LD_FOAM);rect(x+10,120,5,2,JADE);
    }
    rect(0,129,256,2,BRASS);
    for(int i=0;i<6;i++){
        rect(0,133+i*8,256,7,i&1?C(0x513247):C(0x483045));
        rect(0,133+i*8,256,1,i<3?RUST:PLUM);
    }
    int x=40-pan;
    rect(x,144,176,9,LD_NIGHT);rect(x+3,139,170,11,LD_LACQUER);
    rect(x+3,139,170,1,PINK);rect(x+4,140,168,3,RED);
    for(int i=0;i<11;i++)rect(x+9+15*i,143,2,4,WINE);
    rect(x,151,176,4,WOOD);rect(x,151,176,1,LD_GILT);
    for(int i=0;i<2;i++){
        int arm=x+i*175;rect(arm-4,128,8,36,WOOD);disk(arm,132,7,LD_NIGHT);
        disk(arm,132,6,RED);disk(arm,132,4,WINE);plot(arm-2,129,CREAM);
        rect(arm-2,142,2,17,BRASS);rect(arm-5,164,10,2,LD_NIGHT);
    }
}
static void ld_mist(int t){
    drifting_steam(20,t+11);drifting_steam(238,t+47);
    for(int j=0;j<8;j++){
        int age=(t+j*75)%291,x=(j*79+age/3)%258-1;
        int y=14+age/2+swell(t+17*j,68,6);
        if(x>62&&x<194)continue;
        rect(x,y,3,1,LD_CORAL);plot(x+2,y-1,PINK);plot(x+1,y+1,RED);
    }
}
/* Gesture drawing of a hand, with the thumb placed after the
   fingers so that the pads stay visible when the hand turns towards us. */
static void ld_palm(int x,int y,int d,int curl,const Color *p){
    ld_oval(x,y,8,7,INK);ld_oval(x,y,7,6,p[MID]);ld_oval(x,y-1,6,4,p[SKIN]);
    for(int i=0;i<4;i++){
        int v=y-4+3*i, fx=x+d*(12-(i==0?1:i-1)-curl);
        int fy=v+(i-2)*(3-curl)/2+curl;
        stroke(x+d*3,v,fx,fy,4,p[LOW]);stroke(x+d*3,v-1,fx,fy-1,2,p[SKIN]);
        plot(fx,fy-2,p[LIGHT]);
    }
    stroke(x-2*d,y-3,x+5*d,y-9+curl,5,p[LOW]);
    stroke(x-2*d,y-4,x+5*d,y-10+curl,4,p[SKIN]);
    line(x,y-6,x+4*d,y-10+curl,p[LIGHT]);
}
/* A shoulder, elbow and wrist form one tapered contour. Collect the
   horizontal envelope at regular steps along the bones. This rounded
   brush avoids the previous square corners on diagonal forearms. */
typedef struct {short lo,hi;} LdSpan;
static void ld_limb_span(LdSpan *spans,int x,int y,int r){
    int u=r;
    for(int v=0;v<=r;v++){
        while(u>0 && u*u+v*v>r*r+r/2) --u;
        for(int k=-1;k<=1;k+=2){
            int row=y+v*k;
            if((unsigned)row>=GH_HEIGHT)continue;
            LdSpan *a=&spans[row];
            if(x-u<a->lo)a->lo=(short)(x-u);
            if(x+u>a->hi)a->hi=(short)(x+u);
        }
    }
}
static void ld_bone(LdSpan *spans,int x,int y,int r,int u,int v,int s){
    int dx=u-x,dy=v-y,lx=dx<0?-dx:dx,ly=dy<0?-dy:dy;
    int steps=(lx>ly?lx:ly)/4+1;
    int step=4096/steps;
    for(int i=0;i<steps;i++){
        int f=i*step;
        ld_limb_span(spans,((x*4096+dx*f+2048)/4096),((y*4096+dy*f+2048)/4096),
                     (r*4096+(s-r)*f+2048)/4096);
    }
    ld_limb_span(spans,u,v,s);
}
static void ld_bend(int x,int y,int ex,int ey,int u,int v,int w,const Color *p){
    int arm=(w*3+2)/5,joint=w/2+1,hand=(w*2+1)/5;
    int top=y<ey?y:ey,bot=y>ey?y:ey;
    top=(v<top?v:top)-arm;bot=(v>bot?v:bot)+arm;
    if(top<0)top=0;
    if(bot>=GH_HEIGHT)bot=GH_HEIGHT-1;
    /* Keep the triangular opening between the two bones on a deep bend.
       Ink all outer contours first, then paint through the common joint. */
    LdSpan edge[2][GH_HEIGHT];
    for(int part=0;part<2;part++)for(int i=top;i<=bot;i++){
        edge[part][i].lo=GH_WIDTH;edge[part][i].hi=-1;
    }
    ld_bone(edge[0],x,y,arm,ex,ey,joint);
    ld_bone(edge[1],ex,ey,joint,u,v,hand);
    for(int part=0;part<2;part++)for(int i=top;i<=bot;i++){
        int l=edge[part][i].lo,r=edge[part][i].hi;
        if(l>r)continue;
        rect(l,i,r-l+1,1,LD_NIGHT);
    }
    for(int part=0;part<2;part++){
        int dir=part?(u>ex?1:-1):(ex>x?1:-1);
        for(int i=top+1;i<bot;i++){
            LdSpan *a=edge[part]+i;
            int l=a->lo+1,r=a->hi-1;
            if(l>r)continue;
            if(a[-1].lo>l)l=a[-1].lo;
            if(a[1].lo>l)l=a[1].lo;
            if(a[-1].hi<r)r=a[-1].hi;
            if(a[1].hi<r)r=a[1].hi;
            if(l>r)continue;
            int len=r-l+1,shade=(len+3)/4;
            if(shade>arm)shade=arm;
            rect(l,i,len,1,p[LOW]);
            if(dir>0)l+=shade;else r-=shade;
            rect(l,i,r-l+1,1,p[MID]);
            if(i<bot-3)rect(l+(dir>0?1:0),i,r-l,1,p[SKIN]);
            if(i<(part?v:y)&&len>8)rect(dir>0?r-2:l,i,3,1,p[LIGHT]);
        }
    }
    line(x,y-arm+3,(2*x+ex)/3,(2*y+ey)/3-arm+2,p[LIGHT]);
    line(ex-2,ey+2,ex+2,ey+1,p[MID]);
}
