/* Travel poses use the same pixel scale and skin ramp as the standing cels. */
static const char *const climbing_head[] = {
    "   #####",
    "  #rrhhh##",
    " #hrrrhhhh#",
    " #rrhhhrhh#",
    " #hhhrrhhh#",
    " #hrhhhhhh#",
    "#mhhhhhhhhh#",
    "#srhhhhhhhm#",
    " #dhhrhhhhd#",
    "  #ddhhhmd#",
    "   #mddsm#",
    "   #msssm#"
};

/* Skin at the nape and deltoids frames the cape. Its central pleat divides
   into two folds as the fabric widens over the back. */
static const char *const climbing_back[] = {
    "     #dmd#",
    "   ##msssm##",
    "  #lssmmdsll##",
    " #mswwrbbbrwsl#",
    "#msrbbbhhbbbmsm#",
    "#msbrbhrrhbrbsm#",
    " #hrbrbrbhbrbh#",
    "  #brbrbbhbrbh#",
    "  #brbrbbhhbrb#",
    "  #rbbrbbbhbrb#",
    " #brbbrbbbhbbr#",
    " #brbbrrbbhhbrb#",
    " #rbbrbrbbhhbrb#",
    "#brbbrbrbbbhbbr#",
    "#rbbrbbrbbbhbrbh#",
    "#rrbhbrrbbbhhrrh#",
    " ##h##hrrrrh#hb#",
    "      ##hh#  ##"
};

static const char *const rising_head[] = {
    "    ######",
    "  ##rrrhhh##",
    " #hrrrhhhrhh#",
    " #hrhhmmsssld#",
    " #hhmsslllsss#",
    " #hh##########",
    "#mh#wsh###ws##",
    "#sm#mmh#lsmh##",
    " #ms##mslsss#",
    " #dsshhhrhhh#",
    "  #dshhmsws#",
    "   #dmsssm#",
    "    #ddmm#"
};

static const char *const rising_chest[] = {
    "      ##ddd###",
    "   ###mssmsllm##",
    "  #mslllsmssslss#",
    " #slllsmssssllss#",
    "#msssmssmsmsmsssm#",
    "#msssssmmshsmsbsm#",
    "#dmssbssssmdsssm#",
    " #dmsssssmmmdmm#",
    "  #dmmmmmsmslsm#",
    "   #mssssmssls#",
    "   #mssllsssss#",
    "    #mssssmdsm#",
    "    #mmssssss#",
    "     #dmssmmd#",
    "      #ddmmd#"
};

static const char *const rising_hips[] = {
    "   dmmssslssm#",
    "  #msllsssssm#",
    " #mssllssmmss#",
    " #mmssssdsssm#",
    "  #mssmmssmm#",
    "   #mmdmssm#",
    "    #d#dmm#"
};

/* Outline both segments before laying in the lit plane so the elbow or knee
   stays a single silhouette as it bends. Coordinates are joint centers. */
static void travel_bend(int ax,int ay,int bx,int by,int cx,int cy,int width,Color plane) {
    stroke(ax,ay,bx,by,width,INK);
    stroke(bx,by,cx,cy,width-1,INK);
    stroke(ax,ay,bx,by,width-2,man_colors[LOW]);
    stroke(bx,by,cx,cy,width-3,man_colors[LOW]);
    stroke(ax,ay-1,bx,by-1,width-2,plane);
    stroke(bx,by-1,cx,cy-1,width-3,plane);
}

static void climbing_mandex(const GhState *s,int x,int y) {
    /* At phases 0..7 the sole stays on one rung while the body moves past
       it. In the second half the released foot clears the next rung. Playing
       the same path backwards preserves those contacts on a descent. */
    static const signed char foot_lift[] = {6,5,4,3,2,1,0,-1,0,1,3,5,7,7};
    static const signed char shift[] = {0,-1,-1,-1,-1,-1,0,0,1,1,1,1,1,0};
    static const Color cape_colors[] = {
        INK,WINE,C(0x975754),C(0xc78269),C(0xe8a682),C(0xffcc9e),
        RED,PINK,VERMILION,WINE
    };
    const Color *p=man_colors;
    int phase=(GH_GROUND-s->y)%14;
    int hip=x+shift[phase], chest=x-shift[phase];
    for(int i=0;i<2;++i) {
        int side=i?1:-1, leg_phase=(phase+7*i)%14;
        int lift=foot_lift[leg_phase], foot_x=x+(i?4:-2);
        int knee_x=hip+side*(5+(lift+1)/4);
        int knee_y=y-6-(lift+1)/2;
        travel_bend(hip+side*3,y-12,knee_x,knee_y,foot_x,y-lift-2,6,p[MID]);
        rect(knee_x-1,knee_y-2,2,2,p[SKIN]);
        rect(foot_x-2,y-lift-3,5,4,INK);
        rect(foot_x-1,y-lift-3,3,3,WOOD);
        rect(foot_x-1,y-lift-3,3,1,BRASS);
    }
    rect(hip-6,y-13,13,5,WINE); rect(hip-5,y-12,11,3,RED);
    rect(hip-5,y-10,4,2,VERMILION); rect(hip+2,y-10,3,2,RED);
    for(int i=0;i<2;++i) {
        int side=i?1:-1, lift=foot_lift[(phase+7*(1-i))%14];
        int grip_x=x+(i?6:-3), grip_y=y-lift-35;
        /* At the roof both palms press down on the lip, then release it. */
        if(grip_y<GH_ROOF-3) grip_y=GH_ROOF-3;
        if(grip_y>y-13) grip_y=y-13;
        int elbow_x=chest+side*(8+(grip_y-(y-41))/7);
        int elbow_y=(y-25+grip_y)/2+2;
        travel_bend(chest+side*6,y-24,elbow_x,elbow_y,grip_x,grip_y,5,p[SKIN]);
        rect(elbow_x-1,elbow_y-2,2,1,p[LIGHT]);
        brush(grip_x,grip_y,5,INK); rect(grip_x-1,grip_y-2,3,3,p[SKIN]);
        rect(grip_x-1,grip_y-2,2,1,p[LIGHT]); plot(grip_x+side*2,grip_y,p[MID]);
    }
    /* Cloth follows the hips a beat behind the shoulders. */
    for(int j=0;j<18;++j) {
        int hem=(hip-chest)*j/17;
        cel(chest-8+hem,y-27+j,1,&climbing_back[j],1,cape_colors);
    }
    cel(chest-5,y-37,1,climbing_head,12,p);
}

static void rising_mandex(const GhState *s,int x,int y) {
    const Color *p=man_colors;
    int rise=GH_GROUND-s->y;
    int spread=ease(0,7,rise,18)-ease(0,4,rise-44,18);
    int crest=ease(0,6,rise-40,20);
    int sway=swell(rise,30,3);
    int hip=x-2, chest=x+1+sway/2;
    int tuck=ease(0,4,rise,20)-ease(0,4,rise-40,22);
    int far_knee=hip+5+crest, far_y=y-6-crest/2-tuck;
    int far_toe=hip+1+crest, far_toe_y=y-2-tuck;
    int near_knee=hip-6-sway, near_y=y-8-sway+ease(3,0,rise,16);
    int near_toe=hip-5-sway*2, toe_y=y-1-sway/2;

    travel_bend(hip+3,y-13,far_knee,far_y,far_toe,far_toe_y,6,p[MID]);
    stroke(far_toe,far_toe_y,far_toe+3,far_toe_y+1,3,p[MID]);
    plot(far_toe+3,far_toe_y,p[SKIN]);

    /* The far palm rises toward the balcony while the near palm rides out
       and down against the current. Both arms clear the torso in silhouette. */
    int shoulder_y=y-24;
    int far_hand=chest+10+spread/2+crest, far_hand_y=y-20-spread-crest;
    int far_elbow=chest+10+spread/2, far_elbow_y=y-17-spread/2-crest;
    travel_bend(chest+5,shoulder_y,far_elbow,far_elbow_y,far_hand,far_hand_y,5,p[MID]);
    hand_at(far_hand,far_hand_y,p[SKIN],p[LIGHT]);
    plot(far_hand+2,far_hand_y-3,p[LIGHT]);

    cel(chest-9,y-27,1,rising_chest,15,p);
    cel(hip-7,y-15,1,rising_hips,7,p);
    travel_bend(hip-2,y-12,near_knee,near_y,near_toe,toe_y-2,6,p[SKIN]);
    rect(near_knee-1,near_y-2,3,2,p[LIGHT]);
    stroke(near_toe,toe_y-2,near_toe+3,toe_y,3,p[SKIN]);
    rect(near_toe+2,toe_y-1,2,1,p[LIGHT]);
    if(!s->bath_bare) {
        Color linen=C(0xd7c6ab);
        rect(hip-5,y-14,14,7,INK); rect(hip-5,y-14,13,6,linen);
        rect(hip-5,y-14,13,1,MILK); rect(hip-5,y-9,13,1,TEAL);
        line(hip+3,y-13,hip+6,y-10,STONE); rect(hip+5,y-13,3,2,MILK);
        int hem=hip+8+spread/3;
        for(int j=0;j<5;++j)
            rect(hip+6+(hem-hip-6)*j/4,y-12+j,3,1,j==4?JADE:MILK);
    }
    cel(chest-5,y-38+crest/4,1,rising_head,13,p);
    int elbow=chest-10-spread/2, elbow_y=y-20-spread/2+sway;
    int palm=elbow-2-spread/2, palm_y=elbow_y+4-spread/2+crest/3;
    travel_bend(chest-6,shoulder_y,elbow,elbow_y,palm,palm_y,5,p[SKIN]);
    rect(chest-7,shoulder_y-2,3,1,p[LIGHT]);
    rect(elbow-1,elbow_y-2,2,1,p[LIGHT]);
    hand_at(palm,palm_y,p[SKIN],p[LIGHT]);
    plot(palm-3,palm_y+1,p[LOW]);
}

static int travel_pose(const GhState *s,int x,int y) {
    if(s->mode==GH_CLIMB) climbing_mandex(s,x,y);
    else if(s->mode==GH_STEAM) rising_mandex(s,x,y);
    else return 0;
    return 1;
}
