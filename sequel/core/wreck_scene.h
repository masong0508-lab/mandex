#ifndef GH_WRECK_SCENE_H
#define GH_WRECK_SCENE_H
#include "wreck_art.h"

/* The street continues past the exit. Offset the distant roofs, rails and
   cobbles by the total road covered, so a handoff never resets parallax. */
static void wreck_sky(int road,int theme,int frame){
    static const Color dusk[]={C(0x8e5266),C(0x46768b),C(0x7593b6),C(0x8366ab),C(0xbc6953),
        C(0x478887),C(0xc25743),C(0x578d70),C(0x735994),C(0xe09559)};
    static const Color mist[]={C(0xe69775),C(0xf2a172),C(0xc1f1e0),C(0xe4a0ce),C(0xfabb66),
        C(0x93d4b6),C(0xeea343),C(0xe5d482),C(0xf695a5),C(0xffe2a2)};
    rect(0,0,256,60,C(0x262744));rect(0,36,256,34,C(0x433951));
    rect(0,58,256,43,dusk[theme]);rect(0,88,256,65,mist[theme]);
    for(int k=0;k<42;++k){
        unsigned v=pattern(k+91);
        int x=((int)(v&255)-road/15)&255;
        int y=18+(int)((v>>8)%38);
        plot(x,y,((k+frame/10)%17==0)?MILK:TWILIGHT);
    }
    moon(206-(road/29)%320,42);
    for(int k=0;k<9;++k){
        int x=(((k*53-road/10+frame/24)&511)-64);
        int y=52+k*17%39;
        rect(x,y,24+5*(k%4),1,mist[theme]);rect(x+11,y-2,18,2,dusk[theme]);
    }
    for(int plane=0;plane<2;++plane){
        int offset=road/(plane?3:6),stride=plane?42:27;
        for(int i=offset/stride;i<=(offset+GH_WIDTH)/stride;++i){
            unsigned v=gh_wreck_hash(i+theme*13u);
            int x=i*stride-offset,y=(plane?99:74)+(int)(v%24u);
            int width=stride-3-(int)((v>>7)%4u);
            Color col=plane?C(0x38334b):C(0x61516b);
            rect(x,y,width,158-y,col);
            rect(x+3,y-4,width/2,4,col);
            if(i%3==0){
                rect(x+7,y-13,3,11,col);rect(x+6,y-14,5,2,col);
                if(plane)plot(x+8,y-15,frame/24&1?PEACH:RED);
            }
            if(theme==7 || theme==5){
                disk(x+width-6,y-3,6,col);disk(x+width-11,y-6,4,col);
            }
            for(int a=3;a<width-3;a+=7)
                for(int j=5;j<=30;j+=8)
                    if(v&(1u<<((a+j)%31)))rect(x+a,y+j,3,4,plane?PLUM:TWILIGHT);
        }
    }
    if(theme==2 || theme==6 || theme==7){
        for(int i=0;i<21;++i){
            int t=theme==6?32767-frame:frame;
            int x=(i*83-road/2+t/4)&255,y=18+(i*37+t/2)%138;
            plot(x,y,theme==2?UI_PAPER:mist[theme]);
        }
    }
    rect(0,146,GH_WIDTH,13,DEEP);rect(0,146,GH_WIDTH,1,SLATE);
    for(int x=-(road%32);x<256;x+=32){
        rect(x,146,2,13,SLATE);rect(x+4,150,24,1,SHADE);
        rect(x+4,154,24,1,SHADE);
    }
    rect(0,159,GH_WIDTH,33,INK);rect(0,159,GH_WIDTH,2,work_trim[theme]);
    for(int x=-(road%19);x<256;x+=19)rect(x,159,2,2,INK);
}
static void wreck_rail(int x,int end){
    if(end+26<0 || x-26>255)return;
    rect(x-24,18,end-x+48,4,INK);rect(x-24,19,end-x+48,1,LILAC);
    for(int a=x-22;a<end+24;a+=11)rect(a,20,5,2,SLATE);
}
static void wreck_trolley(const GhState *s){
    const GhWreck *w=&s->wreck;
    int x=w->cart_x-s->camera;
    int y=157-(w->cart_v && ((w->cart_x/5)&1));
    /* A real load bobs independently of the hero on the caster springs. */
    if(w->load>=1){
        rect(x-8,y-19,15,9,INK);rect(x-7,y-18,13,7,BRASS);
        rect(x-6,y-17,11,4,WOOD);line(x-6,y-14,x+4,y-17,GOLD);
    }
    if(w->load>=8){
        int sway=gh_phys_clamp(-w->cart_v/3,-3,3);
        int a=x+sway;
        disk(a+3,y-21,5,INK);disk(a+3,y-21,4,RED);rect(a+1,y-24,2,2,PEACH);
        rect(a-8,y-25,7,10,TEAL);rect(a-7,y-28,4,6,JADE);rect(a-6,y-27,1,7,AQUA);
        if(w->load>=16){
            rect(a-6,y-30,14,6,INK);rect(a-5,y-29,12,4,SLATE);
            rect(a-8,y-31,18,2,STONE);rect(a-3,y-33,8,2,LILAC);
            if(w->load==GH_WRECK_CAP)fish(a,y-35,PEACH,MILK);
        }
    }
    rect(x-11,y-15,23,12,INK);rect(x-10,y-14,21,9,TEAL);
    for(int j=-8;j<=8;j+=4)rect(x+j,y-12,2,6,SHADOW_TEAL);
    rect(x-12,y-15,24,2,w->load>=GH_WRECK_FUEL?GOLD:AQUA);
    line(x+10,y-14,x+13,y-19,CREAM);rect(x+12,y-20,6,2,RED);
    for(int i=-1;i<2;i+=2){
        disk(x+i*7,y-1,3,INK);disk(x+i*7,y-1,2,STONE);plot(x+i*7,y-1,MILK);
    }
    if(w->boost)for(int i=0;i<4;++i){
        int a=x-12-s->frame%7;
        line(a-12+i*2,y-14+i*3,a+2,y-14+i*3,i&1?MILK:GOLD);
    }
    for(int i=0;i<GH_WRECK_TRAIL;++i){
        const GhPickup *p=&w->pickup[i];
        if(!p->age)continue;
        int a=p->x-s->camera;
        rect(a-2,p->y-2,5,5,INK);rect(a-1,p->y-1,3,3,p->material&1?AQUA:GOLD);
        plot(a-1,p->y-1,MILK);
    }
}
static void wreck_guide(const GhState *s){
    const GhWreck *w=&s->wreck;
    int x=s->x,y=s->y,vx,vy,phase=0,kind=w->kind[w->loaded];
    gh_wreck_launch(kind,s->charge,&vx,&vy);
    /* Show the unsteered arc up to first contact. The player can cut
       it short at any point by diving or steering into a side wall. */
    for(int t=1;t<=50;++t){
        int old=y;
        x+=vx;y+=vy;
        int hit=kind==GH_FABLED && gh_wreck_contact(w,x,old);
        for(int i=0;i<w->count;++i){
            const GhCollapse *c=&w->span[i];
            if(gh_phys_abs(c->center-x)>90)continue;
            if(gh_collapse_wall(c,x-vx,old,x)!=x)hit=1;
            if(vy>=0){
                int top=gh_collapse_top(c,x,kind==GH_DROP && t==1?0:old,y);
                if(top<=y){hit=1;y=top;}
            }
        }
        gh_gravity_tick(&vy,&phase);
        int a=x-s->camera,b=y-3;
        if(a>=256)break;
        if(hit || y>=GH_GROUND){
            disk(a,b,5,INK);disk(a,b,4,hit?AQUA:PEACH);disk(a,b,2,INK);
            line(a-6,b,a+6,b,CREAM);line(a,b-6,a,b+6,CREAM);
            break;
        }
        if(!(t%2)){
            rect(a-1,b-1,4,4,INK);rect(a,b,2,2,kind==GH_FABLED?GOLD:MILK);
        }
    }
}
static void wreck_hud(const GhState *s){
    const GhWreck *w=&s->wreck;
    char num[5],count[]="0/0",chain[5];
    gh_four_digits(w->number,num);
    count[0]+=(char)w->done;count[2]+=(char)w->count;
    rect(0,0,256,17,UI_INK);
    gh_text(surface,5,5,num,UI_AMBER,1);gh_text(surface,29,5,"/1001",UI_MUTED,1);
    const char *district=gh_chapter_name(w->theme+1);
    gh_text(surface,133-3*label_length(district),5,district,w->link?UI_MINT:UI_TEXT,1);
    disk(217,8,5,gh_wreck_all(w)?JADE:BRASS);disk(217,8,3,INK);plot(217,8,CREAM);
    gh_text(surface,229,5,count,gh_wreck_all(w)?AQUA:GOLD,1);
    rect(0,162,256,30,UI_INK);
    gh_text(surface,5,165,"CART",UI_MINT,1);
    for(int i=0;i<GH_WRECK_CAP;++i)
        rect(33+i*3+(i/8)*3,165,2,7,i<w->load?(w->boost?CREAM:i<8?AQUA:GOLD):UI_SLATE);
    int time=w->par-w->active_ticks;
    if(time>0){
        char left[5];gh_four_digits((time+59)/60,left);
        gh_text(surface,212,165,"PAR",UI_AMBER,1);
        gh_text(surface,236,165,left+2,UI_TEXT,1);
    }else gh_text(surface,211,165,"NO PAR",UI_MUTED,1);
    if(w->chain_ticks){
        gh_four_digits(w->chain,chain);
        gh_text(surface,124,165,chain+1,CREAM,1);gh_text(surface,147,165,"CHAIN",UI_AMBER,1);
        rect(124,173,w->chain_ticks*53/135,1,BRASS);
    }else if(w->fast && w->arrival)gh_text(surface,123,165,"FAST CLEAR",GOLD,1);
    else {
        gh_four_digits(w->medals,chain);
        gh_text(surface,122,165,"GOLD",GOLD,1);gh_text(surface,154,165,chain,CREAM,1);
    }
    const char *prompt=gh_prompt();
    gh_text(surface,128-label_length(prompt)*3,180,prompt,UI_TEXT,1);
    if(s->mode==GH_CHARGE){
        rect(12,175,232,2,TEAL);
        rect(12,175,s->charge*232/GH_MAX_CHARGE,2,s->charge==GH_MAX_CHARGE?GOLD:AQUA);
    }
    /* Point back at skipped supports, even when a long sling cleared
       the entire building without knocking out its last leg. */
    int target=w->gate;
    for(int i=0;i<w->count;++i)if(!gh_collapse_clear(&w->span[i])){
        target=gh_collapse_target(&w->span[i],s->x);
        break;
    }
    int a=target-s->camera;
    if(a<6 || a>=250 || (target<s->x-15 && s->grounded && !gh_wreck_all(w))){
        int d=target<s->x?-1:1,b=d<0?7:248;
        Color c=gh_wreck_all(w)?AQUA:GOLD;
        rect(b-(d>0?11:3),68,15,15,INK);
        for(int i=0;i<3;++i){
            line(b-d*i,75,b-d*(6+i),69,c);line(b-d*i,75,b-d*(6+i),81,c);
        }
    }
}
static void wreck_board(const GhState *s){
    const GhWreck *w=&s->wreck;
    int end=w->delivered;
    wreck_sky(0,w->theme,s->frame);
    rect(11,15,234,160,INK);rect(13,17,230,156,UI_SLATE);
    rect(16,20,224,150,UI_INK);
    const char *title=end?"LAST DELIVERY":"WRECK RUN";
    gh_text(surface,128-6*label_length(title),27,title,CREAM,2);
    const char *name=gh_chapter_name(w->theme+1);
    gh_text(surface,128-label_length(name)*3,49,name,AQUA,1);
    char text[5];gh_four_digits(w->number,text);
    gh_text(surface,71,68,end?"":"<",BRASS,2);gh_text(surface,96,65,text,UI_PAPER,3);
    gh_text(surface,178,68,end?"":">",BRASS,2);
    if(end){
        gh_text(surface,33,95,"The feast engine swallows the cart.",UI_TEXT,1);
        gh_text(surface,33,106,"One last burp. The market is safe.",UI_TEXT,1);
        gh_four_digits(w->medals,text);
        gh_text(surface,66,121,"Gold deliveries",GOLD,1);gh_text(surface,162,121,text,MILK,1);
        gh_text(surface,31,146,gh_prompt(),AQUA,1);
    }else{
        const char *kind[]={"Steam blast","Spoon throw","Crane drop","Fabled slingshot"};
        const char *entry=kind[gh_wreck_kind(w->number,0)];
        gh_text(surface,128-3*label_length(entry),96,entry,GOLD,1);
        gh_four_digits(w->cleared,text);
        gh_text(surface,62,111,"Route progress",UI_MUTED,1);gh_text(surface,153,111,text,UI_MINT,1);
        if(w->number>w->cleared+1)gh_text(surface,41,123,"Practice. No skipped credit.",PEACH,1);
        else gh_text(surface,42,123,"Break all the gold supports.",UI_TEXT,1);
        gh_text(surface,26,143,"L/R choose   JUMP changes district",MILK,1);
        gh_text(surface,53,155,"PUNCH back     USE start",AQUA,1);
    }
}
static void wreck_scene(const GhState *s){
    const GhWreck *w=&s->wreck;
    if(w->selecting || w->delivered){wreck_board(s);return;}
    int cam=s->camera,t=s->frame;
    wreck_sky(w->road+cam,w->theme,t);
    wreck_exit(GH_WRECK_ARCH-cam,GH_GROUND,1,t);
    if(cam<115){
        int a=GH_WRECK_ARCH-cam;
        rect(a-18,97,37,9,TEAL);sign(a-11,99,w->link?"WHARF":"MARKET",MILK);
    }
    wreck_exit(w->gate-cam,GH_GROUND,gh_wreck_all(w),t);
    if(!w->link && w->number<GH_WRECK_AREAS && gh_wreck_all(w)){
        int x=w->gate-cam+GH_WRECK_START-GH_WRECK_ARCH;
        int kind=gh_wreck_kind(w->number+1,0);
        if(kind==GH_DROP)wreck_rail(x,x+134);
        wreck_launcher(x,GH_GROUND,kind,t,0);
    }
    for(int i=0;i<w->count;++i){
        int x=w->pad[i]-cam,kind=w->kind[i],loaded=s->mode==GH_CHARGE && w->loaded==i;
        if(kind==GH_DROP)wreck_rail(x,w->span[i].center-cam);
        wreck_building(&w->span[i],cam,w->theme,t);
        if(loaded && kind==GH_DROP){
            wreck_pad_art(x,GH_GROUND,kind,t,s->charge);
            wreck_hoist(s->x-cam,t,s->charge);
        }else wreck_launcher(x,GH_GROUND,kind,t,loaded?s->charge:0);
    }
    physics_bodies(s);
    if(s->mode==GH_CHARGE)wreck_guide(s);
    wreck_trolley(s);
    slam_wave(s);
    if(w->impact>3){
        int x=s->impact_x-cam,y=s->impact_y,age=8-w->impact;
        for(int k=-1;k<=1;k+=2){
            line(x+k*age*3,y-age*2,x+k*age*5,y-age*4,CREAM);
            line(x+k*age*3,y+age*2,x+k*age*5,y+age*4,GOLD);
        }
    }
    if(w->boost || (w->flight && w->power==5)){
        int x=s->x-cam;
        for(int k=0;k<6;++k){
            int a=x-s->facing*(14+(k*9+t)%18);
            line(a,s->y-5-k*4,a-s->facing*(9+k*2),s->y-5-k*4,k%2?GOLD:AQUA);
        }
    }
    if(s->slam_active){
        for(int k=-1;k<2;++k)rect(s->x-cam+7*k,s->y-46+4*k,1,11,CREAM);
    }
    actors(s);
    wreck_hud(s);
}
#endif
