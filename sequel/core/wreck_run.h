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

int gh_town_progress(int route){return gh_town_valid(route)?state.town.progress[route]:0;}
int gh_town_total(void){return state.town.total;}
int gh_town_mode(void){return state.area==GH_TOWN?1:state.area==GH_WRECK&&state.town.active?2:0;}
void gh_town_restore(int route,int count){
    if(state.area==GH_MARKET)gh_town_import(&state.town,route,count);
}
static void town_enter(int district,int x,int origin){
    state.town.active=0;state.town.district=clamp(district,0,9);
    state.town.origin=origin;
    enter_street(GH_TOWN,x);
    gh_people_begin(&state.crowd,0,state.town.district);
    state.facing=1;
    say(gh_town_mission(state.town.district));
}
static int town_near(int x){return gh_phys_abs(state.x-x)<=GH_TOWN_REACH;}
static int town_door(void){
    if(state.town.district<0||state.town.district>=GH_TOWN_DISTRICTS)return -1;
    for(int i=0;i<GH_TOWN_STREETS;++i)if(town_near(GH_TOWN_DOOR+i*GH_TOWN_SPACING))return state.town.district*GH_TOWN_STREETS+i;
    return -1;
}
static const char *town_prompt(void){
    const GhTown *t=&state.town;
    if(state.crowd.menu)return "L/R change  JUMP row  USE close";
    if(town_near(GH_TOWN_EXIT))return t->origin==GH_WHARF?"USE  Return to Lantern Wharf":"USE  Return to Midnight Market";
    if(town_near(GH_TOWN_WEST))return t->district?"USE  Previous district":"First district. Five streets east.";
    if(town_near(GH_TOWN_EAST))return t->district==9?"Last district. Finish every address.":gh_town_unlocked(t,t->district+1,state.story_done)?"USE  Travel to next district":"Clear one property on each street.";
    int r=town_door();
    if(!gh_town_valid(r))return "Follow the signs to a property.";
    if(!gh_town_next(t,r))return t->progress[r]==gh_town_count(r)?"Street cleared! USE to revisit.":"Final estate needs all 1000 permits.";
    return "USE Next property / JUMP+USE replay";
}
static void wreck_begin(int n,int through);
static void town_step(unsigned buttons,unsigned pressed,int dir){
    GhTown *t=&state.town;
    GhCrowd *c=&state.crowd;
    if(c->menu){
        state.vx=0;
        if(pressed&GH_USE){c->menu=0;return;}
        if(pressed&GH_JUMP)c->row=(uint8_t)((c->row+1)%6);
        int change=!!(pressed&GH_RIGHT)-!!(pressed&GH_LEFT);
        if(change){
            int old=gh_people_value(c,c->row);
            gh_people_set(c,c->row,old+change);
            if((c->row<2||c->row==4)&&gh_people_value(c,c->row)!=old){
                int row=c->row;
                gh_people_begin(c,0,t->district);c->menu=1;c->row=(uint8_t)row;
            }
        }
        return;
    }
    if((pressed&GH_PUNCH)&&town_near(GH_TOWN_EXIT)&&state.grounded){
        c->menu=1;c->row=0;state.vx=0;return;
    }
    if((pressed&GH_USE)&&state.grounded){
        if(town_near(GH_TOWN_EXIT)){
            int origin=t->origin;
            enter_street(origin,origin==GH_WHARF?GH_TOWN_WHARF:32);
            state.facing=1;say("Back at the main story street.");return;
        }
        if(town_near(GH_TOWN_WEST)){
            if(t->district>0)town_enter(t->district-1,GH_TOWN_EAST,t->origin);
            return;
        }
        if(town_near(GH_TOWN_EAST)){
            if(gh_town_unlocked(t,t->district+1,state.story_done))town_enter(t->district+1,GH_TOWN_WEST,t->origin);
            else say(t->district==9?"End of the transport line.":"Deliver a permit from each of the five streets.");
            return;
        }
        int r=town_door();
        if(gh_town_valid(r)){
            int n=gh_town_next(t,r);
            if((buttons&GH_JUMP)||t->progress[r]==gh_town_count(r))n=gh_town_first(r);
            if(!n){say("The last estate opens after all 1000 addresses.");return;}
            t->route=r;t->active=1;wreck_begin(n,0);return;
        }
    }
    if(dir)state.facing=dir;
    state.vx=dir*3;
    state.x=clamp(state.x+state.vx,12,GH_TOWN_WIDTH-12);
    if((pressed&GH_JUMP)&&state.grounded){state.grounded=0;state.mode=GH_AIR;state.vy=-7;gravity_phase=0;}
    if(!state.grounded){
        state.y+=state.vy;gh_gravity_tick(&state.vy,&gravity_phase);
        if(state.y>=GH_GROUND){state.y=GH_GROUND;state.grounded=1;state.mode=GH_WALK;state.vy=0;}
    }else update_walk_distance();
    gh_people_step(&state.crowd,0,state.x,state.y,0,state.frame);
    update_camera();
}

static void wreck_return(void){
    if(state.campaign.active){gh_campaign_suspend();return;}
    if(state.wreck.link){
        state.wreck.link=0;state.town.active=0;
        return_work();
        state.x=GH_STORY_GATE;update_camera();
        return;
    }
    if(state.town.active){town_enter(state.town.district,gh_town_door_x(state.town.route),state.town.origin);return;}
    enter_street(GH_MARKET,32);
    state.facing=1;
    say("Right for the stalls. Left for arcade selection.");
}
static void wreck_begin(int n,int through){
    GhWreck *w=&state.wreck;
    int cleared=w->cleared,load=w->load,chain=w->chain,timer=w->chain_ticks;
    int same=through&&state.town.active&&n==w->number;
    int section=same?w->section+1:0;
    int sections=state.town.active?gh_property_sections(state.town.route):0;
    int link=same?w->link:0,prior=same?w->prior_ticks+w->active_ticks:0;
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
    w->section=section;w->sections=sections;w->link=link;w->prior_ticks=prior;
    w->theme=gh_wreck_district(n);
    w->loaded=-1;
    if(state.town.active)w->load=state.campaign.active?state.campaign.cart:state.town.cart;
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
    unsigned seed=gh_wreck_hash(n*313u+(unsigned)section*7349u);
    w->count=section?4:(n%10==0 || n==1001)?4:n<=3?2:2+(int)(seed%(w->theme>=3?3u:2u));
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
        w->kind[i]=section?(int)((k>>19)%3u):
            state.town.active?gh_wreck_property_kind(n,i,w->count):gh_wreck_kind(n,i);
        if(state.town.active && w->kind[i]!=GH_FABLED){
            int family=state.town.route%5;
            style=gh_town_style(state.town.route,n,(i+section)&3);
            if((family==GH_TOWN_RESIDENTIAL || (family==GH_TOWN_SHOPS&&style>=6)) && w->kind[i]==GH_FLING)
                w->kind[i]=(i&1)?GH_DROP:GH_BLAST;
        }
        int reach=114+(int)((k>>9)%32u);
        if(w->kind[i]==GH_FABLED)reach+=28;
        if(n==1 && !i && !section)reach=114;
        gh_collapse_init(&w->span[i],station+reach,GH_GROUND,style,k,w->theme);
        if(section){
            const GhPropertyPlan *p=gh_town_plan(state.town.route,gh_town_address(n)-1);
            gh_collapse_open_property(&w->span[i],p->material);
        }
        station+=reach+122+(int)((k>>16)%48u);
    }
    if(state.town.active){
        w->permit_required=gh_town_plan(state.town.route,gh_town_address(n)-1)->permit;
        w->guard_x[0]=w->span[0].center+91;
        w->guard_x[1]=w->span[w->count-1].center+91;
        for(int i=0;i<w->permit_required;i++)w->guard_hp[i]=(uint8_t)(section?2:1);
    }
    w->gate=station+18;
    w->width=w->gate+(GH_WIDTH-GH_WRECK_ARCH);
    w->par=(w->gate-GH_WRECK_START+2)/3+22*w->count;
    state.camera=start-GH_WRECK_ARCH;
    if(state.town.active)gh_people_begin(&state.crowd,w,state.town.district);
    else state.crowd.count=0;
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
    if(w->tension)return w->tension<GH_WINCH_PULL?"Keep holding USE to pull it loose":
        w->lob?"High! JUMP low / Let go to throw":"L/R aim  JUMP lob  Let go to throw";
    if(state.grounded && state.x>w->gate-60 && !gh_wreck_all(w))
        return "< Missed a gold support. Follow arrow.";
    if(w->catch_pad)return "Keep holding USE to catch the next pad";
    if(state.grounded && state.x<=GH_WRECK_ARCH+10)
        return state.campaign.active?"USE  Leave campaign (progress kept)":w->link?"USE  Return to wharf":state.town.active?"USE  Return to district":"USE  Return to market";
    if(w->done==w->count && w->permit_taken<w->permit_required)return "Find the guard and recover the permit.";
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
    if(gh_wreck_all(w) && state.town.active && w->section+1<w->sections)
        return "Clear! Right to the next building court >";
    if(gh_wreck_all(w) && w->link)return "Gate open! Right to continue the story >";
    if(gh_wreck_all(w) && state.town.active)return state.campaign.active?
        "Right gate: finish level and continue >":"Deliver the permit at the right gate >";
    if(gh_wreck_all(w))return w->number==GH_WRECK_AREAS?
        "Deliver the cart through the arch >":"Hold USE to rush into the next launch >";
    if(!state.grounded)return state.slam_active?"Brace for impact!":"Steer L/R. PUNCH to dive.";
    if(state.y<GH_GROUND)return "PUNCH  Break through the floor";
    if(w->boost)return "Cart rush! Steer into the supports.";
    if(w->load>=GH_WRECK_FUEL)return "USE  Cart rush    Hold PUNCH to smash";
    return "PUNCH smash   PUNCH + USE winch";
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
    if(state.town.active)gh_people_strike(&state.crowd,x,y,radius,power,face);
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
    gh_wreck_course_launch(w,w->loaded,state.charge,&state.vx,&state.vy);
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
/* Cartoon street toughs patrol, then flee and leave a permit.
   Replays and abandoned jobs cannot farm route credit. */
static void wreck_guards(unsigned buttons){
    GhWreck *w=&state.wreck;
    for(int i=0;i<w->permit_required;++i){
        if(w->guard_phase[i]==2)continue;
        int home=(i?w->span[w->count-1].center:w->span[0].center)+91;
        if(w->guard_phase[i]==0){
            if(w->guard_stun[i])--w->guard_stun[i];
            else{
                int phase=(state.frame/5+i*9)%32;
                w->guard_x[i]=home+(phase<16?phase:32-phase)-8;
            }
            if(w->guard_rig[i].ticks)gh_r_tick_quality(&w->guard_rig[i],0,0,0,state.crowd.ragdolls);
            if(w->guard_delay[i])--w->guard_delay[i];
            /* Falling masonry can knock down a guard without touching
               the player's punch latch. Only nearby active spans matter. */
            if(w->section&&!w->guard_stun[i]){
                for(int j=0;j<w->count&&!w->guard_stun[i];j++){
                    GhCollapse *c=&w->span[j];
                    if(!c->active||gh_phys_abs(c->center-w->guard_x[i])>150)continue;
                    for(int k=0;k<c->count;k++){
                        GhBlock *b=&c->block[k];
                        if(b->phase!=GH_TUMBLE||gh_phys_abs(b->vx)+gh_phys_abs(b->vy)<48||
                            gh_phys_abs(b->x-w->guard_x[i])>b->w/2+8||
                            gh_phys_abs(b->y-(GH_GROUND-16))>b->h/2+15)continue;
                        w->guard_stun[i]=8;
                        if(state.crowd.ragdolls)gh_r_hit(&w->guard_rig[i],b->vx/3,b->vy/3);
                        if(w->guard_hp[i])--w->guard_hp[i];
                        if(!w->guard_hp[i])w->guard_phase[i]=1;
                        break;
                    }
                }
            }
            if(gh_phys_abs(state.x-w->guard_x[i])<=30&&state.y>=GH_GROUND-33){
                if((buttons&GH_PUNCH)||w->boost||w->flight){
                    if(!w->guard_stun[i]&&w->guard_phase[i]==0){
                        int power=w->boost||w->flight?2:1;
                        w->guard_hp[i]=(uint8_t)(w->guard_hp[i]>power?w->guard_hp[i]-power:0);
                        if(w->section){
                            w->guard_stun[i]=8;
                            if(state.crowd.ragdolls)gh_r_hit(&w->guard_rig[i],state.facing*(power==2?24:14),-9);
                        }
                        if(!w->guard_hp[i]){
                            w->guard_phase[i]=1;
                            gh_phys_burst(&state.physics,w->guard_x[i],GH_GROUND-12,state.facing,GH_MAT_METAL,0);
                            say("Guard fled! Recover the dropped permit.");
                        }
                    }
                }else if(!w->guard_stun[i]&&!w->guard_delay[i]&&state.grounded&&!w->tension&&w->guard_phase[i]==0){
                    int away=state.x<w->guard_x[i]?-1:1;
                    state.x=clamp(state.x+away*6,33,w->gate-16);
                    state.vx=0;w->guard_delay[i]=30;
                    say("Watch the guard. Punch or rush past.");
                }
            }
        }
        if(w->guard_phase[i]==1&&gh_phys_abs(state.x-w->guard_x[i])<=30&&state.y>=GH_GROUND-27){
            w->guard_phase[i]=2;++w->permit_taken;
            say("Permit recovered. Clear all structures and deliver.");
        }
    }
}
/* The tether reserves one existing pier. While it is taut the pier is
   still structural, and an intervening collapse can sever the connection.
   Once pulled free it leaves the load graph exactly once. */
static int wreck_winch(unsigned buttons,unsigned pressed,int dir){
    GhWreck *w=&state.wreck;
    if(!w->tension){
        if(!(pressed&GH_USE) || !(buttons&GH_PUNCH) || !state.grounded ||
           state.y!=GH_GROUND || w->boost || (buttons&GH_JUMP))return 0;
        int face=dir?dir:state.facing;
        int best=121;
        for(int i=0;i<w->count;++i){
            GhCollapse *c=&w->span[i];
            for(uint32_t bits=c->fixed&c->piers;bits;bits&=bits-1){
                int k=__builtin_ctz(bits),dx=(c->block[k].x-state.x)*face;
                if(dx<=0 || dx>=best)continue;
                best=dx;w->hook_span=i;w->hook_block=k;
            }
        }
        /* Prefer a live pier. Otherwise a second throw can recover a
           settled fragment, even from a heap on a surviving roof. */
        if(best>120)for(int i=0;i<w->count;i++){
            GhCollapse *c=&w->span[i];
            if(!c->broken)continue;
            for(int k=0;k<c->count;k++){
                const GhBlock *b=&c->block[k];
                int dx=(b->x-state.x)*face;
                if(b->phase!=GH_RUBBLE || dx<=0 || dx>=best)continue;
                best=dx;w->hook_span=i;w->hook_block=k;
            }
        }
        if(best>120)return 0;
        w->lob=0;
        state.facing=face;
        state.vx=state.jump_buffer=w->transfer=0;
    }
    GhCollapse *c=&w->span[w->hook_span];
    GhBlock *b=&c->block[w->hook_block];
    if((pressed&GH_JUMP) && (buttons&GH_USE))w->lob^=1;
    if(b->phase==GH_HELD){
        if(dir)state.facing=dir;
        int x=state.x+state.facing*16,y=state.y-29;
        if(w->tension<GH_WINCH_READY){
            int left=GH_WINCH_READY-w->tension++;
            b->x+=(x-b->x)/left;
            b->y+=(y-b->y)/left;
        }else{
            b->x=x;b->y=y;
        }
        b->tilt=state.facing*4;
        if(!(buttons&GH_USE)){
            /* Start inside the vacated bay so the normal swept side
               contact test sees even the closest adjacent support. */
            gh_wreck_throw(b,state.x,state.y,state.facing,w->lob);
            c->active=1;
            w->tension=w->lob=0;state.punch_ticks=8;
            gh_phys_kick(&state.physics,-state.facing,7);
            gh_phys_burst(&state.physics,b->x,b->y,state.facing,b->material,0);
        }
    }else if((b->phase!=GH_FIXED && b->phase!=GH_RUBBLE) || !(buttons&GH_USE)){
        w->tension=w->lob=0;
    }else if(++w->tension==GH_WINCH_PULL){
        if(b->phase==GH_FIXED){
            int before=c->broken;
            gh_collapse_release(c,w->hook_block,-state.facing*32,-18);
            b->phase=GH_HELD;
            gh_collapse_loads(c);
            wreck_collect(w,c,before);
        }else{
            /* This piece already left the load graph. No new credit,
               chain, fuel or support loss until it hits something. */
            b->phase=GH_HELD;
            b->supports=0;
        }
        state.impact_x=b->x;state.impact_y=b->y;
        gh_phys_burst(&state.physics,b->x,b->y,-state.facing,b->material,1);
        gh_phys_kick(&state.physics,state.facing,8);
    }
    return 1;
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
        }else if(wreck_winch(buttons,pressed,dir)){
            /* No walking or cart rush while holding a support. */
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
    wreck_guards(buttons);
    if(state.town.active){
        int shove=gh_people_step(&state.crowd,w,state.x,state.y,
                                  !!(buttons&GH_PUNCH)||w->boost||w->flight,state.frame);
        if(shove&&state.grounded&&!w->tension&&state.mode!=GH_CHARGE){
            int nx=clamp(state.x+shove,33,w->gate-16);
            state.x=gh_people_wall(w,state.x,state.y,nx);
        }
    }
    wreck_cart(w);
    gh_phys_tick(&state.physics,w->width,GH_GROUND,GH_ROOF,1,0,-1);
    if(gh_wreck_all(w) && state.x>=w->gate){
        if(state.town.active){
            if(w->section+1<w->sections){
                int n=w->number,catch_pad=state.grounded&&(buttons&GH_USE);
                wreck_begin(n,1);
                w->catch_pad=catch_pad;
                return;
            }
            if(state.campaign.active){
                /* Only this physical final-section gate can credit a
                   property; standalone town/arcade counters stay separate. */
                int expected=gh_campaign_property_at(state.campaign.cursor);
                if(expected==w->number){
                    state.campaign.cart=clamp(w->load,0,GH_WRECK_CAP);
                    ++state.campaign.cursor;
                }
                gh_campaign_resume();
                return;
            }
            int credited=gh_town_credit(&state.town,state.town.route,w->number);
            if(credited)state.town.cart=w->load;
            if(w->link){w->link=0;state.town.active=0;next_story();return;}
            town_enter(state.town.district,gh_town_door_x(state.town.route),state.town.origin);
            say(credited?(state.town.total==GH_WRECK_AREAS?"All city permits delivered!":"Permit delivered. Next address unlocked."):"Revisit complete. No duplicate permit.");
            return;
        }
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
