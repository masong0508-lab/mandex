#include <kos.h>
#include "../core/market.h"
#include "pixels.h"
#include "menu.h"
#include "../../core/mx_frame_clock.h"

KOS_INIT_FLAGS(INIT_DEFAULT);

enum { SCREEN_WIDTH = 640, SCREEN_HEIGHT = 480, STICK_DEADZONE = 40 };

static unsigned read_controls(void) {
    maple_device_t *device = maple_enum_type(0, MAPLE_FUNC_CONTROLLER);
    const cont_state_t *pad = device ? maple_dev_status(device) : NULL;
    static unsigned vertical;
    if (!pad) {vertical=0;return 0;}

    unsigned buttons = 0;
    if (pad->buttons & (CONT_DPAD_LEFT | CONT_DPAD_RIGHT)) {
        if (pad->buttons & CONT_DPAD_LEFT) buttons |= GH_LEFT;
        if (pad->buttons & CONT_DPAD_RIGHT) buttons |= GH_RIGHT;
    } else {
        if (pad->joyx < -STICK_DEADZONE) buttons |= GH_LEFT;
        if (pad->joyx > STICK_DEADZONE) buttons |= GH_RIGHT;
    }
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
    MxFrameClock clock={0};unsigned queued=0;
    GhPresentCache presentation={0};
    GhDcMenu menu={0};
    for (unsigned i = 0; ;) {
        unsigned actions=read_controls();
        actions=gh_dc_menu_input(&menu,actions);
        if(menu.open){
            mx_clock_reset(&clock);queued=0;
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
            mx_clock_reset(&clock);queued=0;
        }
        queued|=actions&(GH_JUMP|GH_PUNCH|GH_USE|GH_RESTART);
        #ifdef __sh__
        unsigned steps=mx_clock_steps(&clock,timer_ms_gettime64());
        #else
        /* Host harness supplies one virtual VBlank per poll but runs
           the same pause, input and presentation path as the console. */
        unsigned steps=1;
        #endif
        for(unsigned t=0;t<steps;++t){gh_step((actions&~GH_RESTART)|queued);queued=0;}
        if(!gh_present_needed(&presentation,gh_state(),steps)){
            vid_waitvbl();
            continue; /* Keep the last scene and do not advance texture ownership. */
        }
        gh_draw();
        present(textures[i],&headers[i],gh_pixels(),menu.scale);
        i ^= 1;
    }
}
