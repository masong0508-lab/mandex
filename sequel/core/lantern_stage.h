/* After Hours. Each shot can be reconstructed on either DS display page.
   The camera moves in whole pixels. Only the two near columns and lanterns
   move at the full rate. Skyline, water and tram share a distant track. */
static void ld_sky(int t,int pan,int train){
    static const Color sky[]={C(0x182039),C(0x202743),C(0x292f50),C(0x34355b),
        C(0x473958),C(0x603e5a),C(0x83495c),C(0xae5d60)};
    for(int i=0;i<8;i++)rect(0,i*12,256,12,sky[i]);
    int moon=174-pan/4;
    disk(moon,40,21,C(0x504762));disk(moon,40,16,C(0x80606e));
    disk(moon,40,13,C(0xffce8e));disk(moon-2,38,11,MILK);
    for(int i=0;i<35;i++){
        int x=(i*53+21)%256,y=12+(i*31)%40;
        if(x<moon-22||x>moon+22)plot(x,y,(t/19+i)%8==0?CREAM:STONE);
    }
    for(int j=0;j<2;j++)for(int i=0;i<22;i++){
        int x=14*i-20-pan/(j?2:4),h=(i*17+j*21)%27+6;
        int y=(j?95:84)-h;
        Color c=j?C(0x1c253a):C(0x34324c);
        rect(x,y,14,h+5,c);rect(x+3,y-3,7,4,c);
        if(i%4==1){rect(x+6,y-12,2,12,c);plot(x+6,y-13,PINK);}
        for(int k=2;k<h;k+=5)for(int u=2;u<13;u+=4)
            if((u+k+i*3)%7<3)rect(x+u,y+k,2,2,(u+k+i)%3?C(0xae6a65):y+k>84?JADE:GOLD);
    }
    rect(0,94,256,35,C(0x29354b));
    for(int j=0;j<4;j++){
        int x=moon+swell(t+j*6,78,9)-5;
        rect(x-9,96+3*j,19-j*2,1,j%2?ROSE:BRASS);
    }
    for(int i=0;i<43;i++)rect((i*47+t/(7+i%2))%264-6,97+i*7%29,3+i%9,1,i%4?SLATE:TEAL);
    if(train){
        rect(0,90,256,4,INK);rect(0,89,256,1,BRASS);
        for(int i=0;i<7;i++){
            int x=i*48-pan;rect(x,92,5,18,INK);
            line(x,103,x+12,92,INK);line(x,101,x-10,93,INK);
        }
        int engine=260-(t-1156)*4;
        for(int j=0;j<3;j++){
            int x=engine+46*j;
            rect(x,77,44,11,INK);rect(x+1,77,42,9,RED);rect(x+1,85,42,1,GOLD);
            rect(x+3,75,38,2,INK);
            for(int k=0;k<7;k++)rect(x+2+k*6,78,4,5,k%3?CREAM:GOLD);
            disk(x+6,87,2,INK);disk(x+37,87,2,INK);
        }
        disk(engine,84,2,MILK);
    }
    rect(0,126,256,66,SHADOW_TEAL);
}
static void ld_set(int t,int pan,int train){
    ld_sky(t,pan,train);
    for(int d=-1;d<=1;d+=2){
        int post=128+d*83-pan;
        int w=d<0?post:256-post;
        int x=d<0?0:post;
        rect(x,0,w,136,DEEP);
        for(int j=0;j<10;j++){
            rect(x,j*14,w,13,j<4?C(0x452839):C(0x573348));
            rect(x,j*14,w,1,PLUM);
        }
        rect(post-6,0,13,138,INK); rect(post-4,0,9,134,WOOD);
        rect(post-2,0,3,131,RUST);rect(post-d*4,0,1,131,BRASS);
        for(int j=0;j<3;j++){
            rect(post-7,21+j*48,15,4,BRASS);rect(post-6,21+j*48,13,1,GOLD);
        }
        for(int i=0;i<38;++i){
            int px=post-d*(i+4),y=11+(38-i)*(38-i)/33;
            rect(px,0,1,y,INK);rect(px,y,1,2,BRASS);plot(px,y+2,GOLD);
        }
        int pole=post-d*32;
        rect(pole-1,13,3,111,INK);rect(pole,12,1,112,WOOD);
        rect(post-(d>0?80:0),62,81,3,INK);
        rect(post-(d>0?80:0),62,81,1,BRASS);
        int lamp=post+d*24+swell(t+(d>0?11:46),140,4)-2;
        lantern_light(lamp,51+(d>0?4:0),t+(d>0?13:0));
        for(int j=0;j<3;j++) {
            int dx=swell(t+26*j,93,4)-2;
            line(lamp+j*3-3,79,lamp+j*3-3+dx,85+j%2*4,RED);
        }
    }
    rect(0,115,256,15,SHADOW_TEAL);rect(0,115,256,1,JADE);
    for(int i=0;i<19;i++){
        int x=i*16-pan-17;
        line(x,121,x+4,117,TEAL);line(x+4,117,x+8,121,TEAL);
        line(x,121,x+4,125,TEAL);line(x+4,125,x+8,121,TEAL);plot(x+4,121,AQUA);
    }
    rect(0,129,256,2,BRASS);rect(0,131,256,43,DEEP);
    for(int i=0;i<6;i++)rect(0,133+i*8,256,7,i&1?C(0x513247):C(0x483045));
    int x=40-pan;
    rect(x,144,176,9,INK);rect(x+3,139,170,11,WINE);rect(x+3,139,170,2,ROSE);
    rect(x,151,176,4,WOOD);rect(x,151,176,1,BRASS);
    for(int i=0;i<2;i++){
        int arm=x+i*175;rect(arm-4,128,8,36,WOOD);disk(arm,132,7,INK);
        disk(arm,132,6,RED);disk(arm,132,4,WINE);plot(arm-2,129,CREAM);
        rect(arm-2,142,2,17,BRASS);rect(arm-5,164,10,2,INK);
    }
}
static void ld_mist(int t){
    drifting_steam(20,t+11);drifting_steam(238,t+47);
}
/* A small gesture drawing of a hand, with the thumb placed after the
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
/* Draw elbows in the same pass as the upper and lower arm. Painting
   through the bend keeps the inside contour continuous even on a hold. */
static void ld_bend(int x,int y,int ex,int ey,int u,int v,int w,const Color *p){
    const int shift[]={0,0,-2,-3};
    const Color c[]={INK,p[LOW],p[MID],p[SKIN]};
    for(int i=0;i<4;i++){
        int h=w+2-i*2,off=shift[i];
        stroke(x,y+off,ex,ey+off,h,c[i]);stroke(ex,ey+off,u,v+off,h-2,c[i]);
    }
    line(x,y-w/3,(2*x+ex)/3,(2*y+ey)/3-w/3,p[LIGHT]);
    line(ex-2,ey+2,ex+2,ey+1,p[MID]);
}

