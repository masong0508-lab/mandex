/* The district cast wear distinctive work clothes in medium close-ups.
   All drawing uses the shared RGB555 surface, without an extra buffer. */
typedef struct {Color skin,light,shadow,hair,hairlight,coat,collar;int style;} GhCineLook;
static const GhCineLook cine_looks[GH_CINE_COUNT]={
    {C(0xd89368),C(0xf3ba85),C(0x95534b),C(0x51312b),C(0x925b3c),WINE,RED,3},
    {BRASS,GOLD,RUST,INK,WOOD,TEAL,JADE,0},
    {C(0xb58066),C(0xe0ac83),C(0x80504a),C(0x59525a),STONE,TEAL,BRASS,2},
    {C(0xb98061),C(0xe3ac7d),C(0x795044),C(0x302529),C(0x59423c),C(0x454c55),JADE,3},
    {C(0xe1a887),C(0xf1ca9a),C(0x99625f),C(0x835347),C(0xb27553),C(0x36596e),AQUA,1},
    {C(0xc49578),C(0xe8bb8d),C(0x845f52),C(0x342d38),C(0x655264),C(0x444d66),LILAC,4},
    {C(0xab7458),C(0xdca37a),C(0x714940),C(0x352a31),C(0x664b43),C(0x4e575e),GOLD,2},
    {C(0x99624d),C(0xd2936a),C(0x673f40),C(0x292733),C(0x554252),C(0x335b60),JADE,1},
    {C(0xc58d6b),C(0xe6ae7c),C(0x884a40),C(0x674538),C(0xa66c4a),C(0x5d3837),RUST,3},
    {C(0xe3b08d),C(0xffd5ab),C(0xa96d5b),C(0x4d362c),C(0x936c45),C(0x416052),JADE,5},
    {C(0xb37a68),C(0xe2ab8a),C(0x875350),C(0x4f465e),C(0x82738c),C(0x4c4162),LILAC,4},
    {C(0xd2a082),C(0xf2c49a),C(0x96645a),C(0x68616b),C(0xb5a7a1),C(0xbdb3a1),WINE,6}
};

/* Draw relative to the bridge of the nose. Mirroring the entire local
   space keeps the hands, eyeline, highlights and silhouettes aligned. */
typedef struct { int x,y,f; } CineAnchor;
static void cine_band(CineAnchor a,int l,int y,int r,int h,Color color){
    rect(a.x+(a.f>0?l:-r),a.y+y,r-l+1,h,color);
}
static void cine_line(CineAnchor a,int x,int y,int u,int v,Color color){
    line(a.x+x*a.f,a.y+y,a.x+u*a.f,a.y+v,color);
}
static void cine_round(CineAnchor a,int x,int y,int r,Color color){
    disk(a.x+x*a.f,a.y+y,r,color);
}
static void cine_ink(CineAnchor a,int x,int y,int u,int v,int w,Color c){
    stroke(a.x+x*a.f,a.y+y,a.x+u*a.f,a.y+v,w,c);
}
static void cine_lips(CineAnchor a,int x,int y,int mouth,int smile,Color shadow){
    if(!mouth){
        cine_line(a,x-5,y-1,x-1,y+smile,INK);
        cine_line(a,x-1,y+smile,x+5,y,INK);
        cine_line(a,x-2,y+2+smile,x+2,y+2,shadow);
    }else if(mouth==2){
        cine_round(a,x+1,y,4,shadow);cine_round(a,x+1,y,3,INK);
        cine_band(a,x,y+1,x+2,1,ROSE);
    }else{
        int w=mouth==3?5:6,h=mouth==3?5:3;
        cine_band(a,x-w,y-1,x+w,h,INK);
        cine_band(a,x-w+1,y-2,x+w-2,h+2,INK);
        cine_band(a,x-w+1,y-1,x+w-1,1,MILK);
        if(mouth==3)cine_band(a,x-2,y+2,x+2,1,ROSE);
    }
}

static void cine_eyes(CineAnchor a,const GhCineLook *p,int role,GhCinePose q){
    int shades=role==GH_CINE_MANDEX;
    int specs=p->style==4||shades;
    int y=q.nod/2;
    for(int i=0;i<2;++i){
        int x=i?12:-5,w=i?4:5;
        int tilt=q.brow>2?(i?-1:1):0;
        int brow=y-8-(i?q.brow/2:q.brow);
        cine_ink(a,x-w,brow+tilt,x+1,brow-1,3,p->hair);
        cine_ink(a,x,brow-1,x+w,brow-tilt,2,p->hair);
        if(shades){
            cine_band(a,x-w-2,y-4,x+w+2,7,INK);
            cine_band(a,x-w-1,y+3,x+w+1,2,INK);
            cine_band(a,x-w+1,y+5,x+w-1,1,INK);
            cine_band(a,x-w,y-2,x+w,5,C(0x422d48));
            cine_band(a,x-w+1,y+3,x+w-1,1,TWILIGHT);
            int shine=(q.phase+9*i)%72;
            int dx=shine>=45?1:shine*(w*2-4)/45;
            cine_ink(a,x-w+3+dx,y-2,x-w+dx,y+1,2,shine>=45?LILAC:MILK);
            cine_line(a,x-w+5+dx,y-2,x-w+4+dx,y-1,AQUA);
        }else{
            int h=q.blink==2?0:q.blink?1:3;
            if(h){
                cine_band(a,x-w+1,y-h+1,x+w-1,h*2,CREAM);
                cine_band(a,x-w,y,x+w,h,MILK);
                int pupil=x+q.gaze*2-1;
                cine_band(a,pupil-2,y-h+1,pupil+2,h*2,INK);
                cine_band(a,pupil,y-h+1,pupil+1,1,MILK);
                cine_band(a,pupil-1,y+h,pupil+1,1,p->hairlight);
            }
            cine_ink(a,x-w,y-h+1,x,y-h,2,INK);
            cine_ink(a,x,y-h,x+w,y-h+1,2,INK);
            cine_line(a,x-w+2,y+h+1,x+2,y+h+1,p->shadow);
        }
        if(specs&&!shades){
            Color metal=role==GH_CINE_KIT?AQUA:GOLD;
            cine_band(a,x-w-1,y-5,x+w+1,1,metal);
            cine_band(a,x-w-1,y+5,x+w+1,1,BRASS);
            for(int j=-1;j<=1;j+=2)cine_band(a,x+j*(w+1),y-4,x+j*(w+1),9,BRASS);
            cine_line(a,x-w,y-3,x-w+1,y-4,MILK);
        }
    }
    if(specs){
        cine_ink(a,-20,y-4,-11,y-3,2,shades?INK:BRASS);
        cine_ink(a,1,y-3,7,y-3,2,shades?INK:BRASS);
    }
}

static void cine_hair(CineAnchor a,const GhCineLook *p,int role){
    Color hair=p->hair,light=p->hairlight;
    int tuft=role==GH_CINE_MANDEX||role==GH_CINE_RAFE||role==GH_CINE_KIT;
    cine_round(a,-18,-13,11,INK);
    cine_round(a,-16,-20,10,INK);
    cine_round(a,-5,-22,11,INK);
    cine_round(a,7,-21,10,INK);
    cine_round(a,14,-19,7,INK);
    cine_round(a,-18,-13,9,hair);
    cine_round(a,-16,-20,8,hair);
    cine_round(a,-5,-22,9,hair);
    cine_round(a,7,-21,8,hair);
    cine_round(a,14,-19,5,hair);
    cine_ink(a,-18,-19,-16,0,7,hair);
    cine_ink(a,-16,-14,-5,-19,5,hair);
    if(tuft){
        cine_ink(a,-9,-24,14,-27,10,INK);
        cine_ink(a,-9,-23,14,-26,8,hair);
        cine_ink(a,-3,-25,12,-28,2,light);
        cine_line(a,-3,-28,5,-29,p->collar);
        cine_ink(a,14,-25,9,-18,4,hair);
    }
    if(p->style==1||p->style==5){
        cine_round(a,-24,-20,9,INK);cine_round(a,-24,-20,7,hair);
        cine_line(a,-29,-22,-25,-25,light);
        cine_ink(a,-25,-12,-16,-20,3,p->collar);
        cine_ink(a,16,-21,4,-19,5,hair);
        cine_line(a,13,-18,2,-16,light);
        if(role==GH_CINE_IVY){
            cine_round(a,-19,-20,5,WINE);cine_round(a,-21,-19,3,RED);
            cine_round(a,-17,-22,3,VERMILION);cine_round(a,-19,-20,2,GOLD);
        }
    }
    cine_line(a,-24,-13,-20,-19,light);
    cine_line(a,-19,-20,-11,-24,light);
    cine_line(a,-21,-16,-12,-22,light);
    if(p->style==2){
        cine_band(a,-25,-29,18,14,INK);
        cine_band(a,-23,-28,16,11,p->coat);
        cine_band(a,-23,-25,16,5,p->collar);
        cine_band(a,-18,-19,24,5,INK);
        cine_band(a,-16,-18,22,2,SLATE);
        cine_round(a,6,-24,4,INK);cine_round(a,6,-24,3,GOLD);
        cine_round(a,5,-25,1,MILK);
    }else if(p->style==6){
        for(int rim=0;rim<=1;++rim)for(int j=-1;j<=1;++j){
            int y=j?-26:-30;
            cine_round(a,-2+j*14,y,11-rim*2,rim?p->coat:INK);
            if(rim)cine_round(a,1+j*14,y-2,6,MILK);
        }
        cine_band(a,-21,-25,18,12,INK);cine_band(a,-19,-25,16,10,p->coat);
        cine_band(a,-13,-24,16,7,MILK);cine_band(a,-18,-18,16,2,p->collar);
    }
}

static void cine_head(CineAnchor a,const GhCineLook *p,int role,GhCinePose q){
    int broad=role==GH_CINE_MANDEX||p->style==3||role==GH_CINE_FOREMAN;
    int jaw=(q.mouth==3||q.mouth==2)?2:q.mouth;
    cine_round(a,-2,-2,25,INK);
    cine_round(a,4,10+jaw,15+broad,INK);
    cine_band(a,-16,0,21,14,INK);
    cine_round(a,-2,-2,23,p->shadow);
    cine_round(a,4,-3,18,p->skin);
    cine_round(a,6,10+jaw,13+broad,p->skin);
    cine_band(a,-10,0,19,15,p->skin);
    cine_round(a,6,-6,14,p->light);
    cine_round(a,14,2,6,p->light);
    cine_round(a,-7,1,9,p->skin);
    cine_ink(a,-13,7,-7,10,3,p->shadow);
    cine_ink(a,6,20+jaw,12,18+jaw,2,p->light);
    cine_hair(a,p,role);
    cine_round(a,-21,3,7,INK);cine_round(a,-21,3,5,p->skin);
    cine_ink(a,-23,3,-20,1,3,p->shadow);cine_round(a,-22,5,2,p->skin);
    if(p->style==1||p->style==5||role==GH_CINE_KIT){
        cine_round(a,-22,9,3,INK);cine_round(a,-22,9,2,GOLD);
        cine_round(a,-22,8,1,MILK);
    }
    if(p->style==3 || role==GH_CINE_FOREMAN){
        int beard=role!=GH_CINE_MANDEX;
        cine_ink(a,-14,1,-12,11+beard*4,5,p->hair);
        cine_ink(a,-12,10,-4,16,5,p->hair);
        if(beard){
            cine_ink(a,-10,13,-1,21+jaw,8,p->hair);
            cine_ink(a,-2,21+jaw,11,22+jaw,9,p->hair);
            cine_ink(a,11,22+jaw,17,16+jaw,7,p->hair);
            cine_line(a,-4,19+jaw,0,22+jaw,p->hairlight);
            cine_line(a,3,22+jaw,6,23+jaw,p->hairlight);
        }
    }
    cine_ink(a,4,0,6,7,3,p->shadow);
    cine_ink(a,7,0,11,6,4,p->light);
    cine_line(a,4,7,9,8,p->shadow);cine_line(a,9,8,12,6,p->shadow);
    cine_ink(a,8,3,10,5,2,CREAM);
    cine_eyes(a,p,role,q);
    if(p->style==3 || role==GH_CINE_CROWN){
        cine_ink(a,-4,12,6,10,4,p->hair);
        cine_ink(a,8,10,16,12,4,p->hair);
        cine_line(a,-3,11,4,10,p->hairlight);
    }
    cine_lips(a,7,14,q.mouth,q.brow>0||role==GH_CINE_RAFE,p->shadow);
}

static void cine_hand(CineAnchor a,const GhCineLook *p,GhCinePose q){
    int lift=q.gesture,heart=q.hand==GH_CINE_HEART;
    int ex=31-lift/5,ey=25-lift/3;
    int wx=heart?34-9*lift/10:34+lift/2;
    int wy=35-37*lift/20;
    cine_ink(a,21,4,ex,ey,19,INK);cine_ink(a,21,4,ex,ey,15,p->coat);
    cine_ink(a,ex,ey,wx,wy,16,INK);cine_ink(a,ex,ey,wx,wy,12,p->coat);
    cine_ink(a,wx,wy+3,wx,wy+1,13,p->collar);
    if(lift<3)return;
    cine_round(a,wx,wy-4,8,INK);cine_round(a,wx,wy-4,6,p->shadow);
    cine_round(a,wx+1,wy-5,5,p->skin);
    if(q.hand==GH_CINE_PALM||heart){
        int side=heart?-1:1;
        for(int j=0;j<3;++j){
            int y=wy-7+j*3;
            int reach=wx+side*(10-j+lift/6);
            cine_ink(a,wx+side*3,y,reach,y-2,4,p->shadow);
            cine_ink(a,wx+side*3,y-1,reach,y-3,2,j?p->skin:p->light);
        }
        cine_ink(a,wx-3*side,wy-5,wx-6*side,wy-11,4,p->skin);
        cine_ink(a,wx-4*side,wy-7,wx-7*side,wy-11,2,p->light);
    }else{
        if(q.hand==GH_CINE_POINT&&lift>=6){
            cine_ink(a,wx+3,wy-7,wx+14,wy-8-lift/4,6,INK);
            cine_ink(a,wx+2,wy-7,wx+14,wy-8-lift/4,4,p->skin);
            cine_line(a,wx+3,wy-9,wx+14,wy-9-lift/4,p->light);
        }
        for(int j=0;j<3;++j){
            cine_band(a,wx+1,wy-7+j*3,wx+5,1,p->shadow);
            cine_band(a,wx+3,wy-8+j*3,wx+5,1,p->light);
        }
        cine_ink(a,wx-4,wy-7,wx+1,wy-5,4,p->skin);
        cine_line(a,wx-4,wy-9,wx+1,wy-7,p->light);
    }
}

static void cine_actor(int cx,int role,GhCinePose q,Color trim){
    const GhCineLook *p=&cine_looks[role];
    int f=q.facing;
    CineAnchor a={cx+f*q.lean/2,109+q.bob,f};
    if(p->style==1||p->style==5){
        cine_round(a,-23,-21,13,INK);cine_round(a,-23,-21,11,p->hair);
        cine_ink(a,-24,-22,-28,-9,12,p->hair);
        cine_line(a,-31,-23,-33,-9,p->hairlight);
    }
    cine_ink(a,-24,16,19,16,43,INK);
    cine_ink(a,-25,13,-11,4,30,INK);
    cine_ink(a,-24,16,19,16,39,p->coat);
    cine_ink(a,-25,13,-11,4,26,p->coat);
    cine_line(a,-36,14,-20,-3,p->collar);
    cine_line(a,-35,14,-25,9,SLATE);
    cine_ink(a,-31,19,-29,29,3,DEEP);
    cine_ink(a,-21,5,-15,-6,8,INK);
    cine_ink(a,-20,5,-15,-5,6,p->collar);
    cine_ink(a,-3,-19,-3,2,24,INK);
    cine_ink(a,-3,-19,-3,2,20,p->shadow);
    cine_ink(a,1,-12,2,2,11,p->skin);
    cine_ink(a,-16,-4,6,11,8,INK);cine_ink(a,7,11,16,-3,8,INK);
    cine_ink(a,-16,-4,6,11,5,p->collar);cine_ink(a,7,11,16,-3,5,p->collar);
    cine_line(a,-18,-4,3,10,trim);
    cine_ink(a,6,15,5,33,4,DEEP);
    for(int i=0;i<2;++i)cine_round(a,5,18+i*8,1,GOLD);
    cine_round(a,-17,10,5,INK);cine_round(a,-17,10,4,BRASS);
    cine_round(a,-17,10,3,trim);cine_line(a,-19,10,-17,8,MILK);
    CineAnchor head={cx+f*q.lean,75+q.bob+q.nod,f};
    cine_head(head,p,role,q);
    cine_hand(a,p,q);
}

/* The pot tilts its lid and breathes through three independent curls
   of steam. The first wink lands before the response. */
static void cine_stew(int cx,GhCinePose q,int tick,int beat){
    /* A solid plinth keeps the pot grounded while the lid dances. */
    rect(cx-37,124,75,9,INK);rect(cx-35,126,71,3,BRASS);
    rect(cx-32,126,64,2,GOLD);rect(cx-26,126,52,2,WOOD);
    CineAnchor a={cx-q.lean,85+q.bob+q.nod,-1};
    int lift=3+q.gesture/2+gh_support_wave(tick%24,24,3);
    for(int i=0;i<3;++i){
        int t=(tick+16*i)%48;
        int x=(i-1)*13+gh_support_wave(t,48,5)-2;
        int y=-14-t/2;
        cine_line(a,x,y,x+3,y-5,LILAC);
        cine_line(a,x+3,y-5,x,y-10,t>31?LILAC:CREAM);
    }
    for(int side=-1;side<=1;side+=2){
        cine_round(a,side*34,10,12,INK);cine_round(a,side*34,10,10,BRASS);
        cine_round(a,side*34,10,6,INK);cine_line(a,side*34,1,side*40,4,GOLD);
    }
    cine_round(a,0,13,30,INK);cine_band(a,-31,0,31,19,INK);
    cine_round(a,0,13,28,WOOD);cine_band(a,-29,0,29,19,WOOD);
    cine_round(a,4,12,25,BRASS);cine_band(a,-20,0,28,16,BRASS);
    cine_round(a,7,12,21,GOLD);cine_band(a,-7,0,27,15,GOLD);
    cine_ink(a,-22,10,-21,22,3,RUST);cine_line(a,27,7,26,16,MILK);
    cine_band(a,-35,-4,35,9,INK);cine_band(a,-33,-3,33,5,BRASS);
    cine_band(a,-29,-2,29,2,WINE);cine_band(a,-8,1,33,1,CREAM);
    for(int i=0;i<4;++i){
        int t=(tick+8*i)%32;
        int h=gh_support_wave(t,32,5);
        cine_round(a,-17+i*11,-2-h,2,i&1?RED:JADE);
    }
    for(int i=0;i<2;++i){
        int x=-7+i*21;
        if(q.blink==2||(beat==0&&i==0&&q.phase>16&&q.phase<48)){
            cine_ink(a,x-5,14,x,11,3,INK);cine_ink(a,x,11,x+5,14,3,INK);
        }else{
            cine_round(a,x,13,7,INK);cine_round(a,x,13,5,MILK);
            cine_round(a,x+q.gaze+1,13,3,INK);cine_round(a,x+1,11,1,MILK);
        }
        cine_ink(a,x-4,5,x+4,4-q.brow/2,2,WOOD);
    }
    cine_lips(a,5,26,q.mouth,1,BRASS);
    int y=-6-lift;
    cine_round(a,3,y-13,6,INK);cine_round(a,3,y-13,4,GOLD);
    cine_ink(a,-17,y-5,20,y-8,10,INK);
    cine_ink(a,-17,y-5,20,y-8,6,TEAL);
    cine_ink(a,-32,y+2,33,y-3,7,INK);
    cine_ink(a,-32,y+2,33,y-3,3,JADE);
    cine_line(a,2,y-2,32,y-5,AQUA);
}

static void cinema_speaker(int role,int tick,int duration,Color trim,int beat){
    GhCinePose q=gh_cine_act(role,tick,duration,beat,1,0);
    cine_actor(203,role,q,trim);
}

/* Keep the eyeline across lines and hold both actors in the same
   physical space. Only the current speaker articulates the words. */
static void cinema_chapter(int chapter,int beat,int local,Color trim){
    GhChapterBeat line=gh_chapter_beat(chapter,beat);
    int role=gh_cine_role(line.speaker);
    int other=role;
    if(role==GH_CINE_MANDEX){
        int i=beat-1;
        while(i>=0&&other==GH_CINE_MANDEX)
            other=gh_cine_role(gh_chapter_beat(chapter,i--).speaker);
        if(other==GH_CINE_MANDEX)other=GH_CINE_STEW;
    }
    GhCinePose lead=gh_cine_act(GH_CINE_MANDEX,local,GH_CHAPTER_BEAT,beat,role==GH_CINE_MANDEX,line.line);
    GhCinePose reply=gh_cine_act(other,local,GH_CHAPTER_BEAT,beat,role==other,line.line);
    cine_actor(48,GH_CINE_MANDEX,lead,trim);
    if(other==GH_CINE_STEW)cine_stew(200,reply,beat*GH_CHAPTER_BEAT+local,beat);
    else cine_actor(208,other,reply,trim);
}
