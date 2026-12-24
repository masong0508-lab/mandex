#include "../core/input_latch.h"
#include <kos.h>
#include "../core/market.h"
#include "pixels.h"
#include "menu.h"
#include "yard.h"
#include "sound.h"
#include "campaign_save.h"
#include "profile_save.h"
#include "../../core/mx_frame_clock.h"
#include "../../dreamcast/dc_axis.h"

KOS_INIT_FLAGS(INIT_DEFAULT);

enum { SCREEN_WIDTH = 640, SCREEN_HEIGHT = 480 };

static unsigned read_controls(GhInputLatch *input,YardPad *yard) {
    maple_device_t *device = maple_enum_type(0, MAPLE_FUNC_CONTROLLER);
    const cont_state_t *pad = device ? maple_dev_status(device) : NULL;
    static unsigned vertical;
    static int horizontal;
    if (!pad) {horizontal=0;vertical=0;*input=(GhInputLatch){0};return 0;}

    unsigned k=pad->buttons;
    *yard=(YardPad){1,pad->joyx,pad->joyy,
        (k&CONT_A?Y_A:0)|(k&CONT_B?Y_B:0)|(k&CONT_X?Y_X:0)|(k&CONT_Y?Y_Y:0)|
        (k&CONT_DPAD_LEFT?Y_LEFT:0)|(k&CONT_DPAD_RIGHT?Y_RIGHT:0)|
        (k&CONT_DPAD_UP?Y_UP:0)|(k&CONT_DPAD_DOWN?Y_DOWN:0)|(k&CONT_START?Y_START:0)|
        (pad->ltrig>64?Y_FOCUS:0)|(pad->rtrig>64?Y_PULSE:0)};
    unsigned buttons = 0;
    int move=dc_horizontal(pad->joyx,pad->buttons&CONT_DPAD_LEFT,
                           pad->buttons&CONT_DPAD_RIGHT,&horizontal);
    if(move<0)buttons|=GH_LEFT;
    if(move>0)buttons|=GH_RIGHT;
    /* Directional menu navigation is private to the adapter. Never
       forward these bits to the shared gameplay state. */
    if(pad->buttons&(CONT_DPAD_UP|CONT_DPAD_DOWN)){
        vertical=0;
        if(pad->buttons&CONT_DPAD_UP)buttons|=GH_DC_UP;
        if(pad->buttons&CONT_DPAD_DOWN)buttons|=GH_DC_DOWN;
    }else{
        vertical=gh_dc_menu_vertical(pad->joyy,vertical);
        buttons|=vertical;
    }
    if (pad->buttons & CONT_A) buttons |= GH_JUMP;
    if (pad->buttons & CONT_B) buttons |= GH_PUNCH;
    if (pad->buttons & CONT_X) buttons |= GH_USE;
    if(pad->buttons&CONT_START)buttons|=GH_DC_MENU;
    if ((pad->buttons & (CONT_START | CONT_Y)) == (CONT_START | CONT_Y))
        buttons |= GH_RESTART;
    return buttons;
}

enum { TEXTURE_HEIGHT = 256 };

static void present(pvr_ptr_t texture,pvr_poly_hdr_t *header,const uint16_t *source,unsigned scale) {
    static _Alignas(32) uint16_t texels[GH_WIDTH * GH_HEIGHT];
    gh_dc_pixels(texels,source,GH_WIDTH*GH_HEIGHT);
    pvr_wait_ready();
    pvr_txr_load(texels, texture, sizeof(texels));
    vid_waitvbl();
    pvr_scene_begin();
    pvr_list_begin(PVR_LIST_OP_POLY);
    pvr_prim(header, sizeof(*header));

    const GhDcViewport view=gh_dc_viewport(scale);
    pvr_vertex_t vertex = { .z = 1.0f, .argb = 0xffffffff };
    for (int i = 0; i < 4; ++i) {
        vertex.x = (i & 1) ? view.x+view.w : view.x;
        vertex.y = (i & 2) ? view.y+view.h : view.y;
        vertex.u = (i & 1) ? 1.0f : 0.0f;
        vertex.v = (i & 2) ? (float)GH_HEIGHT / TEXTURE_HEIGHT : 0.0f;
        vertex.flags = i == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX;
        pvr_prim(&vertex, sizeof(vertex));
    }
    pvr_list_finish();
    pvr_scene_finish();
}
static void campaign_status(Yard *yard){
    yard->hubLevels=gh_campaign_cleared();yard->hubMissions=gh_campaign_missions();
    yard->hubSave=gh_native_save_status(gh_campaign_save_status(),yard->profileSave);
    if(yard->hubMissions){yard->campaignKit=1;yard->unlocked=1;}
}
static void enter_hub(Yard *yard,YardPad pad){
    gh_campaign_suspend();
    if(gh_campaign_missions())yard->campaignKit=1;
    yard_enter_hub(yard,pad);campaign_status(yard);
}
static void campaign_result(Yard *yard){
    if(yard->story==2&&!yard->campaignEarned&&yard->done&&gh_campaign_complete_job(yard->job))yard->campaignEarned=1;
}
static int save_campaign(MxFrameClock *clock,unsigned *phase,unsigned *previousBlank,unsigned *lastAudio,Yard *yard,GhDcMenu *menu){
    int status=gh_campaign_save_status(),levels=yard->hubLevels,missions=yard->hubMissions;
    int profile=yard->profileSave;uint8_t options[GH_PROFILE_OPTIONS_BYTES];
    gh_native_options(yard,menu->muted,menu->scale,options);
    if(yard->request==5){
        yard->request=0;gh_campaign_storage_retry();gh_profile_storage_retry(options);
        gh_native_apply(yard,options);menu->scale=options[9];menu->muted=options[8];
        if((int)menu->muted==sound_enabled())sound_toggle();
    }
    gh_campaign_storage_poll();gh_profile_storage_poll(options);
    yard->profileSave=gh_profile_storage_status();
    if(gh_campaign_storage_did_io()|gh_profile_storage_did_io()){
        mx_clock_reset(clock);*phase=0;*previousBlank=(unsigned)pvr_get_vbl_count();*lastAudio=*previousBlank;
    }
    if(yard->hub)campaign_status(yard);
    return status!=gh_campaign_save_status()||profile!=yard->profileSave||
        (yard->hub&&(levels!=yard->hubLevels||missions!=yard->hubMissions));
}

int main(void) {
    pvr_ptr_t textures[2];
    pvr_poly_hdr_t headers[2];
    vid_set_mode(DM_640x480, PM_RGB565);
    pvr_init_defaults();
    /* Stage alternate textures while the GPU samples the preceding frame. */
    for (int i = 0; i < 2; ++i) {
        textures[i] = pvr_mem_malloc(GH_WIDTH * TEXTURE_HEIGHT * sizeof(uint16_t));
        if (!textures[i]) return 1;
        pvr_poly_cxt_t context;
        pvr_poly_cxt_txr(&context, PVR_LIST_OP_POLY,
                         PVR_TXRFMT_ARGB1555 | PVR_TXRFMT_NONTWIDDLED,
                         GH_WIDTH, TEXTURE_HEIGHT, textures[i], PVR_FILTER_NONE);
        context.gen.culling = PVR_CULLING_NONE;
        context.txr.uv_clamp = PVR_UVCLAMP_UV;
        pvr_poly_compile(&headers[i], &context);
    }
    static Yard yard;GhDcMenu menu={0};uint8_t options[GH_PROFILE_OPTIONS_BYTES];
    gh_init();gh_campaign_storage_init();(void)gh_campaign_storage_did_io();
    gh_native_options(&yard,0,0,options);gh_profile_storage_init(options);
    gh_native_apply(&yard,options);yard.profileSave=gh_profile_storage_status();
    (void)gh_profile_storage_did_io();menu.muted=options[8];menu.scale=options[9];
    sound_init();
    if(menu.muted&&sound_enabled())sound_toggle();
    MxFrameClock clock={0};
    GhInputLatch input={0};
    GhPresentCache presentation={0};
    unsigned previousBlank=0,phase=0,lastAudio=0;
    const unsigned refresh=vid_mode->flags&VID_PAL?50:60;
    for (unsigned i = 0; ;) {
        /* Sample after the tile accelerator is available. The native
           scene already swaps at VBlank. A second millisecond gate
           can miss the next field when a 16.67 ms interval rounds down. */
        if(yard.active)pvr_wait_ready();
        YardPad pad={0};
        unsigned actions=read_controls(&input,&pad);
        unsigned blank=pvr_get_vbl_count();
        sound_tick(blank-lastAudio);lastAudio=blank;
        if(yard.active){
            int board=yard.board,cursor=yard.cursor,tools=yard.tools;
            int hub=yard.hub,talking=yard.talkTicks>0;
            int option=yard.option;unsigned settings=yard.settings;
            unsigned now=blank,elapsed=now-previousBlank;
            previousBlank=now;
            if(board)phase=0;
            else phase+=(elapsed>4?4:elapsed)*60;
            unsigned ticks=phase/refresh;
            phase%=refresh;
            campaign_result(&yard);
            yard_update(&yard,pad,ticks);
            campaign_result(&yard);
            int saved=save_campaign(&clock,&phase,&previousBlank,&lastAudio,&yard,&menu);
            sound_yard(&yard);
            int changed=board!=yard.board || cursor!=yard.cursor || tools!=yard.tools ||
                        option!=yard.option || settings!=yard.settings || hub!=yard.hub ||
                        talking!=(yard.talkTicks>0) || saved;
            if(board!=yard.board||hub!=yard.hub){phase=0;previousBlank=(unsigned)pvr_get_vbl_count();}
            if(changed || !yard.active)sound_play(Y_CLICK,128);
            if(yard.active){
                if(!changed && !ticks)vid_waitvbl();
                else yard_draw(&yard);
                continue;
            }
            menu.previous=actions;
            actions=gh_dc_menu_close(&menu,actions,0);
            int story=yard.story,job=yard.job,done=yard.done,request=yard.request;
            yard.story=0;yard.request=0;input=(GhInputLatch){0};presentation.shown=0;
            mx_clock_reset(&clock);phase=0;previousBlank=(unsigned)pvr_get_vbl_count();
            if(hub){
                if(request==1)gh_campaign_resume();
                else if(request==2&&gh_campaign_active())gh_campaign_suspend();
                else if(request==4)gh_hub_districts();
            }else if(story==2){
                if(request==Y_REQUEST_CONTINUE&&yard.campaignEarned)gh_campaign_resume();
                else enter_hub(&yard,pad);
                yard.campaignEarned=0;
            }else if(story==1){
                if(done&&gh_story_yard_job(gh_state())==job){gh_step(0);gh_step(GH_USE);gh_step(0);}
            }else enter_hub(&yard,pad);
            (void)save_campaign(&clock,&phase,&previousBlank,&lastAudio,&yard,&menu);
            if(yard.active)yard_draw(&yard);
            else{
                gh_draw();present(textures[i],&headers[i],gh_pixels(),menu.scale);i^=1;
            }
            continue;
        }else{
            unsigned opened=menu.open;
            actions=gh_dc_menu_input(&menu,actions);
            if(opened!=menu.open || (menu.open && menu.dirty))sound_play(Y_CLICK,128);
            if(menu.open && (actions==GH_DC_MENU) && (pad.keys&Y_FOCUS) && !menu.trigger){
                sound_toggle();menu.dirty=1;sound_play(Y_CLICK,128);
            }
            menu.trigger=!!(pad.keys&Y_FOCUS);menu.muted=!sound_enabled();
            if(save_campaign(&clock,&phase,&previousBlank,&lastAudio,&yard,&menu))menu.dirty=1;
        }
        if(actions==GH_DC_LAUNCH){
            input=(GhInputLatch){0};presentation.shown=0;
            mx_clock_reset(&clock);phase=0;previousBlank=blank;
            enter_hub(&yard,pad);
            pvr_wait_ready();
            yard_draw(&yard);
            continue;
        }
        if(menu.open){
            mx_clock_reset(&clock);input=(GhInputLatch){0};
            if(!menu.dirty){vid_waitvbl();continue;}
            menu.dirty=0;presentation.shown=0;
            gh_draw();
            gh_dc_draw_menu(gh_pixels(),&menu);
            present(textures[i],&headers[i],gh_pixels(),menu.scale);
            i^=1;
            continue;
        }
        if(menu.dirty){
            menu.dirty=0;presentation.shown=0;
            mx_clock_reset(&clock);input=(GhInputLatch){0};
        }
        if(gh_wreck_entrance(gh_state())&&(actions&GH_USE)&&!(actions&(GH_JUMP|GH_PUNCH|GH_RESTART))&&!(input.polled&GH_USE)){
            input=(GhInputLatch){0};presentation.shown=0;mx_clock_reset(&clock);phase=0;previousBlank=blank;
            enter_hub(&yard,pad);pvr_wait_ready();yard_draw(&yard);continue;
        }
        int campaignJob=gh_campaign_job();
        if(campaignJob>=0&&(actions&GH_USE)&&!(actions&(GH_JUMP|GH_PUNCH|GH_RESTART))&&
           !(input.polled&GH_USE)&&gh_campaign_begin_job(campaignJob)){
            input=(GhInputLatch){0};presentation.shown=0;mx_clock_reset(&clock);phase=0;previousBlank=blank;
            if(gh_campaign_missions())yard.campaignKit=1;
            yard_enter_story(&yard,campaignJob,pad);yard.story=2;
            pvr_wait_ready();yard_draw(&yard);continue;
        }
        int storyJob=gh_story_yard_job(gh_state());
        if(storyJob>=0 && (actions&GH_USE) && !(actions&(GH_JUMP|GH_PUNCH|GH_RESTART)) &&
           !(input.polled&GH_USE)){
            input=(GhInputLatch){0};presentation.shown=0;
            mx_clock_reset(&clock);phase=0;previousBlank=blank;
            if(gh_campaign_missions())yard.campaignKit=1;
            yard_enter_story(&yard,storyJob,pad);
            pvr_wait_ready();yard_draw(&yard);continue;
        }
        #ifdef __sh__
        unsigned steps=mx_clock_steps(&clock,timer_ms_gettime64());
        #else
        /* Host harness supplies one virtual VBlank per poll but runs
           the same pause, input and presentation path as the console. */
        unsigned steps=1;
        #endif
        const GhState *game=gh_state();
        int grounded=game->grounded,punch=game->punch_ticks,parts=game->wreck.parts;
        int area=game->area,campaign_active=gh_campaign_active();
        if(actions&GH_RESTART)yard.hub=0; /* Restart discards the suspended city visit. */
        gh_advance_input(&input,actions,steps);
        (void)save_campaign(&clock,&phase,&previousBlank,&lastAudio,&yard,&menu);
        if(campaign_active&&!gh_campaign_active()){
            menu.previous=actions;(void)gh_dc_menu_close(&menu,actions,0);
            input=(GhInputLatch){0};presentation.shown=0;mx_clock_reset(&clock);phase=0;previousBlank=(unsigned)pvr_get_vbl_count();
            enter_hub(&yard,pad);pvr_wait_ready();yard_draw(&yard);continue;
        }
        if(campaign_active&&area!=game->area){
            input=(GhInputLatch){0};presentation.shown=0;mx_clock_reset(&clock);
            menu.blocked=actions&GH_DC_PLAY_KEYS;
        }
        if(steps && area==game->area && !(actions&GH_RESTART)){
            if(grounded && !game->grounded && game->vy<0)sound_play(Y_HOP,128);
            if(!punch && game->punch_ticks)sound_play(Y_IMPACT,128);
            if(area==GH_WRECK && game->wreck.parts>parts)
                sound_play(game->wreck.parts-parts>3?Y_RUMBLE:Y_BREAK,128);
        }
        if(!gh_present_needed(&presentation,gh_state(),steps)){
            vid_waitvbl();
            continue; /* Keep the last scene and do not advance texture ownership. */
        }
        gh_draw();
        present(textures[i],&headers[i],gh_pixels(),menu.scale);
        i ^= 1;
    }
}
