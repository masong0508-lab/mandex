/* Run the shipping console entry point with real adapter input mapping
   and simulated PowerVR memory. Only the core and wall clock are mocked. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <kos.h>
#include "../core/market.h"
#include "pixels.h"
#include "menu.h"
#include "sound.h"

enum { DM_640x480 = 1, PM_RGB565 = 2, PVR_LIST_OP_POLY = 0, PVR_FILTER_NONE = 0 };
int stub_snd_plays;
static uint16_t source[GH_WIDTH*GH_HEIGHT];
static uint16_t *uploaded,*last_texture;
static int vertices,frame=-1,steps,draws,vblanks,presented,initialized;
static GhState state;
static const Yard *native_yard;
static maple_device_t controller;
static cont_state_t pad;
enum { SKIP=0, GAME=1, MENU=2, BOARD=3, JOB=4, OBJECTIVE=5, LEGACY_KIT=6,
       DAWN_LAUNCH=7, RUSH_LAUNCH=8, FROZEN=-1 };
enum { FIXTURE_L=1u<<20 }; /* Delivered through the real analogue trigger. */
enum { LEGACY_KIT_TOGGLE=4, LEGACY_RESET_FRAME=9 };
/* One virtual VBlank per poll. A frozen menu must never call gh_step;
   an unchanged menu must also skip drawing and uploading a texture. */
static const struct { int connected,stick,stick_y;unsigned keys;int expected,paint,scale; } input[]={
    /* Restored campaign entitlement must reach a direct original-story
       bridge before the player has ever opened the hub. */
    {1,0,0,CONT_X,FROZEN,LEGACY_KIT,0},
    {1,0,0,CONT_X,FROZEN,JOB,0},
    {1,0,0,0,FROZEN,JOB,0},
    {1,0,0,CONT_Y,FROZEN,BOARD,0},
    {1,0,0,0,FROZEN,BOARD,0}, /* R equips the restored kit. */
    {1,0,0,CONT_X,FROZEN,LEGACY_KIT,0}, /* Rebuild retains it. */
    {1,0,0,CONT_X,FROZEN,JOB,0},
    {1,0,0,CONT_Y,FROZEN,BOARD,0},
    {1,0,0,CONT_B,FROZEN,GAME,GH_DC_PIXEL},
    {0,0,0,0,0,GAME,GH_DC_PIXEL},
    {1,0,0,CONT_DPAD_LEFT,GH_LEFT,GAME,GH_DC_PIXEL},
    {1,0,0,CONT_DPAD_RIGHT|CONT_A,GH_RIGHT|GH_JUMP,GAME,GH_DC_PIXEL},
    {1,-100,0,CONT_B,GH_LEFT|GH_PUNCH,GAME,GH_DC_PIXEL},
    {1,100,0,CONT_X,GH_RIGHT|GH_USE,GAME,GH_DC_PIXEL},
    {1,8,0,CONT_Y,0,GAME,GH_DC_PIXEL},
    {1,40,0,0,0,GAME,GH_DC_PIXEL},
    {1,41,0,0,GH_RIGHT,GAME,GH_DC_PIXEL},
    {1,35,0,0,GH_RIGHT,GAME,GH_DC_PIXEL},
    {1,-42,0,0,GH_LEFT,GAME,GH_DC_PIXEL},
    {1,-29,0,0,GH_LEFT,GAME,GH_DC_PIXEL},
    {1,-28,0,0,0,GAME,GH_DC_PIXEL},
    {1,-127,0,CONT_DPAD_RIGHT,GH_RIGHT,GAME,GH_DC_PIXEL},
    {1,-35,0,0,0,GAME,GH_DC_PIXEL},
    {1,60,0,CONT_A|CONT_X,GH_RIGHT|GH_JUMP|GH_USE,GAME,GH_DC_PIXEL},
    {0,0,0,0,0,GAME,GH_DC_PIXEL},
    {1,35,0,0,0,GAME,GH_DC_PIXEL},
    {1,0,0,CONT_START,FROZEN,MENU,GH_DC_PIXEL}, /* open */
    {1,0,0,CONT_START,FROZEN,SKIP,GH_DC_PIXEL},
    {1,0,0,0,FROZEN,SKIP,GH_DC_PIXEL},
    {1,0,80,0,FROZEN,MENU,GH_DC_PIXEL}, /* analog down to field guide */
    {1,0,45,0,FROZEN,SKIP,GH_DC_PIXEL}, /* hysteresis, no second move */
    {1,0,80,0,FROZEN,SKIP,GH_DC_PIXEL}, /* jitter above threshold */
    {1,0,0,0,FROZEN,SKIP,GH_DC_PIXEL},
    {1,0,0,CONT_A,FROZEN,MENU,GH_DC_PIXEL}, /* guide */
    {1,0,0,CONT_A,FROZEN,SKIP,GH_DC_PIXEL},
    {1,0,0,0,FROZEN,SKIP,GH_DC_PIXEL},
    {1,0,0,CONT_B,FROZEN,MENU,GH_DC_PIXEL}, /* back to list */
    {1,0,0,0,FROZEN,SKIP,GH_DC_PIXEL},
    {1,0,0,CONT_DPAD_DOWN,FROZEN,MENU,GH_DC_PIXEL}, /* restart row */
    {1,0,0,0,FROZEN,SKIP,GH_DC_PIXEL},
    {1,0,0,CONT_A,FROZEN,MENU,GH_DC_PIXEL}, /* confirm */
    {1,0,0,0,FROZEN,SKIP,GH_DC_PIXEL},
    {1,0,0,CONT_B,FROZEN,MENU,GH_DC_PIXEL}, /* cancel */
    {1,0,0,0,FROZEN,SKIP,GH_DC_PIXEL},
    {1,0,0,CONT_DPAD_UP,FROZEN,MENU,GH_DC_PIXEL},
    {1,0,0,0,FROZEN,SKIP,GH_DC_PIXEL},
    {1,0,0,CONT_DPAD_UP,FROZEN,MENU,GH_DC_PIXEL},
    {1,0,0,0,FROZEN,SKIP,GH_DC_PIXEL},
    {1,0,0,CONT_A,0,GAME,GH_DC_PIXEL}, /* resume without leaking jump */
    {1,0,0,CONT_A,0,GAME,GH_DC_PIXEL},
    {1,0,0,0,0,GAME,GH_DC_PIXEL},
    {1,0,0,CONT_A,GH_JUMP,GAME,GH_DC_PIXEL},
    {1,0,0,CONT_START|CONT_Y,GH_RESTART,GAME,GH_DC_PIXEL},
    {1,0,0,CONT_START|CONT_Y,0,GAME,GH_DC_PIXEL},
    {1,0,0,CONT_START,0,GAME,GH_DC_PIXEL},
    {1,0,0,0,0,GAME,GH_DC_PIXEL},
    {1,0,0,CONT_START,FROZEN,MENU,GH_DC_PIXEL},
    {1,0,0,0,FROZEN,SKIP,GH_DC_PIXEL},
    {1,0,0,CONT_X,FROZEN,MENU,GH_DC_PIXEL}, /* original restart shortcut */
    {1,0,0,0,FROZEN,SKIP,GH_DC_PIXEL},
    {1,0,0,CONT_A,GH_RESTART,GAME,GH_DC_PIXEL},
    {1,0,0,CONT_A,0,GAME,GH_DC_PIXEL},
    {1,0,0,0,0,GAME,GH_DC_PIXEL},
    {0,0,0,0,0,GAME,GH_DC_PIXEL},
    {1,0,0,CONT_START,FROZEN,MENU,GH_DC_PIXEL},
    {1,0,0,0,FROZEN,SKIP,GH_DC_PIXEL},
    {1,0,-80,0,FROZEN,MENU,GH_DC_PIXEL}, /* analog up wraps to display row */
    {1,0,0,0,FROZEN,SKIP,GH_DC_PIXEL},
    {1,0,0,CONT_A,FROZEN,MENU,GH_DC_TV_SAFE},
    {1,0,0,CONT_A,FROZEN,SKIP,GH_DC_TV_SAFE}, /* hold must not cycle */
    {1,0,0,0,FROZEN,SKIP,GH_DC_TV_SAFE},
    {1,0,0,CONT_A,FROZEN,MENU,GH_DC_FULL},
    {1,0,0,0,FROZEN,SKIP,GH_DC_FULL},
    {1,0,0,CONT_START,0,GAME,GH_DC_FULL},
    {1,0,0,0,0,GAME,GH_DC_FULL},
    {1,0,0,CONT_START,FROZEN,MENU,GH_DC_FULL},
    {1,0,0,0,FROZEN,SKIP,GH_DC_FULL},
    {1,0,0,CONT_DPAD_UP,FROZEN,MENU,GH_DC_FULL},
    {1,0,0,0,FROZEN,SKIP,GH_DC_FULL},
    {1,0,0,CONT_A,FROZEN,MENU,GH_DC_PIXEL},
    {1,0,0,0,FROZEN,SKIP,GH_DC_PIXEL},
    {1,0,0,CONT_B,0,GAME,GH_DC_PIXEL},
    {1,0,0,0,0,GAME,GH_DC_PIXEL},
    {1,0,0,CONT_START,FROZEN,MENU,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,MENU,0},
    {1,0,0,0,FROZEN,SKIP,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,MENU,0},
    /* Physical hub -> Practice, then mandatory launch, abort, real done
       edge, rebuild after earning it, and B -> Hub -> dispatch -> next. */
    {1,0,0,CONT_A,FROZEN,JOB,0},
    {1,0,0,CONT_A,FROZEN,JOB,0},
    {1,0,0,0,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_Y,FROZEN,BOARD,0},
    {1,0,0,0,FROZEN,SKIP,0},
    {1,0,0,CONT_DPAD_DOWN,FROZEN,BOARD,1},
    {1,0,0,0,FROZEN,SKIP,0},
    {1,0,0,CONT_DPAD_DOWN,FROZEN,BOARD,2},
    {1,0,0,CONT_A,FROZEN,BOARD,0},
    {1,0,0,CONT_A,FROZEN,SKIP,0},
    {1,0,0,CONT_DPAD_DOWN,FROZEN,BOARD,1},
    {1,0,0,CONT_A,FROZEN,JOB,1},
    {1,0,0,CONT_A,FROZEN,JOB,1},
    {1,0,0,CONT_START,FROZEN,BOARD,1},
    {1,0,0,CONT_B,FROZEN,JOB,0},
    {1,0,0,CONT_B,FROZEN,JOB,0},
    {1,0,0,0,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_Y,FROZEN,BOARD,0},
    {1,0,0,0,FROZEN,SKIP,0},
    {1,0,0,CONT_A,FROZEN,GAME,0},
    {1,0,0,CONT_A,0,GAME,0},
    {1,0,0,0,0,GAME,0},
    {1,0,0,CONT_X,FROZEN,JOB,0},
    {1,0,0,CONT_X,FROZEN,JOB,0},
    {1,0,0,0,FROZEN,JOB,0},
    {1,0,0,CONT_Y,FROZEN,BOARD,0},
    {1,0,0,CONT_B,FROZEN,JOB,0},
    {1,0,0,0,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_Y,FROZEN,BOARD,0},
    {1,0,0,0,FROZEN,SKIP,0},
    {1,0,0,CONT_A,FROZEN,GAME,0},
    {1,0,0,0,0,GAME,0},
    {1,0,0,CONT_X,FROZEN,JOB,0},
    {1,0,0,0,FROZEN,OBJECTIVE,0},
    {1,0,0,0,FROZEN,JOB,0},
    {1,0,0,CONT_Y,FROZEN,BOARD,0},
    {1,0,0,CONT_X,FROZEN,JOB,0},
    {1,0,0,CONT_Y,FROZEN,BOARD,0},
    {1,0,0,CONT_B,FROZEN,JOB,0},
    {1,0,0,CONT_B,FROZEN,JOB,0},
    {1,0,0,0,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_DPAD_UP,FROZEN,JOB,0},
    {1,0,0,CONT_Y,FROZEN,BOARD,0},
    {1,0,0,0,FROZEN,SKIP,0},
    {1,0,0,CONT_A,FROZEN,GAME,0},
    {1,0,0,CONT_A,0,GAME,0},
    {1,0,0,0,0,GAME,0},
    {1,0,0,CONT_B,GH_PUNCH,GAME,0},
    {1,0,0,0,0,GAME,0},
    /* A later required Dawn launch cannot inherit Midnight's result.
       Pending L is rejected; pending Start opens Jobs. After acceptance,
       two Rebuilds and a repeated physical clear still award only once. */
    {1,0,0,CONT_X,FROZEN,DAWN_LAUNCH,1},
    {1,0,0,CONT_X,FROZEN,JOB,1},
    {1,0,0,0,FROZEN,JOB,1},
    {1,0,0,CONT_Y,FROZEN,BOARD,1},
    {1,0,0,FIXTURE_L,FROZEN,SKIP,0},
    {1,0,0,0,FROZEN,SKIP,0},
    {1,0,0,CONT_A,FROZEN,JOB,1},
    {1,0,0,CONT_START,FROZEN,BOARD,1},
    {1,0,0,0,FROZEN,SKIP,0},
    {1,0,0,CONT_A,FROZEN,JOB,1},
    {1,0,0,0,FROZEN,OBJECTIVE,1},
    {1,0,0,0,FROZEN,JOB,1},
    {1,0,0,CONT_Y,FROZEN,BOARD,1},
    {1,0,0,CONT_X,FROZEN,JOB,1},
    {1,0,0,0,FROZEN,OBJECTIVE,1},
    {1,0,0,0,FROZEN,JOB,1},
    {1,0,0,CONT_Y,FROZEN,BOARD,1},
    {1,0,0,CONT_X,FROZEN,JOB,1},
    {1,0,0,CONT_Y,FROZEN,BOARD,1},
    {1,0,0,FIXTURE_L,FROZEN,GAME,0}, /* Explicit L Continue after Rebuild. */
    {1,0,0,FIXTURE_L,0,GAME,0},
    {1,0,0,0,0,GAME,0},
    /* Rush Hour Continue reaches ending, including Start and B held
       together across the native-to-side-view handoff. */
    {1,0,0,CONT_X,FROZEN,RUSH_LAUNCH,0},
    {1,0,0,CONT_X,FROZEN,JOB,0},
    {1,0,0,0,FROZEN,OBJECTIVE,0},
    {1,0,0,0,FROZEN,JOB,0},
    {1,0,0,CONT_Y,FROZEN,BOARD,5},
    {1,0,0,CONT_X,FROZEN,JOB,0},
    {1,0,0,CONT_START|CONT_B,FROZEN,GAME,0},
    {1,0,0,CONT_START|CONT_B,0,GAME,0},
    {1,0,0,CONT_START,0,GAME,0},
    {1,0,0,0,0,GAME,0},
    {1,0,0,CONT_B,GH_PUNCH,GAME,0},
    {1,0,0,CONT_START,FROZEN,MENU,0},
    {1,0,0,0,FROZEN,SKIP,0},
    {1,0,0,0,FROZEN,MENU,0}, /* L mutes */
    {1,0,0,0,FROZEN,SKIP,0}, /* held */
    {1,0,0,0,FROZEN,SKIP,0},
    {1,0,0,0,FROZEN,MENU,0} /* L restores sound */
};
enum { MUTE_FRAME=sizeof input/sizeof input[0]-4 };
static unsigned total_steps,total_draws,total_skips,total_paused;
static unsigned campaign_begins,campaign_completions,campaign_suspends;
static const uint16_t colors[]={0x801f,0x83e0,0xfc00,0xffff};

maple_device_t *maple_enum_type(int index,int function){
    assert(index==0&&function==MAPLE_FUNC_CONTROLLER);
    if(frame>=0){
        assert(steps==(input[frame].expected!=FROZEN));
        assert(draws==(input[frame].paint!=SKIP));
        assert(presented==draws&&vblanks==1);
        if(frame>=MUTE_FRAME && frame<MUTE_FRAME+3){
            int before=stub_snd_plays;
            sound_play(Y_LOW,32);
            assert(!sound_enabled() && stub_snd_plays==before);
        }
        total_steps+=steps;total_draws+=draws;
        total_skips+=!draws;total_paused+=!steps;
    }
    if(++frame==(int)(sizeof input/sizeof input[0])){
        assert(stub_snd_plays>0 && sound_enabled());
        assert(campaign_begins==4&&campaign_completions==3&&campaign_suspends==2);
        assert(state.campaign.cursor==1007&&state.campaign.active&&!state.campaign.ticket&&state.area==GH_CAMPAIGN);
        assert(native_yard&&!native_yard->active&&!native_yard->campaignEarned);
        int before=stub_snd_plays;
        sound_play(Y_LOW,32);sound_play(Y_LOW,32);sound_play(Y_HIGH,224);
        assert(stub_snd_plays==before+2);
        sound_tick(26);sound_play(Y_LOW,32);
        assert(stub_snd_plays==before+3);
        printf("GH_DC_ADAPTER_PASS polls=%d ticks=%u draws=%u skipped=%u frozen=%u\n",
               frame,total_steps,total_draws,total_skips,total_paused);
        puts("GH_DC_CAMPAIGN_EXIT_PASS actual main; B Hub/dispatch/next; pending Dawn; rebuilt L/Start Continue; duplicate clear; ending; held B/Start");
        exit(0);
    }
    if(frame==LEGACY_RESET_FRAME){
        assert(state.campaign.cursor==251&&!state.campaign.active&&state.story_done==2);
        state=(GhState){0}; /* Start the independent original input fixture. */
    }
    if(input[frame].paint==DAWN_LAUNCH||input[frame].paint==RUSH_LAUNCH){
        assert(native_yard&&!native_yard->active&&!native_yard->campaignEarned);
        assert(state.campaign.active&&!state.campaign.ticket&&state.area==GH_WRECK);
        assert(state.campaign.cursor==(input[frame].paint==DAWN_LAUNCH?1:252));
        /* Seed only the next fixture's schedule boundary. Adapter and
           Yard allocations remain live, so stale acceptance is visible. */
        state.campaign.cursor=input[frame].paint==DAWN_LAUNCH?251:1006;
        state.area=GH_CAMPAIGN;
    }
    steps=draws=vblanks=presented=0;
    return input[frame].connected?&controller:NULL;
}
void *maple_dev_status(maple_device_t *device){
    assert(device==&controller);
    pad.buttons=input[frame].keys&~FIXTURE_L;pad.joyx=input[frame].stick;pad.joyy=input[frame].stick_y;
    pad.ltrig=(input[frame].keys&FIXTURE_L)||frame==MUTE_FRAME||frame==MUTE_FRAME+1||frame==MUTE_FRAME+3?255:0;
    pad.rtrig=frame==LEGACY_KIT_TOGGLE?255:0;
    return &pad;
}
static uint16_t dc_reference(unsigned v){
    return (uint16_t)(0x8000u|((v&31u)<<10)|(v&0x03e0u)|((v>>10)&31u));
}
static void check_pixel_pairs(void){
    uint16_t in[7],out[7];
    for(unsigned v=0;v<65536u;++v){
        for(unsigned j=0;j<7;++j)in[j]=(uint16_t)(v*17u+j*7919u);
        out[0]=out[6]=0x1234u;
        gh_dc_pixels(out+1,in+1,5);
        assert(out[0]==0x1234u&&out[6]==0x1234u);
        for(unsigned j=1;j<=5;++j)assert(out[j]==dc_reference(in[j]));
    }
    puts("DC_PIXEL_PAIR_PASS all 65536 values with offset and odd tail");
}
static void check_vertical_stick(void){
    for(int y=-128;y<=127;++y){
        unsigned a=gh_dc_menu_vertical(y,0),u=gh_dc_menu_vertical(y,GH_DC_UP),d=gh_dc_menu_vertical(y,GH_DC_DOWN);
        assert(a==(y<=-64?GH_DC_UP:y>=64?GH_DC_DOWN:0));
        assert(u==(y<-32?GH_DC_UP:y>=64?GH_DC_DOWN:0));
        assert(d==(y>32?GH_DC_DOWN:y<=-64?GH_DC_UP:0));
    }
}
void gh_init(void){
    check_pixel_pairs();check_vertical_stick();initialized=1;
    state.campaign.cursor=251;state.story_done=2;state.wharf_done=1;state.area=GH_WHARF;
    state.x=GH_STORY_GATE;state.y=GH_GROUND;state.grounded=1;
}
const GhState *gh_state(void){return &state;}
/* Contract doubles let the real console loop exercise the shared service
   without replacing its own input, pause, native world or result edge. The
   full scheduler/codec is covered by core and handheld real-core tests. */
int gh_campaign_cursor(void){return state.campaign.cursor;}
int gh_campaign_missions(void){return gh_campaign_jobs_before(state.campaign.cursor);}
int gh_campaign_cleared(void){return state.campaign.cursor-gh_campaign_missions();}
int gh_campaign_save_status(void){return GH_CAMPAIGN_MEMORY;}
int gh_campaign_active(void){return state.campaign.active;}
int gh_campaign_job(void){return state.campaign.active&&state.area==GH_CAMPAIGN?gh_campaign_mission_at(state.campaign.cursor):-1;}
void gh_campaign_resume(void){
    state.campaign.active=1;state.campaign.ticket=0;
    state.area=state.campaign.cursor==1007||gh_campaign_mission_at(state.campaign.cursor)>=0?GH_CAMPAIGN:GH_WRECK;
}
void gh_campaign_suspend(void){
    if(!state.campaign.active)return;
    campaign_suspends++;state.campaign.active=state.campaign.ticket=0;state.area=GH_MARKET;
}
void gh_hub_districts(void){state.campaign.active=0;state.area=GH_TOWN;}
int gh_campaign_begin_job(int job){
    assert(job>=0&&job<6&&gh_campaign_job()==job&&!state.campaign.ticket);
    campaign_begins++;state.campaign.ticket=job+1;return 1;
}
int gh_campaign_complete_job(int job){
    assert(job>=0&&job<6&&gh_campaign_job()==job&&state.campaign.ticket==job+1);
    campaign_completions++;state.campaign.cursor++;state.campaign.ticket=0;return 1;
}
void gh_step(unsigned keys){
    assert(initialized&&steps==0&&input[frame].expected!=FROZEN);
    assert(keys==(unsigned)input[frame].expected);
    ++steps;
}
void gh_draw(void){
    assert(draws==0&&input[frame].paint!=SKIP);
    ++draws;
    for(int y=0;y<GH_HEIGHT;++y)for(int x=0;x<GH_WIDTH;++x)
        source[y*GH_WIDTH+x]=colors[(x+2*y+frame)%4];
}
/* The separate raster_fastpath_test exercises the real shared font.
   Here mark each character anchor to check the menu integration and
   prove that the converted/uploaded texture includes the overlay. */
void gh_text(uint16_t *dst,int x,int y,const char *label,uint16_t color,int scale){
    assert(dst==source&&input[frame].paint==MENU);
    for(;*label;++label,x+=6*scale){
        assert(x>=0&&x<GH_WIDTH&&y>=0&&y<GH_HEIGHT);
        if(*label!=' ')dst[y*GH_WIDTH+x]=color;
    }
}
uint16_t *gh_pixels(void){return source;}
static void vid_set_mode(int mode,int format){assert(mode==DM_640x480&&format==PM_RGB565);}
static void vid_waitvbl(void){++vblanks;}
void pvr_init_defaults(void){}
pvr_ptr_t pvr_mem_malloc(size_t bytes){return calloc(1,bytes);}
void pvr_poly_cxt_txr(pvr_poly_cxt_t *ctx,int list,int format,int w,int h,
                     pvr_ptr_t texture,int filter){
    assert(list==PVR_LIST_OP_POLY&&filter==PVR_FILTER_NONE);
    assert(format==(PVR_TXRFMT_ARGB1555|PVR_TXRFMT_NONTWIDDLED));
    assert(w==256&&h==256);ctx->txr.ptr=texture;
}
void pvr_poly_compile(pvr_poly_hdr_t *hdr,pvr_poly_cxt_t *ctx){hdr->ptr=ctx->txr.ptr;}
void pvr_wait_ready(void){}
void pvr_txr_load(const void *src,pvr_ptr_t dst,uint32 bytes){
    assert(input[frame].paint!=SKIP&&dst!=last_texture&&bytes==sizeof source);
    memcpy(dst,src,bytes);uploaded=dst;
}
void pvr_scene_begin(void){vertices=0;}
void pvr_list_begin(int list){assert(list==PVR_LIST_OP_POLY);}
int pvr_prim(void *data,int size){
    if(size==(int)sizeof(pvr_poly_hdr_t)){
        assert(((pvr_poly_hdr_t*)data)->ptr==uploaded);
    }else{
        pvr_vertex_t *v=data;
        assert(size==(int)sizeof(*v)&&vertices<4);
        /* Independent expected viewport coordinates, not a second call
           to the production helper. Check actual PowerVR submissions. */
        static const int bounds[3][4]={{64,48,576,432},{32,24,608,456},{0,0,640,480}};
        const int *b=bounds[input[frame].scale];
        assert(v->x==b[vertices%2?2:0]);
        assert(v->y==b[vertices/2?3:1]);
        assert(v->u==(vertices%2?1.0f:0.0f));
        assert(v->v==(vertices/2?0.75f:0.0f));
        assert(v->argb==0xffffffffu&&v->z>0);
        assert(v->flags==(unsigned)(vertices==3?PVR_CMD_VERTEX_EOL:PVR_CMD_VERTEX));
        ++vertices;
    }
    return 0;
}
void pvr_list_finish(void){assert(vertices==4);}
void pvr_scene_finish(void){
    assert(draws==1&&vblanks==1&&presented==0);
    for(int i=0;i<GH_WIDTH*GH_HEIGHT;++i)assert(uploaded[i]==dc_reference(source[i]));
    if(input[frame].paint==MENU){
        assert(source[19*GH_WIDTH+16]==(uint16_t)(0x8000u|31u|(24u<<5)|(13u<<10)));
        assert(source[0]==colors[frame%4]);
    }else for(int y=0;y<GH_HEIGHT;++y)for(int x=0;x<GH_WIDTH;++x)
        assert(source[y*GH_WIDTH+x]==colors[(x+2*y+frame)%4]);
    last_texture=uploaded;++presented;
}
enum { VID_PAL=8 };
static struct {unsigned flags;} display,*vid_mode=&display;
static int pvr_get_vbl_count(void){return frame;}
#include "main.c"
void yard_draw(const Yard *y){
    native_yard=y;
    assert(y->active && y->eye.y==1.86f && !presented && !draws);
    assert(input[frame].paint==(y->board?BOARD:JOB)||(!y->board&&(input[frame].paint==OBJECTIVE||
        input[frame].paint==LEGACY_KIT||input[frame].paint==DAWN_LAUNCH||input[frame].paint==RUSH_LAUNCH)));
    assert(input[frame].scale==(y->board?y->cursor:y->express));
    if(input[frame].paint==LEGACY_KIT){
        assert(y->story==1&&y->job==Y_NIGHT&&y->campaignKit&&y->unlocked&&!y->cleared);
        if(frame>LEGACY_KIT_TOGGLE)assert(y->tools);
    }
    if(input[frame].paint==OBJECTIVE){
        /* Deliver completed physical objective flags; the next real yard
           tick must generate done, then the adapter credits it immediately. */
        assert(y->story==2&&!y->done);
        Yard *result=(Yard *)(void *)y;
        if(y->job==Y_NIGHT)result->trainDown=result->towerDown=1;
        else if(y->job==Y_DAWN)result->trainDown=result->delivered=1;
        else{assert(y->job==Y_RUSH);result->progress=7;}
    }
    if(y->hub)assert(!y->campaignEarned&&!y->story);
    if(y->story==2){
        static const int boundaries[]={0,251,502,753,1004,1006};
        assert(!y->cleared&&y->campaignEarned==(state.campaign.cursor==boundaries[y->job]+1));
    }
    ++draws;++presented;vid_waitvbl();
}
