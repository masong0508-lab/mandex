#include <3ds.h>
#include "../ds/panel.h"
#include "display.h"
#include "clock.h"

int main(void)
{
    gfxInit(GSP_RGB565_OES, GSP_RGB565_OES, false);
    gfxSetDoubleBuffering(GFX_BOTTOM, false);
    osSetSpeedupEnable(true);
    gh_init();
    draw_touch_panel(gh_pixels(), "EXIT   L + R + START");
    u16 *bottom = (u16 *)gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL);
    fill_3ds_image(bottom, gh_pixels());
    GSPGPU_FlushDataCache(bottom, 320 * 240 * sizeof(u16));
    gfxScreenSwapBuffers(GFX_BOTTOM, false);

    unsigned borders = 2; /* Both top framebuffers need their pillarboxes cleared. */
    const u64 frame_ticks = SYSCLOCK_ARM11 / 60;
    uint64_t next_tick = svcGetSystemTick();
    unsigned queued_actions = 0;
    GhPresentCache presentation={0};
    while (aptMainLoop()) {
        hidScanInput();
        unsigned held = hidKeysHeld(), pressed = hidKeysDown();
        unsigned quit = KEY_L | KEY_R | KEY_START;
        if ((held & quit) == quit && (pressed & quit)) break;
        unsigned actions = physical_actions(held, pressed);
        if (held & KEY_TOUCH) {
            touchPosition pen;
            hidTouchRead(&pen);
            actions |= touch_action(pen.px * 4 / 5, pen.py * 4 / 5);
        }

        queued_actions |= actions & (GH_JUMP | GH_PUNCH | GH_USE | GH_RESTART);
        unsigned ticks = simulation_ticks(svcGetSystemTick(), &next_tick, frame_ticks);
        for (unsigned i = 0; i < ticks; ++i) {
            gh_step((actions & ~GH_RESTART) | queued_actions);
            queued_actions = 0;
        }
        if(!gh_present_needed(&presentation,gh_state(),ticks)){
            gspWaitForVBlank();
            continue; /* No unchanged scale, cache flush or buffer swap. */
        }
        gh_draw();
        u16 *top = (u16 *)gfxGetFramebuffer(GFX_TOP, GFX_LEFT, NULL, NULL);
        const unsigned clear_borders = borders != 0;
        if (clear_borders) {
            memset(top, 0, 40 * 240 * sizeof(u16));
            memset(top + 360 * 240, 0, 40 * 240 * sizeof(u16));
            --borders;
        }
        fill_3ds_image(top + 40 * 240, gh_pixels());
        /* Both border strips are static after the first two presentations. */
        if (clear_borders) GSPGPU_FlushDataCache(top, 400 * 240 * sizeof(u16));
        else GSPGPU_FlushDataCache(top + 40 * 240, 320 * 240 * sizeof(u16));
        gfxScreenSwapBuffers(GFX_TOP, false);
        gspWaitForVBlank();
    }
    gfxExit();
    return 0;
}
