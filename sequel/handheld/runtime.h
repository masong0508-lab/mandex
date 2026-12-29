#ifndef GH_HANDHELD_RUNTIME_H
#define GH_HANDHELD_RUNTIME_H
#include "../core/input_latch.h"
#include "yard_ui.h"
typedef struct {
    Yard yard;
    GhInputLatch input;
    GhPresentCache presentation;
    GhYardControls controls;
    unsigned previous,blocked,touch_previous;
    int menu,row,guide,dirty,clock_reset,muted;
} GhHandheld;
/* Read-only ROM observation point. Tests drive public buttons and touch;
   counters distinguish simulation work from complete presentations. */
typedef struct {
    uint32_t active,job,board,menu,ticks,frames;
    int32_t x,y,z,yaw,pitch,interior,floor,target,part,held,done;
    uint32_t render_ticks,faces,people,furniture;
    uint32_t polls,charge,flying,spent;
    int32_t door_x,door_z,stair_x,stair_z,landing_x,landing_z;
    int32_t fixture_x,fixture_y,fixture_z,fixture_bay,fixture_slot;
    int32_t fixture_state;
    uint32_t simulation_ticks,stage_prepare,stage_near,stage_props,stage_ground,stage_far,stage_ui;
    uint32_t gpu_vertices,gpu_polygons,gpu_overflow;
    uint32_t stage_fragments,stage_population,stage_objects;
} GhHandheldProbe;
static inline void ghh_observe(const GhHandheld *h,volatile GhHandheldProbe *p,unsigned ticks){
    const Yard *y=&h->yard;
    if(y->active&&(!p->active||p->job!=(unsigned)y->job)){
        Vec door=yard_door(y,1,.6f),stair=yard_visit_target(y,1,1),landing=yard_visit_target(y,1,2);
        p->door_x=(int)(door.x*1000);p->door_z=(int)(door.z*1000);
        p->stair_x=(int)(stair.x*1000);p->stair_z=(int)(stair.z*1000);
        p->landing_x=(int)(landing.x*1000);p->landing_z=(int)(landing.z*1000);
        int bay=y->building[1].first;YardFurnishing parts[Y_FURNITURE_SLOTS];int n=yard_furnishings(y,bay,parts);
        float nearest=-1e9f;p->fixture_bay=bay;p->fixture_slot=-1;
        for(int i=0;i<n;i++)if(parts[i].p.y<2.5f&&parts[i].r.y*parts[i].r.z>.04f&&
            parts[i].p.x+parts[i].r.x>nearest){
            const YardFurnishing *f=parts+i;nearest=f->p.x+f->r.x;p->fixture_slot=f->slot;
            p->fixture_x=(int)(f->p.x*1000);p->fixture_y=(int)(f->p.y*1000);p->fixture_z=(int)(f->p.z*1000);
        }
    }
    p->active=(uint32_t)y->active;p->job=(uint32_t)y->job;p->board=(uint32_t)y->board;p->menu=(uint32_t)h->menu;p->ticks+=ticks;
    p->x=(int32_t)(y->eye.x*1000);p->y=(int32_t)(y->eye.y*1000);p->z=(int32_t)(y->eye.z*1000);
    p->yaw=(int32_t)(y->yaw*1000);p->pitch=(int32_t)(y->pitch*1000);p->interior=y->interior;p->floor=y->floor;
    p->target=y->target;p->part=y->targetPart;p->held=y->held;p->done=y->done;
    p->polls++;p->charge=(uint32_t)(y->charge*1000);p->flying=(uint32_t)y->flying;
    p->spent=0;
    if(p->fixture_bay>=0&&p->fixture_bay<y->count)
        for(int i=0;i<Y_FURNITURE_SLOTS;i++)p->spent+=y->furnishings[p->fixture_bay][i].state==Y_SPENT;
    if(y->active&&p->fixture_slot>=0&&
       (y->body[p->fixture_bay].state!=Y_FIXED||y->furnishings[p->fixture_bay][p->fixture_slot].state!=Y_FIXED)){
        YardFurnishing f;
        if(yard_furniture_at(y,p->fixture_bay,p->fixture_slot,&f)){
            p->fixture_x=(int)(f.p.x*1000);p->fixture_y=(int)(f.p.y*1000);p->fixture_z=(int)(f.p.z*1000);p->fixture_state=f.state;
        }
    }
}
static inline unsigned ghh_campaign_keys(GhHandheldInput in){
    unsigned k=ghh_navigation(in),a=0;
    if(k&HH_LEFT)a|=GH_LEFT;
    if(k&HH_RIGHT)a|=GH_RIGHT;
    if(k&HH_A)a|=GH_JUMP;
    if(k&HH_B)a|=GH_PUNCH;
    if(k&HH_X)a|=GH_USE;
    if(in.touch){
        int x=in.touch_x,y=in.touch_y;
        if(y>=45&&y<78){if(x>=16&&x<124)a|=GH_LEFT;if(x>=132&&x<240)a|=GH_RIGHT;}
        if(y>=85&&y<132){if(x>=16&&x<87)a|=GH_JUMP;if(x>=93&&x<163)a|=GH_PUNCH;if(x>=169&&x<240)a|=GH_USE;}
    }
    return a;
}
static inline void ghh_reset_adapter(GhHandheld *h,unsigned held){
    h->blocked=held;h->input=(GhInputLatch){0};h->presentation.shown=0;
    h->controls=(GhYardControls){.touch_previous=h->touch_previous};h->clock_reset=1;h->dirty=1;
}
static inline void ghh_campaign_status(GhHandheld *h){
    Yard *y=&h->yard;
    int status=gh_native_save_status(gh_campaign_save_status(),y->profileSave);
    if(y->hubLevels!=gh_campaign_cleared()||y->hubMissions!=gh_campaign_missions()||y->hubSave!=status)h->dirty=1;
    y->hubLevels=gh_campaign_cleared();y->hubMissions=gh_campaign_missions();y->hubSave=status;
    if(y->hubMissions){y->campaignKit=1;y->unlocked=1;}
}
static inline void ghh_enter_hub(GhHandheld *h,GhHandheldInput in,unsigned navigation){
    ghh_reset_adapter(h,navigation);
    gh_campaign_suspend();
    if(gh_campaign_missions())h->yard.campaignKit=1;
    yard_enter_hub(&h->yard,ghh_yard_pad(&h->controls,in,0,0));
    ghh_campaign_status(h);
}
/* A completed job is earned before any menu action can rebuild it. The
   accepted result survives Yard.done being reset until the adapter exits. */
static inline void ghh_campaign_result(GhHandheld *h){
    if(h->yard.story==2&&!h->yard.campaignEarned&&h->yard.done&&
       gh_campaign_complete_job(h->yard.job)){
        h->yard.campaignEarned=1;h->dirty=1;
    }
}
/* Return true when a picture is required. The campaign is never stepped
   while a menu or native job is open. Mode exits block held buttons. */
static inline int ghh_update(GhHandheld *h,GhHandheldInput in,unsigned ticks){
    unsigned navigation=ghh_navigation(in),pressed=navigation&~h->previous;
    h->previous=navigation;h->blocked&=navigation;
    int touch_press=in.touch&&!h->touch_previous;
    h->touch_previous=(unsigned)in.touch;
    h->clock_reset=0;
    if(h->yard.active){
        ghh_campaign_result(h);
        int board=h->yard.board,cursor=h->yard.cursor,option=h->yard.option,hub=h->yard.hub;
        int talking=h->yard.talkTicks>0;
        int tools=h->yard.tools;YPeopleSettings people=h->yard.people.prefs;
        unsigned settings=h->yard.settings;
        GhHandheldInput yard_input=in;
        if(in.touch&&h->controls.touch_previous){yard_input.touch=0;touch_press=0;}
        if(!in.touch)h->controls.touch_previous=0;
        YardPad pad=ghh_yard_pad(&h->controls,yard_input,board,ticks);
        if(touch_press&&hub&&!board&&in.touch_y>=172)pad.keys|=Y_Y;
        if(touch_press&&board){
            if(board==4&&in.touch_y>=HH_HUB_TOP&&in.touch_y<HH_HUB_TOP+yard_hub_rows(&h->yard)*HH_HUB_STEP){
                h->yard.cursor=(in.touch_y-HH_HUB_TOP)/HH_HUB_STEP;pad.keys|=Y_A;
            }else if(board!=4&&in.touch_y>=24&&in.touch_y<41){pad.keys|=Y_RIGHT;}
            else if(board==1&&in.touch_y>=45&&in.touch_y<147){
                int job=(in.touch_y-45)/17;
                if(!h->yard.story||job==h->yard.job){h->yard.cursor=job;pad.keys|=Y_A;}
            }else if(board==2&&in.touch_y>=45&&in.touch_y<150){
                h->yard.option=(h->yard.option<5?0:5)+(in.touch_y-45)/21;pad.keys|=Y_A;
            }
        }
        yard_update(&h->yard,pad,ticks);
        ghh_campaign_result(h);
        if(!h->yard.active){
            int story=h->yard.story,job=h->yard.job,done=h->yard.done,request=h->yard.request;
            h->yard.story=0;h->yard.request=0;ghh_reset_adapter(h,navigation);
            if(hub){
                if(request==1)gh_campaign_resume();
                else if(request==2&&gh_campaign_active())gh_campaign_suspend();
                else if(request==4)gh_hub_districts();
            }else if(story==2){
                if(request==Y_REQUEST_CONTINUE&&h->yard.campaignEarned)gh_campaign_resume();
                else ghh_enter_hub(h,in,navigation);
                h->yard.campaignEarned=0;
            }else if(story==1&&done&&gh_story_yard_job(gh_state())==job){gh_step(0);gh_step(GH_USE);gh_step(0);}
            else if(!story)ghh_enter_hub(h,in,navigation);
            return 1;
        }
        int changed=board!=h->yard.board||cursor!=h->yard.cursor||option!=h->yard.option||settings!=h->yard.settings||
            hub!=h->yard.hub||talking!=(h->yard.talkTicks>0)||tools!=h->yard.tools||memcmp(&people,&h->yard.people.prefs,sizeof people);
        if(changed)h->dirty=1;
        if(board!=h->yard.board)h->clock_reset=1;
        return changed||(!h->yard.board&&ticks)||h->dirty;
    }
    unsigned chord=HH_START|HH_SELECT;
    if((navigation&chord)==chord&&(pressed&chord)){
        h->menu=h->guide=0;h->yard.hub=0;
        ghh_reset_adapter(h,navigation);gh_step(GH_RESTART);return 1;
    }
    if(pressed&HH_START){
        h->menu=!h->menu;h->guide=0;h->row=0;ghh_reset_adapter(h,navigation);return 1;
    }
    if(h->menu){
        if(pressed&HH_L){h->muted=!h->muted;h->dirty=1;}
        if(touch_press&&in.touch_y>=HH_MENU_TOP&&in.touch_y<HH_MENU_TOP+HH_MENU_ROWS*HH_MENU_STEP){
            h->row=(in.touch_y-HH_MENU_TOP)/HH_MENU_STEP;pressed|=HH_A;
        }
        if(h->guide){if(pressed&(HH_A|HH_B|HH_X)){h->guide=0;h->dirty=1;}}
        else if(pressed&HH_B){h->menu=0;ghh_reset_adapter(h,navigation);}
        else if(pressed&(HH_UP|HH_DOWN)){
            h->row=(h->row+(pressed&HH_DOWN?1:HH_MENU_ROWS-1))%HH_MENU_ROWS;h->dirty=1;
        }else if(pressed&HH_A){
            if(h->row==HH_GUIDE){h->guide=1;h->dirty=1;}
            else{
                int row=h->row;h->menu=0;ghh_reset_adapter(h,navigation);
                if(row==HH_CITY)ghh_enter_hub(h,in,navigation);
                if(row==HH_RESTART){h->yard.hub=0;gh_step(GH_RESTART);}
            }
        }
        return h->dirty;
    }
    GhHandheldInput unblocked=in;unblocked.keys&=~h->blocked;
    if(h->blocked&(HH_LEFT|HH_RIGHT|HH_UP|HH_DOWN))unblocked.move_x=unblocked.move_y=0;
    /* Touch gestures used to dismiss a menu cannot leak into Use. */
    if(in.touch&&h->controls.touch_previous)unblocked.touch=0;
    if(!in.touch)h->controls.touch_previous=0;
    unsigned actions=ghh_campaign_keys(unblocked);
    if(gh_wreck_entrance(gh_state())&&(actions&GH_USE)&&!(actions&(GH_JUMP|GH_PUNCH))&&!(h->input.polled&GH_USE)){
        ghh_enter_hub(h,in,navigation);return 1;
    }
    int campaign=gh_campaign_job();
    if(campaign>=0&&(actions&GH_USE)&&!(actions&(GH_JUMP|GH_PUNCH))&&
       !(h->input.polled&GH_USE)&&gh_campaign_begin_job(campaign)){
        ghh_reset_adapter(h,navigation);
        if(gh_campaign_missions())h->yard.campaignKit=1;
        yard_enter_story(&h->yard,campaign,ghh_yard_pad(&h->controls,in,0,0));
        h->yard.story=2;return 1;
    }
    int story=gh_story_yard_job(gh_state());
    if(story>=0&&(actions&GH_USE)&&!(actions&(GH_JUMP|GH_PUNCH))&&!(h->input.polled&GH_USE)){
        ghh_reset_adapter(h,navigation);
        if(gh_campaign_missions())h->yard.campaignKit=1;
        yard_enter_story(&h->yard,story,ghh_yard_pad(&h->controls,in,0,0));return 1;
    }
    int campaign_active=gh_campaign_active(),area=gh_state()->area;
    gh_advance_input(&h->input,actions,ticks);
    if(campaign_active&&!gh_campaign_active()){
        ghh_enter_hub(h,in,navigation);return 1;
    }
    if(campaign_active!=gh_campaign_active()||(campaign_active&&area!=gh_state()->area))
        ghh_reset_adapter(h,navigation);
    return h->dirty||gh_present_needed(&h->presentation,gh_state(),ticks);
}
#endif
