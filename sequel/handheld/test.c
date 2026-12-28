#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "runtime.h"
#include "../ds/clock.h"
#include "../ds/heap_bounds.h"
/* Exercise private raster primitives with controlled occlusion geometry as
   well as the public native scene renderer. No alternative renderer is used. */
#include "yard_render.c"
static GhHandheld hh;
static struct { uint32_t before;uint16_t image[256*192];uint32_t after; } frame;
static uint16_t saved[256*192];
static uint32_t hash(const uint16_t *p){
    uint32_t h=2166136261u;for(int i=0;i<256*192;i++)h=(h^p[i])*16777619u;return h;
}
static void write_image(const char *dir,const char *name){
    if(!dir)return;
    char path[512];snprintf(path,sizeof path,"%s/%s.ppm",dir,name);FILE *f=fopen(path,"wb");assert(f);
    fprintf(f,"P6\n256 192\n255\n");
    for(int i=0;i<256*192;i++){
        uint16_t c=frame.image[i];unsigned char rgb[3]={(unsigned char)((c&31)*255/31),
            (unsigned char)(((c>>5)&31)*255/31),(unsigned char)(((c>>10)&31)*255/31)};
        assert(fwrite(rgb,1,3,f)==3);
    }
    assert(!fclose(f));
}
static void update(unsigned keys,unsigned ticks){
    (void)ghh_update(&hh,(GhHandheldInput){.keys=keys},ticks);hh.dirty=0;
}
static void tap(unsigned keys){update(keys,1);update(0,1);}
static void controls(void){
    GhYardControls c={0};GhHandheldInput in={.keys=HH_UP|HH_RIGHT};
    YardPad p=ghh_yard_pad(&c,in,0,1);assert(p.keys==(Y_UP|Y_RIGHT)&&p.x==0&&p.y==0);
    in.keys|=HH_SELECT;p=ghh_yard_pad(&c,in,0,1);assert(!p.keys&&p.x>0&&p.y<0);
    in=(GhHandheldInput){.ctr=1,.move_x=-100,.move_y=100,.keys=HH_RIGHT};
    p=ghh_yard_pad(&c,in,0,1);assert(p.keys==(Y_UP|Y_LEFT)&&p.x>0&&p.y==0);
    p=ghh_yard_pad(&c,in,1,1);assert((p.keys&(Y_UP|Y_LEFT|Y_RIGHT))==(Y_UP|Y_LEFT|Y_RIGHT));
    c=(GhYardControls){0};in=(GhHandheldInput){.touch=1,.touch_x=80,.touch_y=75};
    p=ghh_yard_pad(&c,in,0,1);assert(!p.x&&!p.y);
    in.touch_x=90;in.touch_y=69;p=ghh_yard_pad(&c,in,0,0);assert(!p.x&&!p.y);
    in.touch=0;p=ghh_yard_pad(&c,in,0,1);assert(p.x>0&&p.y<0);
    p=ghh_yard_pad(&c,in,0,1);assert(!p.x&&!p.y);
    in=(GhHandheldInput){.touch=1,.touch_x=200,.touch_y=145};
    p=ghh_yard_pad(&c,in,0,1);assert(p.keys==Y_X);
    unsigned phase=0;assert(gh_ds_clock_steps32(&phase,GH_DS_TIMER_HZ/2)==4);
    assert(phase==4u*GH_DS_TIMER_HZ);
    assert(gh_ds_clock_steps32(&phase,UINT32_MAX)==4);assert(phase==4u*GH_DS_TIMER_HZ);
    uintptr_t brk=0;
    assert(gh_ds_heap_adjust(&brk,0x2000000,0x2010000,8)==(void *)(uintptr_t)0x2000000&&brk==0x2000008);
    assert(gh_ds_heap_adjust(&brk,0x2000000,0x2010000,0x10000)==(void *)UINTPTR_MAX&&brk==0x2000008);
    assert(gh_ds_heap_adjust(&brk,0x2000000,0x2010000,-8)==(void *)(uintptr_t)0x2000008&&brk==0x2000000);
    assert(gh_ds_heap_adjust(&brk,0x2000000,0x2010000,PTRDIFF_MIN)==(void *)UINTPTR_MAX&&brk==0x2000000);
    /* A half-second interval spans four old timer wraps and remains visible
       to the32bit clock instead of becoming a near-zero elapsed sample. */
    puts("HH_CONTROLS_PASS DS move/look/touch, CirclePad separation,32bit timing");
}
static void hub_dispatch(void){
    assert(hh.yard.active&&hh.yard.hub&&!hh.yard.board);
    if(!yard_hub_dispatch(&hh.yard)){update(HH_UP,8);update(0,1);}
    assert(yard_hub_dispatch(&hh.yard));tap(HH_Y);assert(hh.yard.board==4);
}
static void hub_practice(void){
    hub_dispatch();tap(HH_DOWN);tap(HH_DOWN);tap(HH_A);
    assert(hh.yard.active&&!hh.yard.hub&&hh.yard.board==1&&!hh.yard.story);
}
static void menus(void){
    gh_init();memset(&hh,0,sizeof hh);
    const int x=gh_state()->x,area=gh_state()->area;
    tap(HH_START);assert(hh.menu&&!hh.yard.active);
    tap(HH_DOWN);assert(hh.row==HH_CITY);
    update(HH_A,1);assert(hh.yard.active&&hh.yard.hub&&!hh.yard.board&&hh.yard.pitch==0);
    update(HH_A,3);assert(!hh.yard.board&&hh.yard.vy==0);update(0,1);
    tap(HH_Y);assert(!hh.yard.board); /* The spawn is outside dispatch reach. */
    hub_practice();
    for(int job=0;job<Y_JOBS;job++){
        while(hh.yard.cursor!=job)tap(HH_DOWN);
        tap(HH_A);assert(hh.yard.active&&!hh.yard.board&&hh.yard.job==job);
        Vec start=hh.yard.eye;update(HH_UP,3);update(0,1);
        assert(fabsf(hh.yard.eye.x-start.x)+fabsf(hh.yard.eye.z-start.z)>.05f);
        update(HH_SELECT|HH_RIGHT,2);update(0,1);assert(fabsf(hh.yard.yaw)>.01f);
        tap(HH_Y);assert(hh.yard.board);
    }
    update(HH_B,1);assert(hh.yard.active&&hh.yard.hub&&!hh.menu);
    update(HH_B,1);assert(!gh_state()->punch_ticks&&hh.yard.fist<=0);
    assert(gh_state()->x==x&&gh_state()->area==area);
    update(0,1);hub_dispatch();tap(HH_DOWN);update(HH_A,1);
    assert(!hh.yard.active&&gh_state()->x==x&&gh_state()->area==area);
    update(HH_A,2);assert(gh_state()->grounded);update(0,1);
    tap(HH_B);assert(gh_state()->punch_ticks>0);
    /* Touch reaches the same physical dispatcher and then the job cards. */
    tap(HH_START);
    GhHandheldInput touch={.touch=1,.touch_x=80,.touch_y=82};
    ghh_update(&hh,touch,1);assert(hh.yard.active&&hh.yard.hub&&!hh.yard.board);
    ghh_update(&hh,(GhHandheldInput){0},1);update(HH_UP,8);update(0,1);
    touch.touch_y=178;ghh_update(&hh,touch,0);assert(hh.yard.board==4);
    ghh_update(&hh,(GhHandheldInput){0},1);
    touch.touch_y=HH_HUB_TOP+2*HH_HUB_STEP+5;ghh_update(&hh,touch,0);assert(hh.yard.board==1&&!hh.yard.hub);
    ghh_update(&hh,(GhHandheldInput){0},1);
    touch.touch_y=45+5*17+5;ghh_update(&hh,touch,1);assert(!hh.yard.board&&hh.yard.job==5);
    puts("HH_MENU_PASS physical hub dispatch,all6 practice jobs,button/touch navigation,held input return");
}
static void story_transitions(void){
    for(int job=0;job<Y_JOBS;job++){
        gh_init();memset(&hh,0,sizeof hh);
        /* Seed only the completed campaign boundary. This unit test checks
           the adapter handoff; shared mission tests establish completion. */
        GhState *campaign=(GhState *)(void *)gh_state();
        campaign->story_done=job+2;campaign->wharf_done=1;
        campaign->area=GH_WHARF;campaign->x=GH_STORY_GATE;
        campaign->y=GH_GROUND;campaign->grounded=1;
        assert(gh_story_yard_job(campaign)==job);
        update(HH_X,1);update(HH_X,4);
        assert(hh.yard.active&&hh.yard.story&&!hh.yard.board&&hh.yard.job==job);
        assert(!hh.yard.charging&&campaign->area==GH_WHARF);
        update(0,1);tap(HH_Y);tap(HH_B);
        assert(!hh.yard.active&&!hh.yard.story&&campaign->story_done==job+2);
        assert(campaign->area==GH_WHARF);
        tap(HH_X);assert(hh.yard.active&&hh.yard.story);
        hh.yard.done=1; /* Completed-job result delivered to this adapter. */
        update(HH_START,1);
        assert(!hh.yard.active&&!hh.yard.story&&!hh.menu);
        assert(campaign->area==GH_WORKSITE&&campaign->work_story==job+3);
        update(HH_START,1);assert(!hh.menu);
        update(0,1);
    }
    puts("HH_STORY_ADAPTER_PASS all6 entry mappings, unfinished cancel, completed campaign return, held Start");
}
/* A mandatory mission cannot be replaced by touching a different card or
   by an adapter presenting an out-of-date selection to the shared yard. */
static void mandatory_job_selection(void){
    for(int origin=1;origin<=2;origin++)for(int job=0;job<Y_JOBS;job++){
        gh_init();memset(&hh,0,sizeof hh);
        yard_enter_story(&hh.yard,job,(YardPad){.connected=1});
        hh.yard.story=origin;
        tap(HH_Y);assert(hh.yard.board==1);
        int other=(job+1)%Y_JOBS;
        GhHandheldInput touch={.touch=1,.touch_x=80,.touch_y=45+other*17+5};
        ghh_update(&hh,touch,1);
        assert(hh.yard.active&&hh.yard.job==job&&hh.yard.story==origin);
        assert(hh.yard.cursor==job);
        ghh_update(&hh,(GhHandheldInput){0},1);
        hh.yard.board=1;hh.yard.cursor=other;
        yard_update(&hh.yard,(YardPad){.connected=1,.keys=Y_A},0);
        assert(hh.yard.job==job&&hh.yard.cursor==job&&hh.yard.story==origin);
    }
    puts("HH_MANDATORY_SELECTION_PASS all6jobs,oldstory/campaign,touch and stale cursor");
}
/* Valid save fixtures enter the production restore path. Boundary values
   below are literal route requirements, not derived by the scheduler. */
static void campaign_restore_checkpoint(int cursor){
    uint8_t checkpoint[16]={'G','H','C','1',1,0,
        (uint8_t)cursor,(uint8_t)(cursor>>8),0,0,0,0,0,0,0,0};
    uint32_t sum=2166136261u;
    for(int i=0;i<12;i++)sum=(sum^checkpoint[i])*16777619u;
    for(int i=0;i<4;i++)checkpoint[12+i]=(uint8_t)(sum>>(8*i));
    assert(gh_campaign_restore(checkpoint,sizeof checkpoint));
    assert(gh_campaign_cursor()==cursor&&!gh_campaign_active());
}
static void campaign_checkpoint(int cursor){
    gh_init();memset(&hh,0,sizeof hh);campaign_restore_checkpoint(cursor);
}
static void restored_story_kit(void){
    for(int job=0;job<Y_JOBS;job++){
        campaign_checkpoint(251);
        GhState *story=(GhState *)(void *)gh_state();
        story->story_done=job+2;story->wharf_done=1;story->area=GH_WHARF;
        story->x=GH_STORY_GATE;story->y=GH_GROUND;story->grounded=1;
        assert(!hh.yard.campaignKit&&!hh.yard.unlocked&&!hh.yard.cleared);
        tap(HH_X);
        assert(hh.yard.active&&hh.yard.story==1&&hh.yard.job==job&&!hh.yard.hub);
        assert(hh.yard.campaignKit&&hh.yard.unlocked&&!hh.yard.cleared);
        tap(HH_Y);tap(HH_R);assert(hh.yard.tools);tap(HH_X);
        assert(hh.yard.story==1&&hh.yard.job==job&&hh.yard.tools);
        assert(hh.yard.campaignKit&&hh.yard.unlocked&&!hh.yard.cleared);
        tap(HH_Y);tap(HH_B);
        assert(!hh.yard.active&&story->area==GH_WHARF&&story->story_done==job+2);
        assert(gh_campaign_cursor()==251&&!gh_campaign_active()&&!hh.yard.cleared);
    }
    puts("HH_RESTORED_STORY_KIT_PASS direct legacy entry,all6 jobs,equip/rebuild,zero practice stamps,independent checkpoint");
}
static void campaign_menu_entry(void){
    campaign_checkpoint(0);
    update(HH_X,1);assert(hh.yard.active&&hh.yard.hub&&!hh.yard.board);
    update(HH_X,4);assert(!hh.yard.charging);update(0,1);
    hub_dispatch();update(HH_A,1);
    assert(!hh.menu&&!hh.yard.active&&gh_campaign_active()&&gh_state()->area==GH_CAMPAIGN);
    update(HH_A,4);assert(!hh.yard.active&&gh_campaign_cursor()==0);
    update(0,1);tap(HH_X);
    assert(hh.yard.active&&hh.yard.story==2&&hh.yard.job==0&&!hh.yard.charging);
    puts("HH_CAMPAIGN_MENU_PASS market Use,physical dispatch,briefing,fresh Use,held launch isolation");
}
static void hub_context(void){
    campaign_checkpoint(0);tap(HH_X);
    assert(hh.yard.hub&&!hh.yard.story&&!hh.yard.done);
    hh.yard.trainDown=hh.yard.towerDown=1;update(0,1);
    assert(!hh.yard.done&&!hh.yard.cleared&&!gh_campaign_cursor());
    tap(HH_START);assert(hh.yard.board==2);tap(HH_LEFT);assert(hh.yard.board==3);
    tap(HH_RIGHT);assert(hh.yard.board==2);tap(HH_B);assert(!hh.yard.board&&hh.yard.hub);
    /* Bounded visibility fixtures exercise the real ray, conversation and
       context selection without waiting for the crowd's patrol RNG. */
    hh.yard.eye=(Vec){0,1.86f,-20};hh.yard.aim=(Vec){0,0,1};hh.yard.people.count=1;
    YPerson *person=hh.yard.people.active;
    *person=(YPerson){.p={0,0,-18},.id=13,.visible=1};
    update(HH_Y,0);assert(hh.yard.talkTicks==300&&hh.yard.talkKind==0&&hh.yard.talk==13);
    update(0,0);person->alarm=1;update(HH_Y,0);assert(hh.yard.talkKind==1);
    update(0,0);person->alarm=0;hh.yard.hubMissions=1;update(HH_Y,0);assert(hh.yard.talkKind==2);
    update(0,0);hh.yard.talkTicks=0;person->enemy=1;update(HH_Y,0);assert(!hh.yard.talkTicks);
    update(0,0);person->enemy=0;person->visible=0;update(HH_Y,0);assert(!hh.yard.talkTicks);
    update(0,0);person->visible=1;person->p.z=-22;update(HH_Y,0);assert(!hh.yard.talkTicks);
    update(0,0);person->p.z=-16;update(HH_Y,0);assert(!hh.yard.talkTicks);
    update(0,0);person->p.z=-18;
    hh.yard.body[hh.yard.count++]=(Piece){.p={0,1.5f,-19},.r={.7f,1.5f,.2f},.kind=Y_CRATE,.state=Y_FIXED,.group=-1};
    update(HH_Y,0);assert(!hh.yard.talkTicks);
    assert(!hh.yard.board&&!gh_campaign_cursor());
    campaign_checkpoint(0);tap(HH_X);hub_dispatch();tap(HH_DOWN);tap(HH_DOWN);tap(HH_DOWN);tap(HH_A);
    assert(!hh.yard.active&&gh_state()->area==GH_TOWN&&!gh_campaign_active());
    puts("HH_HUB_PASS no objectives/credit,options,visible facing civilians,calm/fear/clear dialogue,wall obstruction,district route");
}
static void hub_side_view_returns(void){
    const int rows[]={0,1,3};
    for(unsigned route=0;route<sizeof rows/sizeof *rows;route++){
        campaign_checkpoint(1);tap(HH_X);hub_dispatch();
        uint8_t before[GH_CAMPAIGN_SAVE_BYTES],after[GH_CAMPAIGN_SAVE_BYTES];
        gh_campaign_encode(before);
        int bay=hh.yard.building[1].first;
        assert(yard_furniture_damage(&hh.yard,bay,0,.56f,(Vec){0}));
        hh.yard.body[bay].broken|=1u<<13; /* Physical-state fixture. */
        Piece damaged=hh.yard.body[bay];
        YardFurnitureState furnishing=hh.yard.furnishings[bay][0];
        Vec position=hh.yard.eye;float time=hh.yard.time;
        for(int row=0;row<rows[route];row++)tap(HH_DOWN);
        tap(HH_A);assert(!hh.yard.active&&hh.yard.hub);
        update(HH_RIGHT,4);update(0,1);
        tap(HH_START);tap(HH_DOWN);update(HH_A,0);
        assert(hh.yard.active&&hh.yard.hub&&!hh.yard.board&&!hh.menu);
        assert(!memcmp(&damaged,&hh.yard.body[bay],sizeof damaged));
        assert(!memcmp(&furnishing,&hh.yard.furnishings[bay][0],sizeof furnishing));
        assert(!memcmp(&position,&hh.yard.eye,sizeof position)&&hh.yard.time==time);
        assert(gh_campaign_cursor()==1&&!gh_campaign_active());
        gh_campaign_encode(after);assert(!memcmp(before,after,sizeof before));
        update(HH_A,0);assert(!hh.yard.vy&&!hh.yard.charging);
        /* Both explicit Restart paths discard only the suspended visit. */
        update(0,0);hub_dispatch();tap(HH_DOWN);tap(HH_A);
        assert(!hh.yard.active&&hh.yard.hub);
        if(route&1){tap(HH_START);tap(HH_DOWN);tap(HH_DOWN);tap(HH_DOWN);tap(HH_A);}
        else tap(HH_START|HH_SELECT);
        assert(!hh.yard.hub&&!hh.yard.active&&gh_campaign_cursor()==1);
        gh_campaign_encode(after);assert(!memcmp(before,after,sizeof before));
        tap(HH_START);tap(HH_DOWN);update(HH_A,0);
        assert(hh.yard.hub&&hh.yard.eye.z==-14&&hh.yard.time==0);
        assert(!hh.yard.body[bay].broken&&hh.yard.furnishings[bay][0].state==Y_FIXED);
    }
    puts("HH_HUB_RETURN_PASS public campaign/story/district trips retain damaged city and position; both restart paths reset visit, preserve checkpoint");
}
static void hub_retry(void){
    campaign_checkpoint(251);gh_campaign_resume();gh_campaign_set_save_status(GH_CAMPAIGN_SAVE_FAILED);
    tap(HH_START);tap(HH_DOWN);tap(HH_A);
    assert(hh.yard.hub&&!gh_campaign_active()&&gh_campaign_cursor()==251);
    hub_dispatch();assert(yard_hub_rows(&hh.yard)==6);
    char next[40];yard_hub_next(&hh.yard,next);assert(!strcmp(next,"NEXT: DAWN EXPRESS"));
    for(int i=0;i<4;i++)tap(HH_DOWN);
    update(HH_A,1);assert(hh.yard.request==5&&hh.yard.active&&hh.yard.board==4);
    hh.yard.request=0; /* Platform consumes this one-shot storage request. */
    update(HH_A,3);assert(!hh.yard.request);update(0,1);
    gh_campaign_set_save_status(GH_CAMPAIGN_SAVED);ghh_campaign_status(&hh);
    assert(yard_hub_rows(&hh.yard)==5);tap(HH_A);
    assert(hh.yard.active&&hh.yard.hub&&!hh.yard.board&&!hh.yard.request);
    hh.yard.hubMissions=2;yard_hub_next(&hh.yard,next);assert(!strcmp(next,"NEXT: PROPERTY 251"));
    hh.yard.hubLevels=1001;hh.yard.hubMissions=6;yard_hub_next(&hh.yard,next);assert(!strcmp(next,"CAMPAIGN COMPLETE"));
    puts("HH_HUB_RETRY_PASS failed-only action,inactive checkpoint reconciliation,one request per press,success hides retry");
}
static void hub_menu_charge(void){
    for(int options=0;options<2;options++)for(int keep_held=0;keep_held<2;keep_held++){
        campaign_checkpoint(0);tap(HH_X);update(HH_UP,8);update(0,1);
        assert(hh.yard.hub&&yard_hub_dispatch(&hh.yard));
        for(int i=0;i<45;i++)update(HH_X,1);
        assert(hh.yard.charging&&!hh.yard.flying);
        update(HH_X|(options?HH_START:HH_Y),1);
        assert(hh.yard.board==(options?2:4));
        assert(!hh.yard.charging&&!hh.yard.charge&&!hh.yard.flying);
        update(keep_held?HH_X:0,1);update(HH_B|(keep_held?HH_X:0),1);
        assert(!hh.yard.board&&!hh.yard.flying);
        update(keep_held?HH_X:0,4);update(0,1);
        assert(!hh.yard.charging&&!hh.yard.charge&&!hh.yard.flying);
        for(int i=0;i<45;i++)update(HH_X,1);
        assert(hh.yard.charging);update(0,1);assert(hh.yard.flying);
    }
    puts("HH_HUB_MENU_CHARGE_PASS dispatch/options cancel charge,release or hold through resume,fresh charge still launches");
}
static void hub_menu_grip(void){
    for(int options=0;options<2;options++)for(int held=0;held<2;held++){
        campaign_checkpoint(0);tap(HH_X);update(HH_UP,8);update(0,1);
        /* Supply one finite loose component; actual X input performs the
           hook and catch. Menu input must safely drop it without a throw. */
        hh.yard.fragments.count=1;
        YFragment *part=hh.yard.fragments.body;
        *part=(YFragment){.p={0,1.86f,hh.yard.eye.z+1.5f},.r={.2f,.2f,.2f},
            .state=2,.serial=71,.invMass=1,.material=YM_WOOD};
        for(int i=0;i<(held?5:1);i++)update(HH_X,1);
        assert(held?hh.yard.heldFragment==0:hh.yard.hookFragment==0);
        update(HH_X|(options?HH_START:HH_Y),1);
        assert(hh.yard.board==(options?2:4));
        assert(hh.yard.heldFragment<0&&hh.yard.hookFragment<0&&!hh.yard.fragments.pinnedSerial);
        assert(part->state!=3&&part->v.x==0&&part->v.y==0&&part->v.z==0);
        update(0,1);tap(HH_B);update(0,1);
        assert(!hh.yard.flying&&hh.yard.heldFragment<0&&hh.yard.hookFragment<0);
        assert(fabsf(part->v.x)<.01f&&fabsf(part->v.z)<.01f);
        assert(!(hh.yard.events&(1u<<Y_THROW)));
    }
    puts("HH_HUB_MENU_GRIP_PASS dispatch/options safely release real hooked/held component,unpin identity,no throw impulse");
}
static void campaign_objective_result(void){
    /* Seed the completed physical objective for each adapter boundary.
       yard_update, rather than this test, must produce its done edge.
       campaign_live_clear below clears Midnight with actual controls. */
    switch(hh.yard.job){
    case Y_NIGHT:hh.yard.trainDown=hh.yard.towerDown=1;break;
    case Y_DAWN:hh.yard.trainDown=hh.yard.delivered=1;break;
    case Y_FOUNDRY:hh.yard.rung=3;break;
    case Y_DOCKS:hh.yard.lanes=3;hh.yard.towerDown=1;break;
    case Y_ARCADE:hh.yard.progress=3;break;
    case Y_RUSH:hh.yard.progress=7;break;
    }
    assert(!hh.yard.done);
    update(0,1);assert(hh.yard.done);
}
static void campaign_same_checkpoint(const uint8_t expected[GH_CAMPAIGN_SAVE_BYTES]){
    uint8_t actual[GH_CAMPAIGN_SAVE_BYTES];gh_campaign_encode(actual);
    assert(!memcmp(expected,actual,sizeof actual));
}
static void campaign_transitions(void){
    static const int boundaries[]={0,251,502,753,1004,1006};
    static const int next_levels[]={1,251,501,751,1001,0};
    for(int job=0;job<6;job++){
        campaign_checkpoint(boundaries[job]);gh_campaign_resume();
        update(HH_X,0);update(HH_X,4);
        assert(hh.yard.active&&hh.yard.story==2&&hh.yard.job==job&&!hh.yard.charging);
        assert(!hh.yard.campaignEarned&&!yard_can_continue(&hh.yard));
        uint8_t pending[GH_CAMPAIGN_SAVE_BYTES];gh_campaign_encode(pending);
        assert(!gh_campaign_complete_job((job+1)%6));
        update(0,1);tap(HH_Y);tap(HH_L);
        assert(hh.yard.active&&hh.yard.board==1&&hh.yard.job==job&&!hh.yard.request);
        campaign_same_checkpoint(pending);
        tap(HH_A);update(HH_START,1);
        assert(hh.yard.active&&hh.yard.board==1&&hh.yard.story==2&&!hh.yard.request);
        update(HH_START,3);assert(hh.yard.board==1&&!hh.menu);
        campaign_same_checkpoint(pending);
        update(0,1);update(HH_B,1);
        assert(hh.yard.active&&hh.yard.hub&&!gh_campaign_active());
        assert(gh_campaign_cursor()==boundaries[job]&&gh_state()->area==GH_MARKET);
        assert(!hh.yard.campaignEarned&&!hh.yard.request);
        campaign_same_checkpoint(pending);
        update(HH_B,3);assert(!gh_state()->punch_ticks&&hh.yard.fist<=0&&!hh.yard.board&&!hh.menu);
        update(0,1);hub_dispatch();tap(HH_A);tap(HH_X);
        assert(hh.yard.active&&hh.yard.story==2);
        assert(hh.yard.unlocked==(job>0)&&!hh.yard.cleared&&!hh.yard.campaignEarned);
        if(job==Y_DAWN){
            tap(HH_Y);tap(HH_R);assert(hh.yard.tools);tap(HH_X);
            assert(hh.yard.tools&&hh.yard.unlocked&&!hh.yard.cleared&&!hh.yard.campaignEarned);
        }
        campaign_same_checkpoint(pending);
        for(int rebuild=0;rebuild<2;rebuild++)for(int exit=0;exit<3;exit++){
            campaign_checkpoint(boundaries[job]);gh_campaign_resume();tap(HH_X);
            campaign_objective_result();
            assert(gh_campaign_cursor()==boundaries[job]+1&&hh.yard.active&&!hh.yard.cleared);
            assert(hh.yard.campaignEarned&&yard_can_continue(&hh.yard));
            uint8_t earned[GH_CAMPAIGN_SAVE_BYTES];gh_campaign_encode(earned);
            assert(!gh_campaign_complete_job(job));
            update(0,2);campaign_same_checkpoint(earned);
            if(rebuild){
                /* A second physical clear of the rebuilt scene cannot
                   award another checkpoint. Rebuild once more before exit. */
                tap(HH_Y);tap(HH_X);
                assert(!hh.yard.done&&hh.yard.active&&hh.yard.campaignEarned);
                assert(hh.yard.job==job&&hh.yard.story==2&&yard_can_continue(&hh.yard));
                campaign_same_checkpoint(earned);campaign_objective_result();
                assert(!hh.yard.cleared&&!gh_campaign_complete_job(job));
                campaign_same_checkpoint(earned);
                tap(HH_Y);tap(HH_X);
                assert(!hh.yard.done&&hh.yard.campaignEarned&&yard_can_continue(&hh.yard));
            }
            unsigned held=exit==0?HH_B:exit==1?HH_L:HH_START;
            if(exit<2)tap(HH_Y);
            update(held,1);
            if(!exit){
                assert(hh.yard.active&&hh.yard.hub&&!gh_campaign_active());
                assert(gh_campaign_cursor()==boundaries[job]+1&&gh_state()->area==GH_MARKET);
                assert(!hh.yard.campaignEarned&&!hh.yard.request);
                campaign_same_checkpoint(earned);
                update(held,3);assert(!hh.menu&&!hh.yard.board&&hh.yard.fist<=0&&!gh_state()->punch_ticks);
                update(0,1);hub_dispatch();tap(HH_A);
            }else{
                assert(!hh.yard.active&&gh_campaign_active()&&!hh.yard.campaignEarned&&!hh.yard.request);
                update(held,3);assert(!hh.menu&&!gh_state()->punch_ticks);
            }
            assert(!hh.yard.active&&gh_campaign_active());
            assert(gh_campaign_level()==next_levels[job]);
            assert(gh_state()->area==(job==5?GH_CAMPAIGN:GH_WRECK));
            assert(gh_campaign_cursor()==boundaries[job]+1);
            assert(!gh_state()->story_done&&!gh_state()->jobs_completed&&!gh_town_total()&&!gh_wreck_progress());
            campaign_same_checkpoint(earned);
        }
    }
    assert(gh_campaign_complete());
    update(0,1);tap(HH_X);
    assert(hh.yard.active&&hh.yard.hub&&!gh_campaign_active()&&gh_campaign_complete());
    /* Leaving the current property through its physical left arch keeps
       its checkpoint and returns to the native hub. */
    campaign_checkpoint(1);gh_campaign_resume();
    for(int i=0;i<80&&gh_state()->x>GH_WRECK_ARCH+10;i++)update(HH_LEFT,1);
    update(0,1);tap(HH_X);
    assert(hh.yard.active&&hh.yard.hub&&!gh_campaign_active()&&gh_campaign_cursor()==1);
    /* Clearing the exact pending mission in practice never earns credit,
       and Start still opens Jobs even after its physical completion. */
    for(int job=0;job<6;job++){
        campaign_checkpoint(boundaries[job]);tap(HH_X);hub_practice();
        while(hh.yard.cursor!=job)tap(HH_DOWN);
        tap(HH_A);assert(hh.yard.job==job&&!hh.yard.story&&!hh.yard.campaignEarned);
        uint8_t pending[GH_CAMPAIGN_SAVE_BYTES];gh_campaign_encode(pending);
        campaign_objective_result();
        assert(!hh.yard.campaignEarned&&!yard_can_continue(&hh.yard)&&hh.yard.cleared==(1<<job));
        update(HH_START,1);assert(hh.yard.active&&hh.yard.board==1&&!hh.menu);
        update(HH_START,3);assert(hh.yard.board==1);
        update(0,1);tap(HH_L);assert(hh.yard.job==(job+1)%Y_JOBS&&!hh.yard.done);
        tap(HH_Y);tap(HH_B);assert(hh.yard.hub&&!gh_campaign_active());
        campaign_same_checkpoint(pending);
    }
    puts("HH_CAMPAIGN_TRANSITIONS_PASS literal 0/251/502/753/1004/1006; pending Leave/Continue; earned and rebuilt B/L/Start; identical checkpoints; no duplicate/practice awards; ending");
}
static void campaign_fresh_entries(void){
    /* Use real acceptance, then reuse the same Yard allocation for every
       fresh mode, including a same-number required job entry. */
    for(int mode=0;mode<4;mode++){
        campaign_checkpoint(0);gh_campaign_resume();tap(HH_X);campaign_objective_result();
        assert(hh.yard.campaignEarned);
        YardPad pad={.connected=1};
        if(mode==0)yard_enter_hub(&hh.yard,pad);
        else if(mode==1)yard_enter(&hh.yard,pad);
        else{
            yard_enter_story(&hh.yard,Y_NIGHT,pad);
            if(mode==3)hh.yard.story=2;
        }
        assert(!hh.yard.campaignEarned&&!hh.yard.done&&!yard_can_continue(&hh.yard));
    }
    campaign_checkpoint(0);gh_campaign_resume();tap(HH_X);campaign_objective_result();
    tap(HH_Y);update(HH_B|HH_START,1);
    assert(hh.yard.active&&hh.yard.hub&&!hh.yard.board&&!hh.menu);
    update(HH_START,3);assert(!hh.yard.board&&!hh.menu&&hh.yard.fist<=0);
    update(0,1);
    /* Restore the later Dawn boundary without zeroing the adapter. A
       previous accepted result must not authorize this pending launch. */
    campaign_restore_checkpoint(251);ghh_campaign_status(&hh);
    hub_dispatch();tap(HH_A);tap(HH_X);
    assert(hh.yard.story==2&&hh.yard.job==Y_DAWN&&!hh.yard.done&&!hh.yard.campaignEarned);
    tap(HH_Y);tap(HH_L);assert(hh.yard.active&&hh.yard.board==1&&gh_campaign_cursor()==251);
    tap(HH_A);tap(HH_START);assert(hh.yard.active&&hh.yard.board==1&&gh_campaign_cursor()==251);
    /* A physical result without its required ticket is rejected. Neither
       Continue control may turn that unaccepted result into another job. */
    ((GhState *)(void *)gh_state())->campaign.ticket=0;
    tap(HH_A);campaign_objective_result();
    assert(!hh.yard.campaignEarned&&!yard_can_continue(&hh.yard));
    tap(HH_Y);tap(HH_L);assert(hh.yard.active&&hh.yard.board==1&&hh.yard.job==Y_DAWN);
    tap(HH_A);tap(HH_START);assert(hh.yard.active&&hh.yard.board==1&&gh_campaign_cursor()==251);
    tap(HH_B);assert(hh.yard.hub&&!gh_campaign_active()&&gh_campaign_cursor()==251);
    puts("HH_CAMPAIGN_FRESH_ENTRY_PASS hub/practice/original/new required entries clear acceptance; later pending Dawn; rejected result; held B/Start");
}
static void campaign_touch_latch(void){
    campaign_checkpoint(0);gh_campaign_resume();
    GhHandheldInput touch={.touch=1,.touch_x=200,.touch_y=104};
    ghh_update(&hh,touch,0);assert(hh.yard.active&&hh.yard.story==2);
    touch.touch_y=145;
    for(int i=0;i<4;i++)ghh_update(&hh,touch,1);
    assert(!hh.yard.charging&&!hh.yard.flying);
    ghh_update(&hh,(GhHandheldInput){0},1);
    ghh_update(&hh,touch,1);assert(hh.yard.charging);
    puts("HH_CAMPAIGN_TOUCH_PASS held touch cannot charge across mission entry");
}
static void campaign_hold(unsigned keys,int ticks){while(ticks-->0)update(keys,1);}
static void campaign_live_clear(void){
    campaign_checkpoint(0);gh_campaign_resume();tap(HH_X);
    campaign_hold(HH_X,45);campaign_hold(0,160);
    assert(hh.yard.trainDown&&!hh.yard.done&&gh_campaign_cursor()==0);
    campaign_hold(HH_SELECT|HH_DOWN,22);
    campaign_hold(HH_X,45);campaign_hold(0,240);
    assert(hh.yard.done&&hh.yard.towerDown&&gh_campaign_cursor()==1);
    uint8_t checkpoint[GH_CAMPAIGN_SAVE_BYTES];gh_campaign_encode(checkpoint);
    update(HH_START,1);assert(!hh.yard.active&&gh_campaign_level()==1);
    assert(gh_state()->area==GH_WRECK&&gh_state()->wreck.sections==5);
    update(HH_START,3);assert(!hh.menu&&!gh_state()->punch_ticks);
    gh_init();assert(gh_campaign_restore(checkpoint,sizeof checkpoint));
    gh_campaign_resume();assert(gh_campaign_level()==1&&gh_state()->area==GH_WRECK);
    puts("HH_CAMPAIGN_LIVE_PASS actual Midnight clear,immediate checkpoint,held Continue,reload to property1");
}
static float angle_delta(float wanted,float actual){
    float delta=wanted-actual;
    while(delta>3.14159265f)delta-=6.28318531f;
    while(delta< -3.14159265f)delta+=6.28318531f;
    return delta;
}
static void aim_control(float yaw,float pitch,float tolerance){
    for(int i=0;i<120;i++){
        float ey=angle_delta(yaw,hh.yard.yaw),ep=pitch-hh.yard.pitch;
        if(fabsf(ey)<=tolerance&&fabsf(ep)<=tolerance){update(0,4);return;}
        unsigned keys=HH_SELECT|HH_L;
        if(fabsf(ey)>tolerance)keys|=ey>0?HH_RIGHT:HH_LEFT;
        if(fabsf(ep)>tolerance)keys|=ep>0?HH_UP:HH_DOWN;
        update(keys,4);
    }
    fprintf(stderr,"aim stalled %.3f,%.3f -> %.3f,%.3f\n",hh.yard.yaw,hh.yard.pitch,yaw,pitch);assert(0);
}
static void walk_control(float x,float z,float tolerance){
    int stalled=0;
    for(int i=0;i<120;i++){
        float dx=x-hh.yard.eye.x,dz=z-hh.yard.eye.z,distance=sqrtf(dx*dx+dz*dz);
        if(distance<tolerance){update(0,4);return;}
        float yaw=atan2f(dx,dz);
        if(fabsf(angle_delta(yaw,hh.yard.yaw))>.11f)aim_control(yaw,hh.yard.pitch,.06f);
        Vec before=hh.yard.eye;
        update(HH_UP|(distance<1.25f?HH_L:0),4);
        if(before.x==hh.yard.eye.x&&before.z==hh.yard.eye.z)stalled++;else stalled=0;
        if(stalled>8)break;
    }
    fprintf(stderr,"walk stalled %.3f,%.3f,%.3f -> %.3f,%.3f\n",hh.yard.eye.x,hh.yard.eye.y,hh.yard.eye.z,x,z);assert(0);
}
static void rooms_through_controls(void){
    gh_init();memset(&hh,0,sizeof hh);tap(HH_START);tap(HH_DOWN);tap(HH_A);hub_practice();tap(HH_A);
    GhHandheldProbe probe={0};ghh_observe(&hh,&probe,0);
    float dx=probe.door_x/1000.f,dz=probe.door_z/1000.f,sx=probe.stair_x/1000.f,sz=probe.stair_z/1000.f;
    float lx=probe.landing_x/1000.f,lz=probe.landing_z/1000.f;
    walk_control(0,dz,.48f);walk_control(dx,dz,.48f);walk_control(sx,sz,.25f);
    assert(hh.yard.interior>=0);walk_control(lx,lz,.3f);assert(hh.yard.eye.y>4.3f);
    walk_control(sx,sz,.3f);assert(hh.yard.eye.y<2.4f);
    float fx=probe.fixture_x/1000.f,fy=probe.fixture_y/1000.f,fz=probe.fixture_z/1000.f;
    walk_control(sx,fz,.3f);walk_control(fminf(fx+2.1f,sx+1.f),fz,.3f);
    float vx=fx-hh.yard.eye.x,vz=fz-hh.yard.eye.z;
    aim_control(atan2f(vx,vz),atan2f(fy-hh.yard.eye.y,sqrtf(vx*vx+vz*vz)),.022f);
    assert(hh.yard.targetPart>=0);
    for(int i=0;i<10&&!probe.spent;i++){
        ghh_observe(&hh,&probe,0);
        fx=probe.fixture_x/1000.f;fy=probe.fixture_y/1000.f;fz=probe.fixture_z/1000.f;
        vx=fx-hh.yard.eye.x;vz=fz-hh.yard.eye.z;
        aim_control(atan2f(vx,vz),atan2f(fy-hh.yard.eye.y,sqrtf(vx*vx+vz*vz)),.022f);
        update(HH_B,4);for(int j=0;j<8;j++)update(0,4);ghh_observe(&hh,&probe,0);
    }
    if(!probe.spent)fprintf(stderr,"fixture wanted%d/%d state%d,aimtarget%d/%d eye %.3f %.3f %.3f yaw%.3f pitch%.3f\n",probe.fixture_bay,probe.fixture_slot,hh.yard.furnishings[probe.fixture_bay][probe.fixture_slot].state,hh.yard.target,hh.yard.targetPart,hh.yard.eye.x,hh.yard.eye.y,hh.yard.eye.z,hh.yard.yaw,hh.yard.pitch);
    assert(probe.spent>0);
    printf("HH_ROOM_CONTROLS_PASS publicmenu,doorway,stairs,finitefurniture spent=%u\n",probe.spent);
}
static void raster_reset(void){
    make_materials();memset(depth,0,sizeof depth);memset(frame.image,0,sizeof frame.image);
    render=(Render){.pixels=frame.image,.w=256,.h=192,.lens=200,.hx=.64f,.hy=.48f,
        .cy=1,.cp=1,.limit=100,.bump=1};
    view_basis();
}
static void raster(void){
    frame.before=0x13579bdf;frame.after=0x2468ace0;
    raster_reset();
    box((Vec){0,0,4},(Vec){1,1,.4f},0,0,0x2040e0,YM_TILE,(Vec){0});
    box((Vec){0,0,2},(Vec){.4f,.4f,.4f},0,0,0xe04020,YM_BRICK,(Vec){0});
    memcpy(saved,frame.image,sizeof saved);
    raster_reset();
    box((Vec){0,0,2},(Vec){.4f,.4f,.4f},0,0,0xe04020,YM_BRICK,(Vec){0});
    box((Vec){0,0,4},(Vec){1,1,.4f},0,0,0x2040e0,YM_TILE,(Vec){0});
    assert(!memcmp(saved,frame.image,sizeof saved));
    uint16_t center=frame.image[96*256+128];assert((center&31)>(center>>10&31));
    Vertex near[]={{-.6f,-.2f,.05f,0,0},{.6f,-.2f,.6f,32,0},{.5f,.7f,.7f,32,32},{-.7f,.5f,.02f,0,32}};
    polygon(near,4,0x70da90,YM_TILE,-62,99,49);
    assert(render.stats.clipped>0&&render.stats.triangles>2);
    /* A subpixel grazing face can have a steep reciprocal-depth gradient;
       its large off-triangle intercept must not overflow32bit arithmetic. */
    triangle((Projected){10,10.499f,45000,0,0},(Projected){250,10.501f,50,32*50,0},
        (Projected){250,10.499f,100,32*100,32*100},0xffaa44,YM_STEEL,60,20,80);
    assert(frame.before==0x13579bdf&&frame.after==0x2468ace0);
    for(int m=0;m<MATERIALS;m++){
        unsigned lo=99,hi=0,changes=0;
        for(int v=0;v<32;v++)for(int u=0;u<32;u++){
            unsigned a=yard_handheld_material_sample(m,u,v,100,60,70);
            unsigned b=yard_handheld_material_sample(m,u,v,-100,-60,70);
            if(a<lo)lo=a;
            if(a>hi)hi=a;
            changes+=a!=b;
            assert(a==yard_handheld_material_sample(m,u+32,v-64,100,60,70));
        }
        assert(hi>lo+1&&changes>40);
    }
    puts("HH_RASTER_PASS reciprocaldepth order,near/frustum clipping,anchored normaltiles");
}
static void street_contact_test(void){
    static Yard y;
    y.people.count=1;
    YPerson *actor=y.people.active;
    *actor=(YPerson){.p={0,0,6},.rig=-1,.building=-1};
    for(int state=0;state<5;state++){
        actor->state=state==1?YP_FALLEN:YP_STANDING;
        actor->building=state==2?1:-1;
        actor->p.y=state==3?.08f:0;
        actor->p.z=state==4?26.f:6.f;
        raster_reset();render.eye.y=1.86f;
        population(&y);
        assert(street_shadows.count==(state==0));
        unsigned before=render.stats.faces;
        memcpy(saved,frame.image,sizeof saved);
        street_contacts(&y,0,4);
        assert(render.stats.faces==before+(state==0));
        if(!state){
            int changed=0;
            for(int i=0;i<256*192;i++)changed+=saved[i]!=frame.image[i];
            assert(changed>25);
            render.limit=(int)render.stats.faces;
            street_contacts(&y,0,4);
            assert(render.stats.faces==before+1);
        }
    }
    puts("HH_CONTACT_PASS articulated street actor, indoor/fallen/elevated/distant exclusions, face cap");
}
/* Reproduce the pressure spike after the tram clips the tower. When
   near fragments monopolised the frame the bottom of this view turned
   to sky, even at street level. Read the scene depth before HUD paint. */
static void collapse_coverage(void){
    static Yard y;
    yard_enter_story(&y,Y_NIGHT,(YardPad){.connected=1});
    for(int t=0;t<296;t++){
        YardPad pad={.connected=1,.keys=t<45||(t>=221&&t<266)?Y_X:0,
            .y=t>=205&&t<221?127:0};
        yard_update(&y,pad,1);
    }
    assert(y.trainDown&&y.fragments.count);
    y.eye=(Vec){0,12,-9};y.yaw=0;y.pitch=0;y.cutaway=0;y.interior=-1;
    for(int low=0;low<=1;low++){
        yard_handheld_draw(&y,frame.image,low);
        unsigned lit=0,total=0,upper=0;
        for(int r=0;r<render.h;r++)for(int c=0;c<render.w;c++){
            int solid=depth[r*render.w+c]!=0;
            if(r>=render.h*3/4){total++;lit+=solid;}
            if(r<render.h/2)upper+=solid;
        }
        assert(lit*10>total*9&&upper>total/5);
        assert(render.stats.faces<=render.stats.face_limit);
        printf("HH_COLLAPSE_COVERAGE_PASS %d pixels wide, ground %u/%u, skyline %u, faces %u/%u\n",
            render.w,lit,total,upper,render.stats.faces,render.stats.face_limit);
    }
}
static void scenes(const char *dir){
    static Yard y;uint32_t job_hash[Y_JOBS];clock_t start=clock();
    for(int job=0;job<Y_JOBS;job++){
        memset(&y,0,sizeof y);yard_enter_story(&y,job,(YardPad){.connected=1});
        for(int i=0;i<4;i++)yard_update(&y,(YardPad){.connected=1},1);
        for(int low=0;low<=1;low++){
            yard_handheld_draw(&y,frame.image,low);GhYardRenderStats s=yard_handheld_stats();
            assert(s.width==(low?128u:256u)&&s.faces>20&&s.faces<=s.face_limit&&s.pixels>1000&&s.bump_pixels>0);
            assert(frame.before==0x13579bdf&&frame.after==0x2468ace0);
            char name[64];snprintf(name,sizeof name,"%s-job-%d",low?"ds":"3ds",job+1);write_image(dir,name);
            if(!low)job_hash[job]=hash(frame.image);
            printf("HH_SCENE job=%d profile=%s faces=%u furniture=%u people=%u pixels=%u scratch=%u\n",job,low?"CPU-low":"3DS-CPU",s.faces,s.furniture,s.people,s.pixels,s.scratch_bytes);
        }
    }
    for(int a=0;a<Y_JOBS;a++)for(int b=a+1;b<Y_JOBS;b++)assert(job_hash[a]!=job_hash[b]);
    memset(&y,0,sizeof y);yard_enter_story(&y,0,(YardPad){.connected=1});
    int bay=y.building[1].first;
    y.eye=(Vec){-14.1f,1.86f,-17.34f};y.yaw=-1.5707963f;y.pitch=-.36f;
    y.interior=bay;y.floor=0;y.settings=Y_HIDE_HINTS|Y_HIDE_MODEL;
    yard_handheld_draw(&y,frame.image,0);GhYardRenderStats interior=yard_handheld_stats();
    assert(interior.furniture>0);write_image(dir,"room-bump-on");memcpy(saved,frame.image,sizeof saved);
    y.settings|=Y_NO_BUMP;yard_handheld_draw(&y,frame.image,0);write_image(dir,"room-bump-off");
    int different=0;for(int i=0;i<256*192;i++)different+=saved[i]!=frame.image[i];
    assert(different>500&&yard_handheld_stats().bump_pixels==0);
    y.settings&=~Y_NO_BUMP;int count=yard_furniture_remaining(&y,bay);assert(count>0);
    YardFurnishing parts[Y_FURNITURE_SLOTS];int n=yard_furnishings(&y,bay,parts);
    for(int i=0;i<n;i++)if(parts[i].state!=Y_SPENT)yard_furniture_damage(&y,bay,parts[i].slot,100,(Vec){0});
    assert(yard_furniture_remaining(&y,bay)<count);
    int remaining=yard_furniture_remaining(&y,bay);
    for(int i=0;i<n;i++)yard_furniture_damage(&y,bay,parts[i].slot,100,(Vec){0});
    assert(yard_furniture_remaining(&y,bay)<=remaining);
    yard_handheld_draw(&y,frame.image,0);write_image(dir,"room-damaged");
    assert(frame.before==0x13579bdf&&frame.after==0x2468ace0);
    printf("HH_SCENES_PASS all6jobs,rendered furnishings,finite inventory,bumpdelta=%d,hostseconds=%.3f\n",different,(double)(clock()-start)/CLOCKS_PER_SEC);
}
static void hub_scenes(const char *dir){
    campaign_checkpoint(251);ghh_enter_hub(&hh,(GhHandheldInput){0},0);
    for(int low=0;low<=1;low++){
        hh.yard.hub=0;yard_handheld_draw(&hh.yard,frame.image,low);memcpy(saved,frame.image,sizeof saved);
        hh.yard.hub=1;yard_handheld_draw(&hh.yard,frame.image,low);
        GhYardRenderStats stats=yard_handheld_stats();assert(stats.faces<=stats.face_limit);
        int changed=0;
        for(int row=67;row<122;row++)for(int col=77;col<180;col++)changed+=frame.image[row*256+col]!=saved[row*256+col];
        assert(changed>100); /* World marker, below the separate flat title. */
        write_image(dir,low?"city-hub-ds":"city-hub-3ds");
    }
    hub_dispatch();ghh_draw_yard_panel(frame.image,&hh.yard,0);write_image(dir,"city-dispatch");
    gh_campaign_set_save_status(GH_CAMPAIGN_SAVE_FAILED);ghh_campaign_status(&hh);
    for(int i=0;i<4;i++)tap(HH_DOWN);
    ghh_draw_yard_panel(frame.image,&hh.yard,0);write_image(dir,"city-dispatch-save-failed");
    puts("HH_HUB_RENDER_PASS physical dispatch marker in both native profiles,unchanged face caps");
}
int main(int argc,char **argv){
    if(argc>1&&!strcmp(argv[1],"--campaign-exit")){campaign_transitions();campaign_fresh_entries();return 0;}
    controls();menus();story_transitions();mandatory_job_selection();restored_story_kit();campaign_menu_entry();hub_context();hub_side_view_returns();hub_retry();hub_menu_charge();hub_menu_grip();campaign_transitions();campaign_fresh_entries();campaign_touch_latch();campaign_live_clear();rooms_through_controls();raster();street_contact_test();collapse_coverage();scenes(argc>1?argv[1]:NULL);hub_scenes(argc>1?argv[1]:NULL);return 0;
}
