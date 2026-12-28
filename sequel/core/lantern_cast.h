/* Both profiles share the ear, lip and shoulder anchors. The broken teal
   rim along the hair is the light off the canal. The warm side faces the
   paper lantern. Keep large planes in the shadows, tiny accents in the light. */
static const Color ld_brunette[]={
    LD_NIGHT,C(0x45233c),C(0x984453),C(0xce6561),C(0xf09570),C(0xffc48a),
    C(0xfd746b),C(0xffe2a4),C(0x964556),C(0x6a2845),
    C(0x6389a1),C(0xff9566),C(0x6c3049),C(0x271833)
};
static const Color ld_pewter[]={
    LD_NIGHT,C(0x544c71),C(0x793548),C(0xaa5050),C(0xcb7255),C(0xf69e66),
    C(0xe56061),C(0xffeec7),C(0x9189a4),C(0x762440),
    C(0x8edfd5),C(0xffc881),C(0x54233b),C(0x322b4d)
};
static const char *const ld_dark[]={
"              ##   ###",
"          ####rr###rRR##",
"       ###rrrhhhhrrrhhRR#",
"     ##crrhhhrRRrhhhhhhhr#",
"   ##crhhhrRRrhhhhhhhhhnh#",
"  #crhhrrrhhhnnnhhrrrhnn#",
" #chhrhhhnnnhhndddhnnnd#",
" #rhhrhhnnnhndmssmmddsR#",
"#crhhrhnnhhdmsslllllllR#",
"#chhhhnnhhdmsssssllllll#",
"#hhhnnnhhhdmmmddmmmmmsl#",
"#hnnnhhhndmmsssssssssmm#",
" #nhhdmmdndmssssssssmms#",
" #nh#sllshddmmmmmmmmmssl#",
" #nh#sdmdhnmdmmmmssssslwR#",
" #nh#mdsshnhmssssssmslllww#",
"  #n#smddhnndmsbbblmssmmms#",
" #nhh#dmhnnhdmsbbbsmsdxxd#",
"  #nhh##nhrhdmmsssmddhnh#",
"   #nnnhhrhnhdmmdhhrrrrhh#",
"    #nxnhhhhnnhhrrrhnhhhh#",
"     #xnhhrhnhhnnndmmssm#",
"     #xdhnhrhhhhnhxddmml#",
"     #ddxhhhrhnhnnxxxxnh#",
"     #mdmxhnhrhhhhnnnhhh#",
"     #mssmdxhnnhhrrrrhnh#",
"     #mslsmmxxhnnnhhhhn#",
"     #msllssmddxnnhnnn#",
"     #msllssmmdxx#####",
"     #mssllssmmxx"};
static const char *const ld_silver[]={
"         ###   ##",
"      ###cww###ww###",
"    ##cwwwrrrwwwwwww##",
"   #cwwrrrrwwwrrrwwwww##",
"  #cwrhrwwrrrrhrrrhrwwRR#",
" #cwrhrrrhrhhhhhhrhhhh##",
"#crhrrhhhrnnxdddddxxn#",
"#chrrhhrnxdmmsslssmmsR#",
"#crrhhrnxmsslllllllllR#",
"#hrhhrhxdmssssmmsmssss#",
"#hrrhhnxddmmmmmmsmmssl#",
"#nhrhrxdmmmsddxxddmmslm#",
" #hrhhdmmdmsmddmssmmssl#",
" #rh#sllshmdmmmslllssslR#",
" #rh#sdmshhmdmmssssslllsR#",
" #hh#mdsshndmmmsbbmsmllslw#",
"  #h#smddhhrdmsbbblmmsssmm#",
"  #hr#dmhrrhdmsbbbsmmhxdd#",
"   #hhrhrhrrhmssmmddhrhr#",
"   #nrhrnhhrhhddhhrrwwrrh#",
"    #xhrhrrhhhrrrwwrrrrrh#",
"    #dxhhhrhrhhhnhxmmmmR#",
"    #dmxnhrrrrhhnnxdmmls#",
"    #dmmdhhrrhhrrhnnhrrh#",
"    #mmsmxhhrhrhrhhrhwrr#",
"    #mssmdxhhhrhrrhrrhrh#",
"    #mssmmmdhnhrhhrrhhn#",
"    #mslssmmdxnhhnnhhn#",
"    #msllssmddxxx#####",
"    #mssllssmmxx"};

/* Reflected glass catches a passing row of lanterns instead of a constant
   highlight. This gesture follows the head angle and fades between passes. */
static void ld_lens(int eye,int y,int d,int z,int tilt,int t){
    int u=eye-d*z, shine=(t+4*tilt+132)%105, w=4*z;
    stroke(eye-d*10*z,y-2*z,u-3*d*z,y-z,z,LD_NIGHT);
    rect(u-w-z,y-3*z,2*w+2*z,3*z,LD_NIGHT);
    rect(u-w,y,2*w,2*z,LD_NIGHT);
    rect(u-w+z,y+2*z,2*w-2*z,z/2,LD_NIGHT);
    rect(u-w,y-3*z+2,2*w,3*z,C(0x372341));
    rect(u-w+1,y-z,2*w-2,z,C(0x293453));
    rect(u-w+z,y,2*w-2*z,z,C(0x275778));
    line(u-w+z,y+z,u+w-z-1,y+z,LD_AZURE);
    int glint=u+d*((swell(shine,105,3)-2)*z+tilt/3);
    line(glint,y,glint+2*d*z,y-2*z,LD_FOAM);
    line(glint+d,y,glint+d*(2*z+1),y-2*z,AQUA);
    line(glint-2*d,y-z,glint+d*(z-2),y-2*z,JADE);
    line(u-w-1,y-3*z,u+w+1,y-3*z,LD_GILT);
    rect(u-w+1,y-3*z,2*z,1,MILK);
    if(shine<25)plot(u+d*(w-1),y-2*z,CREAM);
    plot(u-4*d*z,y-2*z,LD_GILT);
}
static void ld_face(int x,int y,int d,int guest,int z,int tilt,int tick,int speak,int shut){
    const Color *p=guest?ld_pewter:ld_brunette;
    const char *const *rows=guest?ld_silver:ld_dark;
    int phase=tick%103;
    int lids=shut?3:phase>=44&&phase<=51?(phase<48?phase-44:51-phase):0;
    int syllable=(tick+guest*13)%38;
    int jaw=speak&&syllable<32?swell(syllable,13,z)+swell(syllable+2,19,1):0;
    for(int j=0;j<30;j++){
        int shift=(20-j)*tilt/16;
        int yy=y+(j-14)*z+(j>21?jaw:0);
        for(int i=0;rows[j][i];){
            char c=rows[j][i];int first=i++;
            while(rows[j][i]==c)i++;
            if(c!=' '){
                int xx=x+d*((d>0?first:i)-12)*z+d*shift;
                int ink=c=='c'?10:c=='R'?11:c=='x'?12:c=='n'?13:ink_index(c);
                rect(xx,yy,(i-first)*z,z+(j==21?jaw:0),p[ink]);
            }
        }
    }
    int eye=x+d*(7*z+7*tilt/16);
    if(guest){
        int drop=lids*z/2,top=y-z+drop;
        int glance=swell(tick+53,87,2)-1;
        if(lids<3){
            rect(eye-2*z,top,4*z,2*z-drop,C(0xffe2ad));
            int pupil=eye+d*(z-1+glance);
            rect(pupil-z,top,z+1,2*z-drop,LD_NIGHT);
            plot(pupil-1,top+1,MILK);
            line(eye-d*2*z,top,eye-d*3*z,top-z,LD_NIGHT);
            line(eye-d*2*z,top,eye+d*2*z,top,LD_NIGHT);
        }else{
            line(eye-d*2*z,y,eye,y+1,LD_NIGHT);
            line(eye,y+1,eye+d*2*z,y-1,LD_NIGHT);
            line(eye-d*2*z,y+2,eye+d*z,y+2,p[LOW]);
        }
        int arch=speak?swell(tick,25,z):swell(tick,82,z/2);
        int brow=y-3*z-arch;
        stroke(eye-d*3*z,brow-z,eye+d*2*z,brow,z+1,p[13]);
        stroke(eye-d*3*z,brow-z-1,eye+d*2*z,brow-1,z,p[HAIR_LIGHT]);
        line(eye-d*3*z,brow-2*z,eye+d*z,brow-z-1,p[GLINT]);
        int stud=x-d*5*z;
        disk(stud,y+4*z,z+1,LD_NIGHT);disk(stud,y+4*z,z,BRASS);
        disk(stud,y+4*z,z/2,GOLD);plot(stud,y+4*z-1,MILK);
        int off=swell(tick+29,76,3)-1;
        line(stud,y+5*z,stud+off,y+7*z,BRASS);disk(stud+off,y+7*z,z/2,LD_FOAM);
    }else ld_lens(eye,y,d,z,tilt,tick);
    for(int j=0;j<3;++j){
        int q=eye-d*(j+1)*z;
        line(q,y+3*z,q+d,y+3*z-z/2,p[LIP]);
    }
    int lip=x+d*10*z,ly=y+7*z;
    int smile=swell(tick+35,110,z);
    line(lip-3*d*z,ly-smile,lip-d*z,ly,LD_NIGHT);
    rect(lip-2*z,ly,4*z,jaw+1,LD_NIGHT);
    if(jaw>=2)rect(lip-z,ly,2*z,1,CREAM);
    line(lip-d*z,ly+jaw+1,lip+d*z,ly+jaw+1,p[BLUSH]);
    line(lip,ly+jaw+1,lip+d*z,ly+jaw+1,p[LIGHT]);
}

/* Shoulder positions are interpolated separately from the waist so that
   breathing raises the collarbones while the feet and seat stay planted.
   A row of the torso is made of flat planes bounded by two rim strokes. */
static void ld_torso(int shoulder,int top,int hip,int z,int d,int guest,int t){
    const Color *p=guest?ld_pewter:ld_brunette;
    static const unsigned char back[] ={5,9,11,12,13,13,13,12,12,11,11,11,11,11,11,11,11,11,10,10,9};
    static const unsigned char front[]={5,7,9,10,11,12,12,12,12,12,13,13,14,14,14,13,13,12,11,10,9};
    int breath=swell(t,76,2);
    for(int j=0;j<21;j++){
        int center=shoulder+(hip-shoulder)*j/20;
        int l=back[j]*z,r=front[j]*z;
        if(j>6&&j<=16)r+=guest?-z:breath;
        int x=center-(d>0?l:r),y=top+j*z,w=l+r;
        rect(x,y,w,z,LD_NIGHT);
        rect(x+1,y,w-2,z,p[LOW]);
        int light=j<6?2:(j<14?3:4);
        int shadow=(j>15?5:4)*z;
        rect(x+(d>0?z:light),y,w-z-light,z,p[MID]);
        rect(x+(d>0?shadow:light+1),y,w-shadow-light-1,z,p[SKIN]);
        if(j>1&&j<7)rect(center+(d>0?0:-6*z),y,6*z,z,p[LIGHT]);
        if(j>7&&j<17)rect(center+(d>0?1:-5*z),y,(j==8||j==16?3:5)*z,z,p[LIGHT]);
        if(j>2&&j<14)rect(d>0?x+w-3:x+1,y,2,z,p[GLINT]);
        if(j<13)rect(d>0?x+1:x+w-2,y,1,z,p[10]);
    }
    int cx=shoulder+d*z;
    line(cx-7*d*z,top+z,cx,top+3*z,p[LOW]);
    line(cx,top+3*z,cx+5*d*z,top+z,p[LOW]);
    line(cx,top+4*z,cx+d*z,top+6*z,p[MID]);
    line(cx-5*d*z,top+7*z,cx+d*z,top+8*z,p[MID]);
    line(cx+d*z,top+8*z,cx+d*8*z,top+7*z,p[MID]);
    ld_oval(cx+d*5*z,top+6*z,z,z/2,p[BLUSH]);
    for(int k=0;k<5;k++){
        int x=shoulder-d*(8*z-k), y=top+z*(8+k*2);
        line(x,y,x+d*z,y-z,p[LOW]);
    }
}
static void ld_bust(int x,int y,int dir,int guest,int z,int lean,int t){
    const Color *p=guest?ld_pewter:ld_brunette;
    int v=y+10*z;
    ld_arm(x-3*dir*z,v,x-4*dir*z-lean,v+10*z,15*z,p);
    int chest=x-5*dir*z-lean,breathe=swell(t,67,3);
    ld_torso(chest,v+2*z-breathe,chest-dir*z,z,dir,guest,t);
}
static void ld_portrait(int t,int guest){
    int d=guest?-1:1,talk=t>=9&&t<56;
    int nod=swell(t+4,63,5)+ease(0,4,t-64,19);
    int x=(guest?171:87)+d*(ease(0,11,t,39)-ease(0,7,t-46,40));
    int y=74+nod,tilt=2+swell(t+36,72,3);
    int pan=d*ease(-8,10,t,90);
    ld_set(t,pan,0);
    ld_bust(x,y,d,guest,3,d*4,t);
    ld_face(x,y,d,guest,3,tilt,t,talk,0);
    const Color *p=guest?ld_pewter:ld_brunette;
    int lift=ease(0,45,t-6,36)-ease(0,19,t-54,35);
    int reach=ease(0,18,t-18,32);
    int hand=x+d*(34+reach),hy=157-lift;
    ld_bend(x-26*d,129,x+2*d,168,hand,hy,23,p);
    ld_palm(hand+4*d,hy-2,d,3-ease(0,3,t-18,28),p);
    /* The listener leans into the edge in silhouette after each line. */
    int near=(guest?3:253)+d*(3-ease(0,9,t-38,34)),sy=95+swell(t+7,88,4);
    ld_oval(near,sy+84,49,44,LD_NIGHT);
    ld_oval(near,sy+84,47,42,LD_MAUVE);
    ld_oval(near+d*5,sy+86,48,41,LD_COAL);
    ld_oval(near,sy,33,38,LD_NIGHT);
    ld_oval(near-d,sy,31,36,guest?LD_MAUVE:LD_AZURE);
    ld_oval(near+d*3,sy+3,33,37,guest?LD_COAL:LD_WASH);
    for(int i=0;i<4;i++){
        line(near-d*(19+i),sy-23+i*4,near-d*(10+i),sy-29+i*3,guest?WOOD:LD_TIDE);
    }
    ld_oval(near-25*d,sy+9,7,10,LD_NIGHT);ld_oval(near-25*d,sy+9,5,8,LD_MAUVE);
    if(guest){
        line(near-21*d,sy+2,near-35*d,sy-2,LD_GILT);
        rect(near-36*d,sy-2,3,8,LD_NIGHT);
    }else disk(near-27*d,sy+17,3,GOLD);
    ld_mist(t);
}
