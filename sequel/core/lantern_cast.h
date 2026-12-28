/* Profiles for both sizes of shot. Columns are anchored to the ear,
   with independently drawn lenses, eyes, jaw, and a clipped lower lip.
   Right-facing master art mirrored for the silver-haired bather. */
static const char *const ld_dark[]={
"           #######",
"       ####rrrrrrh##",
"     ##hrrrhhhrrrhhr##",
"    #hrrrhhhhhhhhrhhhr#",
"   #hrrhhhhhhrrhhhhhrrh#",
"  #hrhhhrrhhdmmhhrrhhhd#",
" #hrhhrrhhdmmssmdhhhhdd#",
" #hhhrhhhdmssllllsmmmms#",
" #hhrhhhdmmssllllllllss#",
" #rhhhhhdmssllllssssssm#",
" #hhhhdhmsssssmmmmmmmms#",
"  #hhhdmmssssssssssssss#",
"  #hhh####dddddddddddd##",
"  #hh#mmsm#ddmsssssmmmms#",
"  #hh#msdmhdmsssssmmssssl#",
"  #hh#mmdmhdmssssssmssllsl#",
"   #h#dmmdhmmsssbbbmssssmm#",
"   #hh#ddhhmmssbbbbssmdd##",
"    #hhhhhhdmsssmmmssmms#",
"     #dhhhrhdmssdhhhhhhh#",
"     #dmhrrhhddhhhrhhhhhd#",
"     #dmmhhrrhhhhddmsssm#",
"     #dmssdhhhrhhddmssmm#",
"     #dmssmdhhrhhhdmmmmh#",
"     dmmsssmddhhhrhhrrhh#",
"     dmmsssssmdhhhhhhrrh#",
"     dmsssslsmddhhhhhhh#",
"     dmsssslsmmdd######",
"     dmsssssmmmdd"};
static const char *const ld_silver[]={
"        ##   ####",
"      ##rw###rwwr##",
"    ##rwwwwrrrwwwwr##",
"   #rwwwrrrrrwwrrrrwr#",
"  #rwwrrhhhhrrrhhhrrww#",
" #rwrhhrrrhhhhddddhhrrr#",
" #rrhhrrhhhddmssssmddhh#",
"#rwrhrrrhdmmssllllllssm#",
"#rrhrrrhdmsssllllssssss#",
"#rhrrrhhdmssssssmmmslls#",
"#hhrrhhdmmsssshrrrrrhhm#",
" #hrrhhdmmssshhhrhhhhdm#",
" #hrhhddmmsssdmmmsmmsss#",
" #hrh#mmsmhdmsssssssmmss#",
" #hrh#msdmhdmsssssmmmsssl#",
" #hrh#mmdmhdmmsssbbmssllsl#",
"  #rh#dmmdhmmssbbbbmssssmm#",
"  #hrh#ddrhdmssbbbbssmdd##",
"   #hrhhrhrhdmsssmmdhhhs#",
"    #hhrhrhrhmdmhhrrrrrh#",
"    #dhhrhrrhhhhhrrwwrrrh#",
"    #dmhhrrhrrhhhddmsssm#",
"    #dmmhrhhrhhrhddsssmh#",
"    #dmssdhrrhrhhhdmmhhh#",
"    #dmssmdhhrrhhrrhrrrh#",
"    #dmsssmdhhrhrrhrrrhh#",
"    dmssssmmddhhhhrrrrh#",
"    dmssssssmddhhhhhhh#",
"    dmsssssmmmdd######"};
static void ld_face(int x,int y,int d,int guest,int z,int tilt,int tick,int speak,int shut){
    const Color *p=guest?lover_colors:man_colors;
    const char *const *rows=guest?ld_silver:ld_dark;
    int phase=tick%103;
    int lids=shut?3:phase>=44&&phase<=51?(phase<48?phase-44:51-phase):0;
    int jaw=speak?swell(tick,13,2)+swell(tick+5,21,1):0;
    for(int j=0;j<29;j++){
        int shift=(20-j)*tilt/16;
        int yy=y+(j-14)*z+(j>21?jaw:0);
        for(int i=0;rows[j][i];){
            char c=rows[j][i];int first=i++;
            while(rows[j][i]==c)i++;
            if(c!=' '){
                int xx=x+d*((d>0?first:i)-12)*z+d*shift;
                rect(xx,yy,(i-first)*z,z+(j==21?jaw:0),p[ink_index(c)]);
            }
        }
    }
    int eye=x+d*(7*z+7*tilt/16);
    if(guest){
        int drop=lids*z/3;
        rect(eye-2*z,y-z+drop,4*z,2*z-drop,p[GLINT]);
        rect(eye-z/2+d*z/2,y-z+drop,z,2*z-drop,INK);
        if(lids<2)plot(eye+d*z/2,y-z+1,p[GLINT]);
        line(eye-2*z,y-z+drop,eye+2*z,y-z+drop,INK);
        if(lids==3)rect(eye-2*z,y,4*z,z,p[LOW]);
        int arch=speak?swell(tick,25,z):0;
        stroke(eye-d*3*z,y-3*z-arch,eye+d*z,y-4*z-arch,z,p[HAIR_LIGHT]);
        disk(x-d*5*z,y+4*z,z,BRASS);disk(x-d*5*z,y+4*z,z/2,GOLD);plot(x-d*5*z,y+4*z-1,MILK);
    }else{
        int u=eye-d*z,glint=(tick/3)%(11*z);
        stroke(x-d*3*z,y-2*z,u,y-z,z,INK);
        rect(u-4*z,y-3*z,9*z,4*z,INK);rect(u-3*z,y+z,7*z,z,INK);
        rect(u-3*z+1,y-3*z+1,7*z-1,3*z-1,C(0x243046));
        line(u-2*z,y,u+2*z,y,TEAL);
        if(glint<5*z) {
            line(u-3*z+glint,y-z,u-z+glint,y-3*z,JADE);
            line(u-3*z+glint,y-z+1,u-2*z+glint,y-2*z+1,AQUA);
        }
        line(u-4*z,y-3*z,u+4*z,y-3*z,BRASS);
    }
    int lip=x+d*10*z,ly=y+7*z;
    line(lip-3*d*z,ly-z,lip,ly,p[LIP]);
    rect(lip-2*z,ly,4*z,jaw+1,WINE);
    if(jaw>=2)rect(lip-z,ly,2*z,1,CREAM);
    line(lip-d*z,ly+jaw+1,lip+d*z,ly+jaw+1,p[BLUSH]);
}
static void ld_bust(int x,int y,int dir,int guest,int z,int lean,int t){
    const Color *p=guest?lover_colors:man_colors;
    int v=y+10*z;
    ld_arm(x-3*dir*z,v,x-4*dir*z-lean,v+10*z,16*z,p);
    int chest=x-7*dir*z-lean,breathe=swell(t,67,3);
    nov_close_cel(chest-11*z,v+4*z-breathe,nov_chest_close,19,z,lean,1,p);
    line(chest-5*z,v+6*z,chest,v+7*z,p[MID]);
    line(chest,v+7*z,chest+5*z,v+6*z,p[MID]);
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
    const Color *p=guest?lover_colors:man_colors;
    int lift=ease(0,45,t-6,36)-ease(0,19,t-54,35);
    int reach=ease(0,18,t-18,32);
    int hand=x+d*(34+reach),hy=157-lift;
    ld_bend(x-15*d,131,x+7*d,167,hand,hy,23,p);
    ld_palm(hand+4*d,hy-2,d,3-ease(0,3,t-18,28),p);
    /* Reverse eyeline with the listener in the foreground, only the nape
       and the back of the shoulder crossing the opposite edge of the shot. */
    int near=guest?5:251,sy=91+swell(t+7,88,4);
    ld_oval(near,sy+79,51,45,INK);ld_oval(near,sy+79,49,43,guest?man_colors[LOW]:lover_colors[LOW]);
    nov_close_cel(near-38,sy-20,nov_nape_face,15,4,0,0,guest?man_colors:lover_colors);
    ld_mist(t);
}

