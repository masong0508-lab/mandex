#include <nds.h>
#include "panel.h"
#include "clock.h"
#include "key_snapshot.h"

#define DISPLAY_POWER (*(volatile u16 *)0x04000304)
#define VRAM_B_CONTROL (*(volatile u8 *)0x04000241)
#define TIMER0_COUNT (*(volatile u16 *)0x04000100)
#define TIMER0_CONTROL (*(volatile u16 *)0x04000102)
#define SCANLINE (*(volatile u16 *)0x04000006)
#define MAIN_BG3_CONTROL (*(volatile u16 *)0x0400000e)
enum {
    BG_DIRECT_COLOR = 0x84, BG_256 = 0x4000, BG_PAGE = 0x0800,
    SCREEN_BYTES = GH_WIDTH * GH_HEIGHT * sizeof(u16),
    /* Each 256x256 direct-color bitmap occupies one 128 KiB VRAM bank. */
    PAGE_PIXELS = 256 * 256
};

int main(void)
{
    DISPLAY_POWER = 0x8203;               /* engine A on top, B on touch LCD */
    vramSetBankA(VRAM_A_MAIN_BG);
    VRAM_B_CONTROL = VRAM_A_MAIN_BG | 8;  /* second bank at main BG + 128 KiB */
    vramSetBankC(VRAM_C_SUB_BG);
    videoSetMode(MODE_5_2D);
    videoSetModeSub(MODE_5_2D);
    bgInit(3, (BgType)BG_DIRECT_COLOR, (BgSize)BG_256, 0, 0);
    bgInitSub(3, (BgType)BG_DIRECT_COLOR, (BgSize)BG_256, 0, 0);

    gh_init();
    draw_touch_panel(gh_pixels(), NULL);
    dmaCopy(gh_pixels(), BG_GFX_SUB, SCREEN_BYTES);
    unsigned page = 1;
    GhPresentCache presentation={0};
    /* The /64 prescaler gives 523656 timer counts/second. Unlike the
       ARM7 input heartbeat, this clock keeps running during VRAM DMA. */
    TIMER0_CONTROL = 0;
    TIMER0_COUNT = 0;
    TIMER0_CONTROL = 0x81;
    u16 previous_time = TIMER0_COUNT, last_swap = previous_time;
    unsigned phase = GH_DS_TIMER_HZ, queued_actions = 0, previous_held = 0;
    while (1) {
        /* A and X must come from a single ARM7 poll, even when several
           simulation ticks are due before the next display refresh. */
        unsigned held = mx_key_snapshot_held(MX_IPC->buttons);
        unsigned actions = physical_actions(held, held & ~previous_held);
        previous_held = held;
        if (held & KEY_TOUCH) {
            touchPosition pen;
            touchRead(&pen);
            actions |= touch_action(pen.px, pen.py);
        }
        u16 now = TIMER0_COUNT;
        unsigned ticks = gh_ds_clock_steps(&phase,(u16)(now - previous_time));
        previous_time = now;
        /* Match 3DS/Dreamcast: retain a brief action across zero-tick
           presentations, but consume the restart chord only once. */
        queued_actions |= actions & (GH_JUMP | GH_PUNCH | GH_USE | GH_RESTART);
        for(unsigned i=0;i<ticks;++i){
            gh_step((actions & ~GH_RESTART) | queued_actions);
            queued_actions=0;
        }
        if(!gh_present_needed(&presentation,gh_state(),ticks)){
            swiWaitForVBlank();
            continue; /* Keep the visible VRAM bank; no redundant DMA. */
        }
        gh_draw();
        dmaCopy(gh_pixels(), BG_GFX + page * PAGE_PIXELS, SCREEN_BYTES);
        /* The new bitmap is already in the hidden bank. If DMA ended
           inside a new blank, only the page register needs to change.
           Half a refresh is longer than the entire 71-line blank, so a
           second submission in the same interval must wait. */
        unsigned elapsed=(u16)(TIMER0_COUNT-last_swap);
        unsigned line=SCANLINE;
        if(line<192 || line>=260 || elapsed<GH_DS_TIMER_HZ/120)
            swiWaitForVBlank();
        last_swap=TIMER0_COUNT;
        MAIN_BG3_CONTROL = BG_256 | BG_DIRECT_COLOR | (page ? BG_PAGE : 0);
        page ^= 1;
    }
}
