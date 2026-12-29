/* A postcard for each stop on the night shift. The camera and every prop
   use the chapter clock so cutting, skipping and replaying need no state. */
static void night_spark(int x,int y,int r,Color c){
    rect(x-r,y,2*r+1,1,c);rect(x,y-r,1,2*r+1,c);plot(x,y,MILK);
}
static void night_city(int n,int t){
    static const Color sky[4][5]={
        {C(0x292347),C(0x453059),C(0x724266),C(0xb16572),C(0xffb075)},
        {C(0x1b2747),C(0x263e60),C(0x3b627e),C(0x67959a),C(0xa9c3ae)},
        {C(0x2d2344),C(0x562d49),C(0x91374f),C(0xe65e52),C(0xffb452)},
        {C(0x1a2446),C(0x263765),C(0x34597b),C(0x478387),C(0xa0c98f)}
    };
    int kind=n==3||n==6||n==2?1:n==7||n==10?2:n==8||n==9?3:0;
    const Color *p=sky[kind];
    for(int i=0;i<5;++i){
        int y=17+16*i;
        rect(0,y,256,16,p[i]);
        if(i)for(int x=(i*13)%7;x<256;x+=17)rect(x,y-1,7+(x%5),1,p[i]);
    }
    int pan=ease(0,15,t,gh_chapter_duration(n));
    for(int i=0;i<30;++i){
        int x=(i*79+n*27)%268-pan/2,y=21+(i*17)%44;
        if((t+71*i)%122<16)night_spark(x,y,2,CREAM);
        else plot(x,y,i%3?LILAC:GOLD);
    }
    int m=n==2?151:n==3||n==6?151:98;
    disk(m,42,13,p[2]);disk(m,42,10,PEACH);disk(m-1,41,9,MILK);
    if(n!=2)disk(m+3,38,8,p[1]);
    for(int i=0;i<8;++i){
        int x=(t/6+i*97)%321-53,y=34+i*4;
        rect(x,y,19+i,1,p[2]);rect(x+8,y-2,8+i,2,p[2]);
    }
    rect(0,97,256,40,DEEP);
    for(int i=0;i<17;++i){
        int x=i*17-pan,y=67+(i*19+n*5)%23;
        rect(x,y,16,102-y,p[1]);rect(x+3,y-6,3,7,p[1]);
        rect(x+1,y,14,1,p[3]);
        for(int j=0;j<6;++j)
            rect(x+2+(j%3)*5,y+4+(j/3)*5,2,3,(i*13+j*7+t/90)%5?SLATE:GOLD);
    }
    for(int i=0;i<11;++i){
        int x=i*29-2*pan,y=91+(i*17)%21;
        rect(x,y,28,137-y,DEEP);rect(x+3,y-5,20,5,DEEP);
        rect(x+2,y-5,22,1,PLUM);rect(x+6,y-13,4,9,DEEP);
        for(int k=0;k<4;++k)rect(x+4+6*k,y+5,3,6,(i+k)%3?PLUM:BRASS);
    }
}
static void night_lamp(int x,int y,int t){
    line(x,16,x,y,INK);
    disk(x,y,9,WINE);rect(x-6,y-8,13,17,RED);rect(x-4,y-7,9,15,VERMILION);
    rect(x-3,y-6,5,13,(t/17)%3?GOLD:PEACH);rect(x-2,y-5,2,9,CREAM);
    for(int k=-1;k<=1;k+=2){rect(x-6,y+k*8-1,13,3,DEEP);rect(x-4,y+k*8,9,1,BRASS);}
    rect(x-1,y+10,3,6,RUST);rect(x,y+10,1,5,GOLD);
}
static void night_water(int t,int y){
    rect(0,y,256,137-y,SHADOW_TEAL);
    for(int i=0;i<40;++i){
        int x=(i*71+t/(4+i%4))%278-19;
        rect(x,y+(i*13)%(137-y),4+i%19,1,i%3?TEAL:JADE);
    }
}
static void night_dial(int x,int y,int t,int clock){
    static const int8_t ticks[15]={0,6,10,12,10,6,0,-6,-10,-12,-10,-6,0,6,10};
    disk(x,y,22,INK);disk(x,y,20,BRASS);disk(x,y-1,18,GOLD);
    disk(x,y,17,DEEP);disk(x,y,15,clock?CREAM:AQUA);
    for(int i=0;i<12;++i)disk(x+ticks[i],y-ticks[i+3],i%3==0?1:0,clock?WINE:TEAL);
    if(clock){
        line(x,y,x-3,y-8,INK);line(x-1,y,x-4,y-8,INK);
        int i=(t/30+7)%12;line(x,y,x+ticks[i],y-ticks[i+3],RED);
    }else{
        for(int i=0;i<4;++i)disk(x+ticks[i],y-ticks[i+3],1,RED);
        int u=ease(-10,10,t,185)+swell(t,29,2)-1;
        line(x,y,x+u,y-11+u*u/16,WINE);
        line(x+1,y,x+u+1,y-11+u*u/16,RED);
    }
    disk(x,y,3,DEEP);disk(x-1,y-1,1,GOLD);
}
static void night_stage(int n,int t){
    night_city(n,t);
    int bob=swell(t,87,3);
    switch(n){
    case 1:
        /* The canopy sags between the poles. */
        for(int i=0;i<22;++i){
            int y=21+(110-i*10)*(i*10-110)/2400+5;
            rect(i*12,17,12,y-16,i&1?WINE:BRASS);
            disk(i*12+6,y,6,i&1?RED:CREAM);
        }
        for(int i=-1;i<=1;++i)night_lamp(128+i*30,55-i*i*12+swell(t+i*13+14,105,3),t);
        rect(84,117,90,20,WOOD);rect(82,116,94,3,PEACH);
        for(int i=0;i<9;++i){
            int z=(t/2+7*i)%35;
            rect(108+(i%3)*16+swell(t+i*8,54,5),113-z,3+z/7,2,z<22?LILAC:STONE);
        }
        for(int i=0;i<3;++i){
            int x=106+i*17;
            disk(x+6,109,7,BRASS);rect(x,107,13,6,AQUA);rect(x-2,106,17,2,MILK);
        }
        break;
    case 2:{
        night_water(t,94);
        int x=ease(201,118,t,536),y=84+bob;
        for(int i=0;i<19;++i)rect(x+13-i/3+swell(t+i*5,74,6),y+22+i,12-i/2,1,i%3?BRASS:CREAM);
        rect(x-24,y-10,50,18,PLUM);rect(x-12,y-18,20,8,WOOD);
        rect(x-6,y-27,7,10,INK);rect(x-7,y-28,9,3,RUST);
        rect(x-27,y-11,55,3,PEACH);
        for(int i=0;i<6;++i)rect(x-21+i*8,y-6,5,7,i%2?CREAM:GOLD);
        for(int i=0;i<13;++i)rect(x-34+i,y+5+i,69-2*i,1,i<2?BRASS:i<10?DEEP:RUST);
        line(x-22,y-10,x-22,y-26,DEEP);night_spark(x-22,y-26,3+bob,GOLD);
        for(int i=0;i<7;++i){
            int h=(i*6+t/3)%40;disk(x+1+h,y-31-h/3,1+h/10,h<18?LILAC:SLATE);
        }
        for(int i=0;i<6;++i)rect((360+i*79-t/5)%269-38,95+6*i,42,1,AQUA);
        break;}
    case 3:
        for(int i=-1;i<=1;i+=2){
            int x=128+i*30;
            rect(x-7,44,15,93,SHADOW_TEAL);rect(x-4,46,4,91,JADE);
            for(int j=0;j<3;++j){rect(x-9,57+j*31,19,6,SLATE);rect(x-9,57+j*31,19,2,AQUA);}
        }
        rect(99,55,58,11,TEAL);rect(99,55,58,3,AQUA);
        night_dial(128,61,t,0);
        rect(85,117,94,20,SHADOW_TEAL);rect(85,116,94,3,TEAL);
        for(int i=0;i<6;++i){
            int x=84+i*15,y=97+(i*13)%5;
            rect(x,y,19,21,TEAL);rect(x+1,y,16,17,JADE);rect(x+1,y,16,3,AQUA);
            line(x+3,y+10,x+9,y+4,MILK);
        }
        rect(82,117,97,3,SLATE);rect(82,117,97,1,AQUA);
        for(int i=0;i<9;++i){
            int h=(i*11+t/2)%33;rect(101+(i*17)%57+bob,103-h,2+h/5,2,h<19?AQUA:STONE);
        }
        break;
    case 4:{
        rect(123,92,11,45,BRASS);rect(125,92,4,40,GOLD);
        disk(128,71,34,INK);disk(128,71,32,GOLD);disk(128,71,30,WINE);
        disk(128,71,28,C(0x60548f));disk(126,69,25,C(0x4983a0));
        disk(121,63,16,C(0x70afbc));disk(119,61,10,AQUA);
        line(104,68,123,49,MILK);line(105,69,124,50,MILK);
        line(111,72,122,61,CREAM);line(125,93,147,71,C(0xfcb4ad));
        line(131,92,149,74,ROSE);
        line(139,45,130,65,DEEP);line(130,65,134,69,DEEP);
        line(134,69,116,96,DEEP);line(134,69,153,66,DEEP);
        line(134,70,146,74,CREAM);line(132,70,120,74,INK);
        int d=swell(t,164,13);night_spark(106+d,66-d,2+swell(t,82,3),MILK);
        break;}
    case 5:
        rect(0,97,256,8,DEEP);rect(0,98,256,2,BRASS);
        for(int i=0;i<5;++i){
            int x=i*61-23;
            rect(x,105,8,32,INK);line(x+7,126,x+27,105,INK);line(x,127,x-21,105,INK);
        }
        for(int i=0;i<4;++i){
            int x=278+i*70-(t*2)%584;
            rect(x,71,67,23,WINE);rect(x+2,68,63,4,INK);rect(x,88,67,2,GOLD);
            rect(x+3,94,61,3,INK);
            for(int j=0;j<7;++j)rect(x+4+j*9,74,6,10,j%3?GOLD:MILK);
        }
        rect(139,42,4,95,INK);rect(132,37,18,47,INK);rect(134,39,14,43,PLUM);
        for(int i=0;i<3;++i){
            disk(141,47+i*13,6,DEEP);
            disk(141,47+i*13,4,t>45+i*39?AQUA:RED);
            plot(140,46+i*13,MILK);
        }
        break;
    case 6:{
        night_water(t,101);
        rect(0,41,132,13,SHADOW_TEAL);rect(0,43,132,3,JADE);
        disk(128,50,9,TEAL);rect(120,48,16,19,TEAL);rect(123,49,3,15,AQUA);
        rect(116,63,24,7,SHADOW_TEAL);rect(116,64,24,2,JADE);
        int z=t%64;
        if(z<35){int y=72+z*z/38;disk(128,y,3,JADE);rect(127,y-3,2,5,MILK);}
        else{
            int r=(z-35)*2/3;
            rect(127-r,104-r/4,2*r+1,1,AQUA);rect(127-r,104+r/4,2*r+1,1,AQUA);
            for(int k=-1;k<=1;k+=2)disk(128+k*r,103-(r*(18-r))/9,1,CREAM);
        }
        break;}
    case 7:
        disk(128,91,45,WINE);rect(83,91,91,46,WINE);
        for(int j=0;j<10;++j)for(int i=0;i<4;++i)
            rect(85+i*24-(j&1)*12,60+j*8,22,7,(j+2*i)%3?WOOD:RUST);
        disk(128,94,32,BRASS);disk(128,95,30,DEEP);rect(98,94,61,43,DEEP);
        for(int j=0;j<2;++j)for(int i=0;i<7;++i){
            int x=104+i*8,h=swell(t+13*i+j*8,42+i*3,26)+14-j*11;
            Color c=j?GOLD:VERMILION;
            for(int r=0;r<h;r+=2)rect(x-6+r*9/h,116-r,13-r*11/h,3,c);
        }
        for(int i=0;i<15;++i){
            int z=(t+i*7)%64;rect(108+(i*17)%42+bob,111-z,1,2,z>38?RED:CREAM);
        }
        for(int i=0;i<5;++i)rect(100+i*14,110,2,19,INK);
        rect(97,116,63,3,INK);rect(97,128,63,4,WOOD);
        break;
    case 8:{
        disk(128,83,51,SHADOW_TEAL);disk(128,83,48,TEAL);disk(128,83,46,C(0x315667));
        line(93,50,158,113,JADE);line(163,50,98,113,JADE);
        rect(127,34,3,88,TEAL);rect(81,81,94,3,TEAL);
        for(int i=0;i<3;++i){
            int x=108+i*19,y=95-i%2*22-ease(0,17,t,148),dx=swell(t+i*15,112,6)-3;
            line(x,116,x+dx,y,JADE);
            for(int k=-1;k<=1;k+=2){
                int u=x+dx+k*5;
                disk(u,y+4,6,TEAL);disk(u,y+3,5,JADE);
                line(u-k*4,y+7,u+k*4,y-1,AQUA);
            }
            disk(x,115,10,WOOD);rect(x-11,109,23,6,RUST);rect(x-11,109,23,2,PEACH);
        }
        for(int i=0;i<12;++i){
            int h=t+i*55;night_spark(92+i*6+swell(h,129,9),50+(i*13)%38+swell(h,81,7),h%80<27,CREAM);
        }
        break;}
    case 9:
        rect(103,56,51,81,DEEP);rect(106,76,45,61,WOOD);
        for(int i=0;i<22;++i)rect(128-i,21+i,2*i+1,1,i%6?DEEP:BRASS);
        for(int i=0;i<4;++i){
            int x=110+10*i;
            rect(x,83,7,54,DEEP);
            for(int j=0;j<5;++j)rect(x+1,86+j*10,5,7,t>i*22+j*13?GOLD:RUST);
        }
        rect(154,45,1,92,BRASS);rect(151,121-swell(t,334,66),8,12,PEACH);
        night_dial(128,59,t,1);break;
    case 10:
        for(int i=-1;i<=1;i+=2){
            line(127,18,128+i*31,54,BRASS);
            line(128,18,128+i*31,54,GOLD);
        }
        for(int i=0;i<3;++i){
            int r=34-i*10,y=54+i*12;
            rect(128-r,y,2*r+1,3,BRASS);rect(128-r,y,2*r+1,1,GOLD);
            for(int j=-1;j<=1;j+=2){
                int x=128+r*j;disk(x,y-4,5,RED);disk(x,y-5,3,GOLD);
                rect(x-1,y-10-bob/2,3,8,MILK);rect(x,y+3,1,5,BRASS);
                disk(x,y+10,2,AQUA);
            }
        }
        rect(127,16,3,69,BRASS);night_spark(128,83,4+bob,CREAM);
        rect(74,118,109,19,WINE);rect(74,118,109,3,PEACH);
        for(int i=0;i<5;++i){
            int x=92+i*18;disk(x,109,6,RED);rect(x-1,114,3,5,GOLD);
            rect(x-6,105,13,2,CREAM);plot(x-3,108,MILK);
        }
        if(t>240)for(int i=0;i<23;++i){
            int x=84+(i*31)%91+swell(t+i*29,80,7),y=18+(i*67+t/2)%113;
            rect(x,y,(t+i)%16<8?1:3,3,i%2?AQUA:GOLD);
        }
        break;
    }
}
static void night_frame(int n,int beat,int elapsed,int clean,GhChapterBeat b,Color trim){
    const Color paper=C(0x1c1931);
    rect(0,0,256,17,paper);rect(0,15,256,1,BRASS);
    char number[]="00";
    number[0]=(char)('0'+n/10);number[1]=(char)('0'+n%10);
    rect(5,2,19,11,GOLD);gh_text(surface,9,4,number,INK,1);
    gh_text(surface,30,4,gh_chapter_title(n),MILK,1);
    for(int i=0;i<GH_CHAPTERS;++i){
        int x=184+7*i;
        if(i==n-1)night_spark(x,7,3,GOLD);
        else rect(x-1,6,3,3,i<n?trim:SLATE);
    }
    rect(0,137,256,55,paper);rect(0,137,256,1,trim);
    int x=gh_cine_role(b.speaker)==GH_CINE_MANDEX?40:210;
    for(int i=0;i<6;++i)rect(x-i,132+i,2*i+1,1,trim);
    rect(8,142,2,7,trim);gh_text(surface,15,142,b.speaker,GOLD,1);
    if(clean)gh_text(surface,218,142,"CLEAN",AQUA,1);
    gh_text(surface,8,153,b.line,MILK,1);
    gh_text(surface,8,175,n==10&&beat==gh_chapter_beats(n)-1?
        "USE TO RETURN - CONTACTS STAY OPEN":"MOVE OR USE TO CONTINUE",LILAC,1);
    rect(8,186,240,2,SHADE);rect(8,186,elapsed*240/gh_chapter_duration(n),2,trim);
}
