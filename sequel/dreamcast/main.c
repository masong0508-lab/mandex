#include "../core/input_latch.h"
#include <kos.h>
#include "../core/market.h"
#include "pixels.h"
#include "menu.h"
#include "yard.h"
#include "sound.h"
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
    gh_init();
    sound_init();
    MxFrameClock clock={0};
    GhInputLatch input={0};
    GhPresentCache presentation={0};
    GhDcMenu menu={0};
    static Yard yard;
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
            int option=yard.option;unsigned settings=yard.settings;
            unsigned now=blank,elapsed=now-previousBlank;
            previousBlank=now;
            if(board)phase=0;
            else phase+=(elapsed>4?4:elapsed)*60;
            unsigned ticks=phase/refresh;
            phase%=refresh;
            yard_update(&yard,pad,ticks);
            sound_yard(&yard);
            int changed=board!=yard.board || cursor!=yard.cursor || tools!=yard.tools ||
                        option!=yard.option || settings!=yard.settings;
            if(changed || !yard.active)sound_play(Y_CLICK,128);
            if(yard.active){
                if(!changed && !ticks)vid_waitvbl();
                else yard_draw(&yard);
                continue;
            }
            menu.previous=actions;
            actions=gh_dc_menu_close(&menu,actions,0);
            if(yard.story){
                int job=yard.job,done=yard.done;
                yard.story=0;input=(GhInputLatch){0};presentation.shown=0;
                mx_clock_reset(&clock);
                if(done && gh_story_yard_job(gh_state())==job){
                    gh_step(0);gh_step(GH_USE);gh_step(0);
                }
                gh_draw();present(textures[i],&headers[i],gh_pixels(),menu.scale);i^=1;
                continue;
            }
        }else{
            unsigned opened=menu.open;
            actions=gh_dc_menu_input(&menu,actions);
            if(opened!=menu.open || (menu.open && menu.dirty))sound_play(Y_CLICK,128);
            if(menu.open && (actions==GH_DC_MENU) && (pad.keys&Y_FOCUS) && !menu.trigger){
                sound_toggle();menu.dirty=1;sound_play(Y_CLICK,128);
            }
            menu.trigger=!!(pad.keys&Y_FOCUS);menu.muted=!sound_enabled();
        }
        if(actions==GH_DC_LAUNCH){
            input=(GhInputLatch){0};presentation.shown=0;
            mx_clock_reset(&clock);
            yard_enter(&yard,pad);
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
        int storyJob=gh_story_yard_job(gh_state());
        if(storyJob>=0 && (actions&GH_USE) && !(actions&(GH_JUMP|GH_PUNCH|GH_RESTART)) &&
           !(input.polled&GH_USE)){
            input=(GhInputLatch){0};presentation.shown=0;
            mx_clock_reset(&clock);phase=0;previousBlank=blank;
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
        int area=game->area;
        gh_advance_input(&input,actions,steps);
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
