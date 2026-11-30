/* Run the console entry point with a controller and simulated PowerVR texture memory. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <kos.h>
#include "../core/market.h"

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
void gh_init(void) { initialized = 1; }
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
