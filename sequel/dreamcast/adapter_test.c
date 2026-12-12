/* Run the console entry point with a controller and simulated PowerVR texture memory. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <kos.h>
#include "../core/market.h"
#include "pixels.h"
#include "menu.h"

enum { DM_640x480 = 1, PM_RGB565 = 2, PVR_LIST_OP_POLY = 0, PVR_FILTER_NONE = 0 };
static uint16_t source[GH_WIDTH * GH_HEIGHT];
static uint16_t *uploaded, *last_texture;
static int vertices;
static unsigned frame, steps, draws, vblanks;
static int initialized;
static maple_device_t controller;
static cont_state_t pad;
static const struct { int connected, stick; unsigned keys, expected; } input[] = {
    { 0, 0, 0, 0 }, { 1, 0, CONT_DPAD_LEFT, GH_LEFT },
    { 1, 0, CONT_DPAD_RIGHT | CONT_A, GH_RIGHT | GH_JUMP },
    { 1, -100, CONT_B, GH_LEFT | GH_PUNCH }, { 1, 100, CONT_X, GH_RIGHT | GH_USE },
    { 1, 8, CONT_Y, 0 }, { 1, -8, CONT_START, 0 },
    { 1, 0, CONT_Y | CONT_START, GH_RESTART }, { 0, 0, 0, 0 }
};
static const uint16_t ds_colors[] = { 0x801f, 0x83e0, 0xfc00, 0xffff };
static const uint16_t dc_colors[] = { 0xfc00, 0x83e0, 0x801f, 0xffff };

maple_device_t *maple_enum_type(int index, int function) {
    assert(index == 0 && function == MAPLE_FUNC_CONTROLLER);
    return input[frame].connected ? &controller : NULL;
}
void *maple_dev_status(maple_device_t *device) {
    assert(device == &controller);
    pad.buttons = input[frame].keys;
    pad.joyx = input[frame].stick;
    return &pad;
}
static uint16_t dc_reference(unsigned v){
    return (uint16_t)(0x8000u|((v&31u)<<10)|(v&0x03e0u)|((v>>10)&31u));
}
static void check_pixel_pairs(void){
    uint16_t in[7],out[7];
    for(unsigned v=0;v<65536u;++v){
        for(unsigned j=0;j<7;++j)in[j]=(uint16_t)(v*17u+j*7919u);
        /* Unaligned 16-bit starting address and odd tail. */
        out[0]=out[6]=0x1234u;
        gh_dc_pixels(out+1,in+1,5);
        assert(out[0]==0x1234u && out[6]==0x1234u);
        for(unsigned j=1;j<=5;++j)assert(out[j]==dc_reference(in[j]));
    }
    puts("DC_PIXEL_PAIR_PASS all 65536 values with offset and odd tail");
}
static void check_menu(void){
    GhDcMenu m={0};
    assert(gh_dc_menu_input(&m,GH_USE)==GH_USE&&!m.open);
    assert(gh_dc_menu_input(&m,GH_DC_MENU)==GH_DC_MENU&&m.open&&m.dirty);
    m.dirty=0;
    for(int i=0;i<120;++i){
        assert(gh_dc_menu_input(&m,GH_DC_MENU)==GH_DC_MENU);
        assert(!m.dirty);
    }
    assert(gh_dc_menu_input(&m,0)==GH_DC_MENU);
    assert(gh_dc_menu_input(&m,GH_USE)==GH_DC_MENU&&m.confirm&&m.dirty);
    assert(gh_dc_menu_input(&m,0)==GH_DC_MENU);
    assert(gh_dc_menu_input(&m,GH_PUNCH)==GH_DC_MENU&&m.open&&!m.confirm);
    assert(gh_dc_menu_input(&m,0)==GH_DC_MENU);
    assert(gh_dc_menu_input(&m,GH_JUMP)==0&&!m.open);
    assert(gh_dc_menu_input(&m,GH_JUMP)==0); /* no leaked jump on resume */
    assert(gh_dc_menu_input(&m,0)==0);
    assert(gh_dc_menu_input(&m,GH_JUMP)==GH_JUMP);
    assert(gh_dc_menu_input(&m,GH_DC_MENU)==GH_DC_MENU);
    assert(gh_dc_menu_input(&m,GH_USE)==GH_DC_MENU&&m.confirm);
    assert(gh_dc_menu_input(&m,GH_JUMP)==GH_RESTART&&!m.open);
    assert(gh_dc_menu_input(&m,GH_JUMP)==0);
    assert(gh_dc_menu_input(&m,0)==0);
    assert(gh_dc_menu_input(&m,GH_DC_MENU|GH_RESTART)==GH_RESTART);
    assert(gh_dc_menu_input(&m,GH_DC_MENU|GH_RESTART)==0);
    assert(gh_dc_menu_input(&m,GH_DC_MENU)==0&&!m.open);
    assert(gh_dc_menu_input(&m,0)==0);
    assert(gh_dc_menu_input(&m,GH_DC_MENU)==GH_DC_MENU&&m.open);
    assert(gh_dc_menu_input(&m,0)==GH_DC_MENU);
    assert(gh_dc_menu_input(&m,GH_DC_MENU)==0&&!m.open);
    puts("GH_DC_MENU_PASS pause, input ownership, cancellation and explicit restart");
}
void gh_init(void) { check_pixel_pairs();check_menu();initialized = 1; }
void gh_step(unsigned keys) {
    assert(initialized && steps == frame && keys == input[frame].expected);
    ++steps;
}
void gh_draw(void) {
    assert(draws == frame && steps == frame + 1);
    ++draws;
    for (int y = 0; y < GH_HEIGHT; ++y)
        for (int x = 0; x < GH_WIDTH; ++x)
            source[y * GH_WIDTH + x] = ds_colors[(x + 2 * y + frame) % 4];
}
uint16_t *gh_pixels(void) { return source; }
static void vid_set_mode(int mode, int format) {
    assert(mode == DM_640x480 && format == PM_RGB565);
}
static void vid_waitvbl(void) { ++vblanks; }
void pvr_init_defaults(void) {}
pvr_ptr_t pvr_mem_malloc(size_t bytes) { return calloc(1, bytes); }
void pvr_poly_cxt_txr(pvr_poly_cxt_t *ctx, int list, int format, int w, int h,
                      pvr_ptr_t texture, int filter) {
    assert(list == PVR_LIST_OP_POLY && filter == PVR_FILTER_NONE);
    assert(format == (PVR_TXRFMT_ARGB1555 | PVR_TXRFMT_NONTWIDDLED));
    assert(w == 256 && h == 256);
    ctx->txr.ptr = texture;
}
void pvr_poly_compile(pvr_poly_hdr_t *hdr, pvr_poly_cxt_t *ctx) {
    hdr->ptr = ctx->txr.ptr;
}
void pvr_wait_ready(void) {}
void pvr_txr_load(const void *src, pvr_ptr_t dst, uint32 bytes) {
    assert(dst != last_texture && bytes == sizeof(source));
    memcpy(dst, src, bytes);
    uploaded = dst;
}
void pvr_scene_begin(void) { vertices = 0; }
void pvr_list_begin(int list) { assert(list == PVR_LIST_OP_POLY); }
int pvr_prim(void *data, int size) {
    if (size == (int)sizeof(pvr_poly_hdr_t)) {
        assert(((pvr_poly_hdr_t *)data)->ptr == uploaded);
    } else {
        pvr_vertex_t *v = data;
        assert(size == (int)sizeof(*v) && vertices < 4);
        assert(v->x == (vertices % 2 ? 576 : 64));
        assert(v->y == (vertices / 2 ? 432 : 48));
        assert(v->u == (vertices % 2 ? 1.0f : 0.0f));
        assert(v->v == (vertices / 2 ? 0.75f : 0.0f));
        assert(v->argb == 0xffffffffu && v->z > 0);
        assert(v->flags == (unsigned)(vertices == 3 ? PVR_CMD_VERTEX_EOL : PVR_CMD_VERTEX));
        ++vertices;
    }
    return 0;
}
void pvr_list_finish(void) { assert(vertices == 4); }
void pvr_scene_finish(void) {
    assert(draws == frame + 1 && vblanks == frame + 1);
    for (int y = 0; y < GH_HEIGHT; ++y)
        for (int x = 0; x < GH_WIDTH; ++x)
            assert(uploaded[y * GH_WIDTH + x] == dc_colors[(x + 2 * y + frame) % 4]);
    last_texture = uploaded;
    ++frame;
    if (frame == sizeof(input) / sizeof(input[0])) {
        puts("Dreamcast controls, RGB555 conversion, centered 2x textured quad and vblank passed");
        exit(0);
    }
}

#include "main.c"
