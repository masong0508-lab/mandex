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
    /* Non-overlapping visible bands: the later road covers rows >=146.
       Saves 56 full-width row fills without changing any final pixel. */
#ifndef GH_REFERENCE_SKY_BANDS
    rect(0,0,256,36,C(0x262744));rect(0,36,256,22,C(0x433951));
    rect(0,58,256,30,dusk[theme]);rect(0,88,256,58,mist[theme]);
#else
    rect(0,0,256,60,C(0x262744));rect(0,36,256,34,C(0x433951));
    rect(0,58,256,43,dusk[theme]);rect(0,88,256,65,mist[theme]);
#endif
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
#ifdef GH_REFERENCE_WRECK_CULL
    for(int a=x-22;a<end+24;a+=11)rect(a,20,5,2,SLATE);
#else
    /* Preserve the original rail phase, but skip wholly clipped ties. */
    int a=x-22;
    if(a < -4)a+=((-4-a+10)/11)*11;
    int limit=end+24;if(limit>GH_WIDTH)limit=GH_WIDTH;
    for(;a<limit;a+=11)rect(a,20,5,2,SLATE);
#endif
}
static void wreck_cart_body(const GhState *s,int x){
    const GhWreck *w=&s->wreck;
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
}
static void wreck_trolley(const GhState *s){
    const GhWreck *w=&s->wreck;
    int x=w->cart_x-s->camera;
    /* Includes the widest boost trail, swaying cargo and handle.
       Pickups have independent world positions, so still draw them. */
#ifndef GH_REFERENCE_WRECK_CULL
    if(sees(x-36,73))
#endif
        wreck_cart_body(s,x);
    for(int i=0;i<GH_WRECK_TRAIL;++i){
        const GhPickup *p=&w->pickup[i];
        if(!p->age)continue;
        int a=p->x-s->camera;
#ifndef GH_REFERENCE_WRECK_CULL
        if(!sees(a-2,5)||p->y+2<0||p->y-2>=GH_HEIGHT)continue;
#endif
        rect(a-2,p->y-2,5,5,INK);rect(a-1,p->y-1,3,3,p->material&1?AQUA:GOLD);
        plot(a-1,p->y-1,MILK);
    }
}
static void wreck_guide(const GhState *s){
    const GhWreck *w=&s->wreck;
    int x=s->x,y=s->y,vx,vy,phase=0,kind=w->kind[w->loaded];
    gh_wreck_course_launch(w,w->loaded,s->charge,&vx,&vy);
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
static void wreck_throw_guide(const GhState *s,const GhBlock *held){
    const GhWreck *w=&s->wreck;
    const GhCollapse *c=&w->span[w->hook_span];
    GhBlock flight=*held;
    gh_wreck_throw(&flight,s->x,s->y,s->facing,w->lob);
    for(int i=1;i<=40;++i){
        int hit=gh_wreck_throw_step(c,&flight,GH_GROUND);
        int x=flight.x-s->camera,y=flight.y;
        if(x < -5 || x>=GH_WIDTH+5)break;
        if(hit){
            disk(x,y,4,INK);disk(x,y,3,hit>0?AQUA:PEACH);disk(x,y,1,INK);
            break;
        }
        if(!(i&1)){
            rect(x-1,y-1,4,4,INK);
            rect(x,y,2,2,w->lob?GOLD:CREAM);
        }
    }
}
static void wreck_hud(const GhState *s){
    const GhWreck *w=&s->wreck;
    char num[5],count[]="0/0",chain[5];
    gh_four_digits(w->number,num);
    count[0]+=(char)w->done;count[2]+=(char)w->count;
    rect(0,0,256,17,UI_INK);
    if(s->campaign.active){gh_text(surface,5,5,num,UI_AMBER,1);gh_text(surface,29,5,"/1001",UI_MUTED,1);}
    else if(s->town.active){char addr[]="NO 00";int a=gh_town_address(w->number);addr[3]=(char)('0'+a/10);addr[4]=(char)('0'+a%10);gh_text(surface,5,5,addr,UI_AMBER,1);}
    else {gh_text(surface,5,5,num,UI_AMBER,1);gh_text(surface,29,5,"/1001",UI_MUTED,1);}
    const char *district=s->town.active?gh_town_property(s->town.route,gh_town_address(w->number)-1):gh_chapter_name(w->theme+1);
    char short_name[22];
    if(s->campaign.active){
        int n=0;while(district[n]&&n<21){short_name[n]=district[n];++n;}short_name[n]=0;district=short_name;
    }
    gh_text(surface,133-3*label_length(district),5,district,w->link?UI_MINT:UI_TEXT,1);
    disk(217,8,5,gh_wreck_all(w)?JADE:BRASS);disk(217,8,3,INK);plot(217,8,CREAM);
    gh_text(surface,229,5,count,gh_wreck_all(w)?AQUA:GOLD,1);
    if(s->campaign.active){
        int within=(w->number-1)%250;
        rect(0,15,256,2,UI_SLATE);
        rect(0,15,w->number==1001?256:within*256/250,2,UI_MINT);
    }
    rect(0,162,256,30,UI_INK);
    gh_text(surface,5,165,"CART",UI_MINT,1);
    for(int i=0;i<GH_WRECK_CAP;++i)
        rect(33+i*3+(i/8)*3,165,2,7,i<w->load?(w->boost?CREAM:i<8?AQUA:GOLD):UI_SLATE);
    int time=w->par-w->active_ticks;
    if(s->town.active){
        char section[]="SEC 1/1";section[4]+=(char)w->section;section[6]=(char)('0'+w->sections);
        gh_text(surface,209,165,section,UI_AMBER,1);
    }else if(time>0){
        char left[5];gh_four_digits((time+59)/60,left);
        gh_text(surface,212,165,"PAR",UI_AMBER,1);
        gh_text(surface,236,165,left+2,UI_TEXT,1);
    }else gh_text(surface,211,165,"NO PAR",UI_MUTED,1);
    if(s->town.active){char permit[]="PERMIT 0/0";permit[7]+=(char)w->permit_taken;permit[9]+=(char)w->permit_required;gh_text(surface,124,165,permit,UI_MINT,1);}
    else if(w->chain_ticks){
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
    if(w->done==w->count && w->permit_taken<w->permit_required){
        for(int i=0;i<w->permit_required;++i)if(w->guard_phase[i]!=2){target=w->guard_x[i];break;}
        a=target-s->camera;
    }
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
/* Physical junction street: five property routes and three transport
   doors. No abstract selector is needed to reach any district job. */
/* Crowd art shares the palette and joint coordinates used by the
   player. Low detail keeps silhouettes readable on the DS. */
static void people_scene(const GhState *s){
    const GhCrowd *c=&s->crowd;
    static const Color clothes[]={TEAL,WINE,WOOD,SLATE,BRASS};
    for(int i=0;i<c->count;++i){
        const GhPerson *p=&c->person[i];
        int x=p->x-s->camera,y=p->y;
        if(!sees(x-30,61))continue;
        Color coat=p->enemy?WINE:clothes[p->outfit%5];
        if(p->down&&c->ragdolls&&p->rig.ticks){
            for(int j=1;j<GH_R_COUNT;++j){
                int a=gh_r_parent[j];
                int ax=x+p->rig.j[a].x/GH_PHYS_Q,ay=y+p->rig.j[a].y/GH_PHYS_Q;
                int bx=x+p->rig.j[j].x/GH_PHYS_Q,by=y+p->rig.j[j].y/GH_PHYS_Q;
                line(ax,ay,bx,by,INK);
                if(c->detail)line(ax+1,ay,bx+1,by,coat);
            }
            int hx=x+p->rig.j[GH_R_HEAD].x/GH_PHYS_Q,hy=y+p->rig.j[GH_R_HEAD].y/GH_PHYS_Q;
            disk(hx,hy,5,INK);disk(hx,hy,4,PEACH);
            continue;
        }
        if(p->down){rect(x-14,y-10,22,8,INK);rect(x-12,y-9,18,6,coat);disk(x+12,y-6,5,PEACH);continue;}
        int swing=p->phase&7;
        if(swing>4)swing=8-swing;
        int step=swing-2;
        rect(x-6,y-23,13,17,INK);rect(x-4,y-22,9,14,coat);
        disk(x,y-28,6,INK);disk(x,y-28,5,PEACH);
        rect(x-5,y-34,11,4,p->enemy?WINE:DEEP);
        line(x-3,y-8,x-4-step,y-1,INK);
        line(x+3,y-8,x+4+step,y-1,INK);
        if(c->detail){
            line(x-5,y-21,x-8-step,y-12,coat);
            line(x+5,y-21,x+8+step,y-12,coat);
            plot(x+p->dir*2,y-29,INK);
            rect(x-5-step,y-2,5,2,DEEP);rect(x+1+step,y-2,5,2,DEEP);
        }
        if(c->detail==2){
            rect(x-2,y-20,4,8,p->enemy?BRASS:TEAL);
            plot(x-3,y-27,MILK);rect(x-6,y-33,13,2,p->enemy?GOLD:coat);
            rect(x-3,y-9,7,2,DEEP);
        }
    }
}
static void people_menu(const GhState *s){
    const GhCrowd *c=&s->crowd;
    static const char *const rows[]={"PEDESTRIANS","EXTRA PATROLS","CHARACTER DETAIL","RAGDOLLS","POPULATION SCALE","RAGDOLL CAPACITY"};
    static const char *const density[]={"OFF","LOW","MEDIUM","HIGH"};
    static const char *const detail[]={"SIMPLE","NORMAL","HIGH"};
    static const char *const physics[]={"OFF","LIGHT","FULL"};
    static const char *const scales[]={"1X","4X","16X","64X","128X"};
    static const char *const budgets[]={"8","16","32","48"};
    rect(12,27,232,137,INK);rect(14,29,228,133,UI_INK);
    gh_text(surface,24,35,"STREET LIFE",GOLD,2);
    for(int i=0;i<6;++i){
        int y=55+i*12;
        if(i==c->row)rect(19,y-2,218,11,TEAL);
        gh_text(surface,24,y,rows[i],i==c->row?MILK:UI_TEXT,1);
        int n=gh_people_value(c,i);
        const char *value=i<2?density[n]:i==2?detail[n]:i==3?physics[n]:i==4?scales[n]:budgets[n];
        gh_text(surface,180,y,value,AQUA,1);
    }
    char total[5];gh_four_digits(c->population_total,total);
    gh_text(surface,24,130,"AREA POPULATION",UI_MUTED,1);gh_text(surface,192,130,total,AQUA,1);
    gh_text(surface,24,142,"L/R change JUMP row USE close",CREAM,1);
    gh_text(surface,24,152,"Permit guards remain required.",UI_MUTED,1);
}

static void town_scene(const GhState *s){
    const GhTown *t=&s->town;
    int cam=s->camera;
    wreck_sky(cam+t->district*1104,t->district,s->frame);
    for(int i=0;i<5;++i){
        int route=t->district*5+i,x=gh_town_door_x(route)-cam;
        if(!sees(x-73,147))continue;
        int y=94-(i==4?22:i==2?12:0);
        Color wall=work_wall[t->district],trim=work_trim[t->district];
        rect(x-62,y,125,GH_GROUND-y,INK);rect(x-60,y+2,121,GH_GROUND-y-2,wall);
        rect(x-65,y-4,131,5,trim);
        for(int j=-48;j<=48;j+=24){rect(x+j-7,y+10,15,22,INK);rect(x+j-6,y+11,13,19,BRASS);rect(x+j-5,y+12,11,16,CREAM);rect(x+j,y+11,1,19,WOOD);rect(x+j-6,y+21,13,1,WOOD);}
        if(i==0||i==4){for(int k=0;k<17;++k)rect(x-3-k*3,y-20+k,7+k*6,1,k%3?RUST:BRASS);}
        if(i==1){rect(x-61,y+34,123,7,BRASS);for(int j=-58;j<60;j+=16)rect(x+j,y+35,8,7,PEACH);}
        if(i==3){for(int j=-55;j<55;j+=18)rect(x+j,y+36,11,15,SLATE);}
        rect(x-16,GH_GROUND-33,33,33,INK);rect(x-13,GH_GROUND-30,27,30,DEEP);
        rect(x-11,GH_GROUND-28,23,28,gh_town_next(t,route)?TEAL:WOOD);plot(x+7,GH_GROUND-15,GOLD);
        rect(x-67,y-15,135,11,INK);
        const char *name=gh_town_name(route);gh_text(surface,x-3*label_length(name),y-13,name,CREAM,1);
        char progress[]="00/00";int n=t->progress[route],cap=gh_town_count(route);
        progress[0]=(char)('0'+n/10);progress[1]=(char)('0'+n%10);progress[3]=(char)('0'+cap/10);progress[4]=(char)('0'+cap%10);
        rect(x-22,GH_GROUND-44,45,10,INK);gh_text(surface,x-15,GH_GROUND-42,progress,n==cap?AQUA:GOLD,1);
    }
    static const int station[]={GH_TOWN_EXIT,GH_TOWN_WEST,GH_TOWN_EAST};
    static const char *const names[]={"STORY","WEST","EAST"};
    for(int i=0;i<3;++i){
        int x=station[i]-cam;if(!sees(x-32,65))continue;
        int open=i==0||(i==1?t->district>0:gh_town_unlocked(t,t->district+1,s->story_done));
        wreck_exit(x,GH_GROUND,open,s->frame);
        rect(x-27,97,55,11,INK);gh_text(surface,x-3*label_length(names[i]),99,names[i],open?AQUA:GOLD,1);
    }
    people_scene(s);
    actors(s);
    rect(0,0,256,25,UI_INK);
    const char *district=gh_chapter_name(t->district+1);
    gh_text(surface,5,4,district,CREAM,1);
    char total[5];gh_four_digits(t->total,total);gh_text(surface,206,4,total,GOLD,1);
    gh_text(surface,5,15,"DISTRICT STREETS",UI_MUTED,1);
    gh_four_digits(gh_town_district_total(t,t->district),total);gh_text(surface,206,15,total+1,AQUA,1);
    rect(0,162,256,30,UI_INK);
    int r=-1;
    for(int i=0;i<5;++i)if(gh_phys_abs(s->x-gh_town_door_x(t->district*5+i))<=GH_TOWN_REACH)r=t->district*5+i;
    if(gh_town_valid(r)){
        int n=gh_town_next(t,r);const char *name=gh_town_name(r);
        gh_text(surface,5,164,name,GOLD,1);
        if(n){char addr[]="No. 00";int a=gh_town_address(n);addr[4]=(char)('0'+a/10);addr[5]=(char)('0'+a%10);
            gh_text(surface,151,164,addr,CREAM,1);
            gh_text(surface,5,174,gh_town_property(r,a-1),UI_TEXT,1);
        }else gh_text(surface,5,174,t->progress[r]==gh_town_count(r)?"All permits delivered":"Final estate locked",UI_TEXT,1);
    }else if(gh_phys_abs(s->x-GH_TOWN_EXIT)<=GH_TOWN_REACH){
        gh_text(surface,5,164,"PUNCH: Street life settings",AQUA,1);
        gh_text(surface,5,174,"Density, detail and ragdolls",UI_TEXT,1);
    }else gh_text(surface,5,164,gh_town_mission(t->district),UI_TEXT,1);
    const char *prompt=gh_prompt();
    gh_text(surface,5,184,prompt,UI_TEXT,1);
    if(s->crowd.menu)people_menu(s);
}
static void wreck_scene(const GhState *s){
    const GhWreck *w=&s->wreck;
    if(w->selecting || w->delivered){wreck_board(s);return;}
    int cam=s->camera,t=s->frame;
    wreck_sky(w->road+cam,w->theme,t);
    wreck_exit(GH_WRECK_ARCH-cam,GH_GROUND,1,t);
    if(cam<115){
        int a=GH_WRECK_ARCH-cam;
        rect(a-18,97,37,9,TEAL);sign(a-11,99,w->link?"WHARF":s->town.active?"STREET":"MARKET",MILK);
    }
    wreck_exit(w->gate-cam,GH_GROUND,gh_wreck_all(w),t);
    if(!s->town.active && !w->link && w->number<GH_WRECK_AREAS && gh_wreck_all(w)){
        int x=w->gate-cam+GH_WRECK_START-GH_WRECK_ARCH;
        int kind=gh_wreck_kind(w->number+1,0);
        if(kind==GH_DROP)wreck_rail(x,x+134);
        wreck_launcher(x,GH_GROUND,kind,t,0);
    }
    for(int i=0;i<w->count;++i){
        int x=w->pad[i]-cam,kind=w->kind[i],loaded=s->mode==GH_CHARGE && w->loaded==i;
        if(kind==GH_DROP)wreck_rail(x,w->span[i].center-cam);
        /* Cull only untouched structures, whose blocks cannot have drifted. */
#ifndef GH_REFERENCE_WRECK_CULL
        if(w->span[i].broken || sees(w->span[i].center-cam-104,209))
#endif
            wreck_building(&w->span[i],cam,w->theme,t);
        if(loaded && kind==GH_DROP){
            wreck_pad_art(x,GH_GROUND,kind,t,s->charge);
            wreck_hoist(s->x-cam,t,s->charge);
        }else wreck_launcher(x,GH_GROUND,kind,t,loaded?s->charge:0);
    }
    for(int i=0;i<w->permit_required;++i){
        int x=w->guard_x[i]-cam,y=GH_GROUND;
        if(!sees(x-16,33)||w->guard_phase[i]==2)continue;
        if(w->guard_phase[i]==1){rect(x-5,y-10,11,8,INK);rect(x-4,y-9,9,6,GOLD);rect(x-2,y-7,5,1,CREAM);continue;}
        if(w->guard_rig[i].ticks){
            const GhRagdoll *r=&w->guard_rig[i];
            for(int j=1;j<GH_R_COUNT;j++){
                int a=gh_r_parent[j];
                int ax=x+r->j[a].x/GH_PHYS_Q,ay=y+r->j[a].y/GH_PHYS_Q;
                int bx=x+r->j[j].x/GH_PHYS_Q,by=y+r->j[j].y/GH_PHYS_Q;
                line(ax,ay,bx,by,INK);line(ax+1,ay,bx+1,by,WINE);
            }
            disk(x+r->j[GH_R_HEAD].x/GH_PHYS_Q,y+r->j[GH_R_HEAD].y/GH_PHYS_Q,5,PEACH);
            continue;
        }
        rect(x-7,y-21,15,15,INK);rect(x-5,y-20,11,13,WINE);
        disk(x,y-26,7,INK);disk(x,y-26,5,PEACH);rect(x-8,y-32,16,3,SLATE);
        plot(x-2,y-26,INK);plot(x+3,y-26,INK);
        rect(x-7,y-7,5,7,DEEP);rect(x+3,y-7,5,7,DEEP);
        line(x-5,y-18,x-10,y-12-(t/5&3),BRASS);line(x+5,y-18,x+10,y-12+(t/5&3),BRASS);
    }
    if(s->town.active)people_scene(s);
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
    if(w->tension){
        const GhBlock *b=&w->span[w->hook_span].block[w->hook_block];
        if(b->phase==GH_HELD)wreck_throw_guide(s,b);
        int x=s->x-cam,y=s->y-15,bx=b->x-cam,by=b->y;
        int mid=(x+bx)/2,sag=(y+by)/2+(w->tension<GH_WINCH_PULL?(GH_WINCH_PULL-w->tension)/2:0);
        line(x,y,mid,sag,CREAM);line(mid,sag,bx,by,AQUA);
        disk(bx,by,4,INK);disk(bx,by,3,w->tension<GH_WINCH_PULL?GOLD:AQUA);
        rect(x-13,y-26,26,5,INK);
        rect(x-12,y-25,w->tension,3,w->tension<GH_WINCH_PULL?GOLD:AQUA);
    }
    actors(s);
    wreck_hud(s);
}
#endif
