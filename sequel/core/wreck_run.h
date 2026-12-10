#ifndef GH_WRECK_RUN_H
#define GH_WRECK_RUN_H
/* Included once by market.c. Use the same actor, buttons, shard pool and
   fixed 60 Hz clock as the story. No level file loads during transitions. */
int gh_wreck_progress(void){return state.wreck.cleared;}
int gh_wreck_number(void){return state.area==GH_WRECK?state.wreck.number:0;}
void gh_wreck_restore(int n){
    if(state.area==GH_MARKET && n>=0 && n<=GH_WRECK_AREAS && n>state.wreck.cleared)
        state.wreck.cleared=n;
}

static void wreck_return(void){
    if(state.wreck.link){
        state.wreck.link=0;
        return_work();
        state.x=GH_STORY_GATE;update_camera();
        return;
    }
    enter_street(GH_MARKET,32);
    state.facing=1;
    say("Right for the stalls. Left for area select.");
}
static void wreck_begin(int n,int through){
    GhWreck *w=&state.wreck;
    int cleared=w->cleared,load=w->load,chain=w->chain,timer=w->chain_ticks;
    int fast=through && w->active_ticks<=w->par;
    int medals=through?w->medals+fast:0;
    int road=through?w->road+w->gate-GH_WRECK_ARCH:0;
    int vx=state.vx,move=state.walk_distance;
    int y=state.y,vy=state.vy,air=!state.grounded,phase=w->phase;
    int carry=through?clamp(state.x-w->gate,0,14):0;
    int start=through?GH_WRECK_ARCH+carry:GH_WRECK_START;
    enter_street(GH_WRECK,start);
    *w=(GhWreck){0};
    w->cleared=cleared;
    w->road=road;w->medals=medals;w->fast=fast;
    w->number=n;
    w->theme=gh_wreck_district(n);
    w->loaded=-1;
    w->cart_x=start-26;
    w->arrival=105;
    state.facing=1;
    state.message_ticks=0;
    state.message="";
    if(through){
        state.walk_distance=move;
        state.vx=clamp(vx,3,9);
        if(air){
            state.mode=GH_AIR;state.grounded=0;state.y=y;state.vy=vy;w->phase=phase;
        }
        w->load=load;w->chain=chain;w->chain_ticks=timer;
        w->transfer=7;
    }
    /* The six silhouettes and ten district materials are recombined with
       different bays, support positions, gap lengths and launch stations.
       Each tenth delivery is an extended, four-building stretch. */
    unsigned seed=gh_wreck_hash(n*313u);
    w->count=(n%10==0 || n==1001)?4:n<=3?2:2+(int)(seed%(w->theme>=3?3u:2u));
    int station=GH_WRECK_START;
    int last=-1;
    for(int i=0;i<w->count;++i){
        unsigned k=gh_wreck_hash(seed+(unsigned)i);
        int style=(int)((k%6u+w->theme)%6u);
        if(style==last)style=(style+1)%6;
        if(n<=3)style=(n-1)*2+i;
        if(n==1001)style=(int[]){3,1,4,5}[i];
        last=style;
        w->pad[i]=station;
        w->kind[i]=gh_wreck_kind(n,i);
        int reach=114+(int)((k>>9)%32u);
        if(w->kind[i]==GH_FABLED)reach+=28;
        if(n==1 && !i)reach=114;
        gh_collapse_init(&w->span[i],station+reach,GH_GROUND,style,k,w->theme);
        station+=reach+122+(int)((k>>16)%48u);
    }
    w->gate=station+18;
    w->width=w->gate+(GH_WIDTH-GH_WRECK_ARCH);
    w->par=(w->gate-GH_WRECK_START+2)/3+22*w->count;
    state.camera=start-GH_WRECK_ARCH;
}
static void wreck_select(int number){
    enter_street(GH_WRECK,GH_WRECK_START);
    GhWreck *w=&state.wreck;
    w->selecting=1;
    w->repeat=0;
    w->number=number;
    w->theme=gh_wreck_district(number);
    state.message_ticks=0;
}
static void wreck_browse(unsigned pressed,int direction){
    GhWreck *w=&state.wreck;
    if(pressed&GH_PUNCH){w->selecting=0;wreck_return();return;}
    if(pressed&GH_USE){wreck_begin(w->number,0);return;}
    if(pressed&GH_JUMP)w->number=w->theme==9?1:101+100*w->theme;
    else if(!direction)w->repeat=0;
    else{
        if(pressed&(GH_LEFT|GH_RIGHT))w->repeat=0;
        if(!w->repeat || (w->repeat>=18 && w->repeat%4==2)){
            w->number+=direction*(w->repeat>66?10:1);
            if(w->number<1)w->number=GH_WRECK_AREAS;
            if(w->number>GH_WRECK_AREAS)w->number=1;
        }
        if(++w->repeat>=102)w->repeat=70;
    }
    w->theme=gh_wreck_district(w->number);
}
static const char *wreck_prompt(void){
    const GhWreck *w=&state.wreck;
    if(w->selecting)return "L/R pick. JUMP district. USE play.";
    if(w->delivered)return "USE  Market     PUNCH  Pick a route";
    if(state.mode==GH_CHARGE){
        if(w->kind[w->loaded]==GH_DROP)return "Release USE to drop on the roof";
        return state.charge==GH_MAX_CHARGE?"Release USE for full power!":"Hold USE to aim. Release to fly.";
    }
    if(state.grounded && state.x>w->gate-60 && !gh_wreck_all(w))
        return "< Missed a gold support. Follow arrow.";
    if(w->catch_pad)return "Keep holding USE to catch the next pad";
    if(state.grounded && state.x<=GH_WRECK_ARCH+10)
        return w->link?"USE  Return to wharf":"USE  Return to market";
    int i=gh_wreck_pad(&state);
    if(i>=0){
        static const char *const help[]={
            "Hold USE then release to blast off",
            "Hold USE then release for a spoon toss",
            "Hold USE to ride. Release to drop.",
            "Fabled sling! Hold USE and let go."
        };
        return help[w->kind[i]];
    }
    if(gh_wreck_all(w) && w->link)return "Gate open! Right to continue the story >";
    if(gh_wreck_all(w))return w->number==GH_WRECK_AREAS?
        "Deliver the cart through the arch >":"Hold USE to rush into the next launch >";
    if(!state.grounded)return state.slam_active?"Brace for impact!":"Steer L/R. PUNCH to dive.";
    if(state.y<GH_GROUND)return "PUNCH  Break through the floor";
    if(w->boost)return "Cart rush! Steer into the supports.";
    if(w->load>=GH_WRECK_FUEL)return "USE  Cart rush    Hold PUNCH to smash";
    return "Hold PUNCH to break the gold supports";
}

/* Dust is cosmetic. Only detached structural pieces add to the cart.
   The displayed pickups follow a short arc back to its moving basket. */
static void wreck_collect(GhWreck *w,GhCollapse *c,int before){
    int count=c->broken-before;
    if(count<=0)return;
    w->parts+=count;
    w->load=clamp(w->load+count,0,GH_WRECK_CAP);
    if(!w->chain_ticks)w->chain=0;
    w->chain=clamp(w->chain+count,0,999);
    w->chain_ticks=135;
    w->impact=7;
    for(int i=0;i<c->count && count>0;++i){
        const GhBlock *b=&c->block[i];
        if(b->phase!=GH_TUMBLE)continue;
        GhPickup *p=&w->pickup[w->trail_cursor];
        w->trail_cursor=(w->trail_cursor+1)%GH_WRECK_TRAIL;
        *p=(GhPickup){b->x,b->y,18+count%6,b->material};
        --count;
    }
}
static void wreck_cart(GhWreck *w){
    int target=state.x-25;
    w->cart_v=clamp((w->cart_v*3+(target-w->cart_x))/5,-12,12);
    w->cart_x=clamp(w->cart_x+w->cart_v,11,w->gate);
    for(int i=0;i<GH_WRECK_TRAIL;++i){
        GhPickup *p=&w->pickup[i];
        if(p->age){
            p->x+=(w->cart_x-p->x)/p->age;
            p->y+=(GH_GROUND-14-p->y)/p->age-(p->age-11)/3;
            --p->age;
        }
    }
}
static int wreck_hit(int x,int y,int radius,int power,int face){
    GhWreck *w=&state.wreck;
    int hit=0;
    for(int i=0;i<w->count;++i){
        GhCollapse *c=&w->span[i];
        if(gh_phys_abs(c->center-x)>radius+90)continue;
        int before=c->broken;
        hit+=gh_collapse_strike(c,&state.physics,x,y,radius,power,face);
        wreck_collect(w,c,before);
    }
    if(hit){
        state.impact_ticks=GH_IMPACT_TICKS;
        state.impact_x=x;state.impact_y=y;state.impact_face=face;
        state.impact_break=power>=2;
        gh_phys_kick(&state.physics,-face,5+power*2);
    }
    return hit;
}
static int wreck_roof(const GhWreck *w,int x,int old_y,int new_y){
    int top=GH_GROUND;
    for(int i=0;i<w->count;++i){
        const GhCollapse *c=&w->span[i];
        if(gh_phys_abs(x-c->center)>90)continue;
        int y=gh_collapse_top(c,x,old_y,new_y);
        if(y<top)top=y;
    }
    return top;
}
static void wreck_charge(int i){
    GhWreck *w=&state.wreck;
    w->loaded=i;w->boost=w->transfer=0;
    state.x=w->pad[i];
    state.y=w->kind[i]==GH_DROP?GH_WRECK_LIFT:GH_GROUND;
    state.vx=state.vy=state.charge=state.punch_ticks=0;
    state.facing=1;state.mode=GH_CHARGE;state.grounded=0;
    state.jump_buffer=state.ledge_grace=0;
}
static void wreck_release(void){
    GhWreck *w=&state.wreck;
    int kind=w->kind[w->loaded];
    gh_wreck_launch(kind,state.charge,&state.vx,&state.vy);
    w->power=kind==GH_FABLED?5:state.charge>=24?3:2;
    w->flight=1;w->phase=0;w->hit_delay=0;
    w->drill=kind==GH_FABLED?14:state.charge>=24?8:4;
    state.slam_active=kind==GH_DROP;
    state.mode=GH_AIR;
    state.charge=0;
    gh_phys_burst(&state.physics,state.x,state.y-3,-1,GH_MAT_GLASS,0);
}
static void wreck_wave(void){
    state.slam_x=state.x;state.slam_y=state.y;state.slam_ticks=GH_SLAM_FX_TICKS;
}

/* Moving collisions are swept against live solids. A launch carries
   through a breaking wall for a short time, then gives control back. */
static void wreck_move(unsigned buttons,unsigned pressed,int dir){
    GhWreck *w=&state.wreck;
    if(pressed&GH_JUMP)state.jump_buffer=6;
    if(state.grounded)state.ledge_grace=5;
    if(state.jump_buffer && state.ledge_grace){
        state.grounded=0;state.mode=GH_AIR;
        state.jump_buffer=state.ledge_grace=0;
        state.vy=-7;w->phase=0;
    }
    if(state.jump_buffer)--state.jump_buffer;
    if(state.ledge_grace)--state.ledge_grace;
    if(dir && !w->flight)state.facing=dir;
    if((pressed&GH_USE) && w->load>=GH_WRECK_FUEL){
        w->load-=GH_WRECK_FUEL;
        w->boost=23;w->transfer=0;w->flight=0;w->hit_delay=0;
        state.slam_active=0;
        gh_phys_burst(&state.physics,state.x,state.y-5,-state.facing,GH_MAT_METAL,1);
    }
    if(!state.grounded && (pressed&GH_PUNCH) && !state.slam_active){
        state.slam_active=1;state.vy=12;
        state.vx=w->flight?state.vx/2:dir*2;
        w->boost=0;w->flight=1;w->hit_delay=0;
        if(w->power<2)w->power=2;
        w->drill=6;
    }
    if(state.grounded && (buttons&GH_PUNCH) && !state.punch_ticks && !w->boost){
        state.punch_ticks=10;
        if(state.y<GH_GROUND){
            wreck_hit(state.x,state.y+5,27,2,state.facing);
            wreck_wave();
        }else wreck_hit(state.x+state.facing*14,state.y-12,14,1,state.facing);
    }
    if(w->boost)state.vx=9*state.facing;
    else if(w->transfer && dir>=0)state.vx=5;
    else if(w->flight){
        if(!state.slam_active && dir && (state.frame&1))
            state.vx=clamp(state.vx+dir,-5,12);
        else if(state.slam_active && dir)state.vx=dir*3;
        if(state.vx)state.facing=state.vx<0?-1:1;
    }else state.vx=dir*3;
    int x=state.x;
    int nx=clamp(x+state.vx,33,w->gate+(gh_wreck_all(w)?14:-16));
    for(int i=0;i<w->count;++i){
        GhCollapse *c=&w->span[i];
        if(gh_phys_abs(nx-c->center)>100)continue;
        int stop=gh_collapse_wall(c,x,state.y,nx);
        if(stop!=nx && (w->boost || (w->flight && w->drill))){
            if(!w->hit_delay){
                int face=nx>x?1:-1;
                wreck_hit(stop+face*16,state.y-11,w->boost?38:27+7*w->power,
                          w->boost?3:w->power,face);
                w->hit_delay=3;
                if(w->flight)w->drill-=w->drill>3?3:w->drill;
                wreck_wave();
            }
            stop=gh_collapse_wall(c,x,state.y,nx);
        }
        nx=stop;
    }
    state.x=nx;
    if(w->flight && w->power==5 && !w->hit_delay && w->drill &&
       gh_wreck_contact(w,nx,state.y)){
        wreck_hit(nx,state.y-6,73,5,state.facing);
        wreck_wave();
        w->drill-=w->drill>3?3:w->drill;
        w->hit_delay=3;
    }
    if(state.grounded){
        if(state.y<GH_GROUND && wreck_roof(w,nx,state.y,state.y)!=state.y){
            state.grounded=0;state.mode=GH_AIR;state.vy=0;w->phase=0;
        }else{
            state.vx=nx-x;
            update_walk_distance();
        }
    }
    if(!state.grounded){
        int y=state.y+state.vy;
        if(state.vy>=0){
            /* A crane can overlap a tall spire. Sweep from above the
               skyline on release instead of starting below the roof. */
            int from=state.slam_active && state.y==GH_WRECK_LIFT?0:state.y;
            int top=wreck_roof(w,nx,from,y);
            if(y>=top && w->flight){
                state.y=top;
                int reach=state.slam_active?40+w->power*5:28+w->power*7;
                wreck_hit(nx,top+4,reach,w->power,state.facing);
                wreck_wave();
                top=wreck_roof(w,nx,top,y);
                if(top==GH_GROUND && y>=top)
                    gh_phys_burst(&state.physics,nx,top-4,state.facing,GH_MAT_BRICK,0);
            }
            if(y>=top){
                state.y=top;state.vy=0;state.grounded=1;state.mode=GH_WALK;
                if(w->flight && state.vx>3)w->transfer=4;
                w->flight=w->power=w->drill=state.slam_active=0;
            }
        }
        if(!state.grounded){
            state.y=y;
            gh_gravity_tick(&state.vy,&w->phase);
            if(state.vy>14)state.vy=14;
        }
    }
}
static void wreck_step(unsigned buttons,unsigned pressed,int dir){
    GhWreck *w=&state.wreck;
    if(w->selecting){wreck_browse(pressed,dir);return;}
    if(w->delivered){
        if(pressed&GH_USE)wreck_return();
        else if(pressed&GH_PUNCH)wreck_select(1);
        return;
    }
    if(w->active_ticks<360000)++w->active_ticks;
    if(w->chain_ticks && !--w->chain_ticks)w->chain=0;
    if(w->arrival)--w->arrival;
    if(w->impact)--w->impact;
    if(w->hit_delay)--w->hit_delay;
    if(w->boost)--w->boost;
    if(w->transfer)--w->transfer;
    if(state.mode==GH_CHARGE){
        if(buttons&GH_USE){
            if(state.charge<GH_MAX_CHARGE)++state.charge;
            if(w->kind[w->loaded]==GH_DROP)
                state.x=gh_wreck_lift_x(w,w->loaded,state.charge);
        }else{
            wreck_release();
            wreck_move(buttons,pressed&~GH_USE,dir);
        }
    }else{
        int i=gh_wreck_pad(&state);
        if(state.grounded && (pressed&GH_USE) && state.x<=GH_WRECK_ARCH+10){
            wreck_return();return;
        }
        if(w->catch_pad && (!(buttons&GH_USE) || dir<0))w->catch_pad=0;
        if(i>=0 && ((pressed&GH_USE) || w->catch_pad)){
            w->catch_pad=0;
            wreck_charge(i);
        }else if(w->catch_pad && state.grounded){
            state.x=clamp(state.x+6,0,GH_WRECK_START);
            state.vx=6;update_walk_distance();
        }else{
            /* The open arch propels the cart even after its last load
               was spent. Holding Use through it catches the next pad. */
            if(gh_wreck_all(w) && (buttons&GH_USE) && dir>=0 && state.grounded &&
               state.x>w->span[w->count-1].center){
                state.facing=1;w->boost=4;
                pressed&=~GH_USE;
            }
            wreck_move(buttons,pressed,dir);
        }
    }
    w->done=0;
    for(int i=0;i<w->count;++i){
        GhCollapse *c=&w->span[i];
        int before=c->broken;
        gh_collapse_step(c,&state.physics,GH_GROUND);
        wreck_collect(w,c,before);
        w->done+=!!gh_collapse_clear(c);
    }
    wreck_cart(w);
    gh_phys_tick(&state.physics,w->width,GH_GROUND,GH_ROOF,1,0,-1);
    if(gh_wreck_all(w) && state.x>=w->gate){
        if(w->number==w->cleared+1)++w->cleared;
        if(w->link){
            w->link=0;
            next_story();
            return;
        }
        if(w->number==GH_WRECK_AREAS){
            w->fast=w->active_ticks<=w->par;
            w->medals+=w->fast;
            w->delivered=1;
            state.vx=state.vy=0;
        }else{
            int catch_pad=state.grounded && (buttons&GH_USE);
            wreck_begin(w->number+1,1);
            w->catch_pad=catch_pad;
        }
        return;
    }
    state.camera=clamp(state.x-GH_WRECK_ARCH,0,w->width-GH_WIDTH);
}
#endif
