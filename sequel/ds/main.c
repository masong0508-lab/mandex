#include <nds.h>
#include "panel.h"
#include "clock.h"
#include "cache.h"
#include "yard_gpu.h"
#include "key_snapshot.h"
#include "../handheld/runtime.h"
#include "../handheld/yard_render.h"
#include "../handheld/sound.h"
#include "campaign_save.h"

#define DISPLAY_POWER (*(volatile u16 *)0x04000304)
#define VRAM_B_CONTROL (*(volatile u8 *)0x04000241)
#define TIMER0_COUNT (*(volatile u16 *)0x04000100)
#define TIMER0_CONTROL (*(volatile u16 *)0x04000102)
#define TIMER1_COUNT (*(volatile u16 *)0x04000104)
#define TIMER1_CONTROL (*(volatile u16 *)0x04000106)
#define SCANLINE (*(volatile u16 *)0x04000006)
#define MAIN_BG3_CONTROL (*(volatile u16 *)0x0400000e)
enum { BG_DIRECT_COLOR=0x84,BG_256=0x4000,BG_PAGE=0x0800,PAGE_PIXELS=256*256 };
static GhHandheld handheld;
volatile GhHandheldProbe gh_handheld_probe;
static uint32_t ds_time(void){
    u16 hi,lo;
    do{hi=TIMER1_COUNT;lo=TIMER0_COUNT;}while(hi!=TIMER1_COUNT);
    return ((uint32_t)hi<<16)|lo;
}
static unsigned panel_key(const GhHandheld *h){
    return (unsigned)(h->menu|h->guide<<1|h->row<<2|h->yard.active<<5|h->yard.board<<6|
        h->yard.cursor<<9|h->yard.option<<12|h->yard.tools<<16|h->yard.unlocked<<17)|
        (h->yard.settings<<18)|(unsigned)h->yard.cleared<<22;
}
int main(void){
    gh_ds_cache_init();
    DISPLAY_POWER=0x8203;
    vramSetBankA(VRAM_A_MAIN_BG);VRAM_B_CONTROL=VRAM_A_MAIN_BG|8;
    vramSetBankC(VRAM_C_SUB_BG);videoSetMode(MODE_5_2D);videoSetModeSub(MODE_5_2D);
    bgInit(3,(BgType)BG_DIRECT_COLOR,(BgSize)BG_256,0,0);
    bgInitSub(3,(BgType)BG_DIRECT_COLOR,(BgSize)BG_256,0,0);
    gh_ds_gpu_prepare();
    gh_init();gh_campaign_storage_init();(void)gh_campaign_storage_did_io();ghh_audio_init();handheld.dirty=1;
    draw_touch_panel(BG_GFX_SUB,"START MENU / CITY HUB");
    unsigned page=1,phase=GH_DS_TIMER_HZ,shown_panel=UINT32_MAX;int gpu=0;
    TIMER0_CONTROL=TIMER1_CONTROL=0;TIMER0_COUNT=TIMER1_COUNT=0;
    TIMER1_CONTROL=0x84;TIMER0_CONTROL=0x81;
    uint32_t previous_time=ds_time(),last_swap=previous_time;
    while(1){
        unsigned held=mx_key_snapshot_held(MX_IPC->buttons);
        GhHandheldInput in={.keys=held&0xfffu};
        if(held&KEY_TOUCH){touchPosition pen;touchRead(&pen);in.touch=1;in.touch_x=pen.px;in.touch_y=pen.py;}
        uint32_t now=ds_time(),elapsed=now-previous_time;
        unsigned ticks=gh_ds_clock_steps32(&phase,elapsed);previous_time=now;
        uint32_t update_started=ds_time();
        int show=ghh_update(&handheld,in,ticks);
        gh_handheld_probe.simulation_ticks=ds_time()-update_started;
        if(handheld.yard.request==5){handheld.yard.request=0;gh_campaign_storage_retry();}
        gh_campaign_storage_poll();
        if(gh_campaign_storage_did_io()){phase=0;previous_time=ds_time();handheld.clock_reset=1;}
        if(handheld.yard.hub){ghh_campaign_status(&handheld);show|=handheld.dirty;}
        ghh_audio_tick(elapsed>4u*GH_DS_TIMER_HZ?240:elapsed*60u/GH_DS_TIMER_HZ,handheld.muted);
        if(handheld.dirty)ghh_audio_play(Y_CLICK,128);
        if(handheld.yard.active)ghh_audio_yard(&handheld.yard);
        ghh_observe(&handheld,&gh_handheld_probe,ticks);
        gh_ds_cache_clean_range((const void *)&gh_handheld_probe,sizeof gh_handheld_probe);
        if(handheld.clock_reset){phase=0;previous_time=ds_time();}
        if(handheld.menu||(handheld.yard.active&&handheld.yard.board))phase=0;
        if(!!handheld.yard.active!=gpu){
            gpu=!!handheld.yard.active;
            if(gpu)gh_ds_gpu_enter();else gh_ds_gpu_leave();
            yard_handheld_display_reset();
            phase=0;previous_time=ds_time();handheld.dirty=1;show=1;
        }
        if(!show){swiWaitForVBlank();continue;}
        uint16_t *dst=BG_GFX+page*PAGE_PIXELS;
        uint32_t started=ds_time();
        if(handheld.yard.active)yard_handheld_draw(&handheld.yard,dst,1);
        else{gh_draw_page(dst);if(handheld.menu)ghh_draw_menu(dst,handheld.row,handheld.guide,handheld.muted);}
        unsigned panel=panel_key(&handheld);
        if(panel!=shown_panel||handheld.dirty){
            if(handheld.yard.active)ghh_draw_yard_panel(BG_GFX_SUB,&handheld.yard,0);
            else if(handheld.menu)ghh_draw_menu(BG_GFX_SUB,handheld.row,handheld.guide,handheld.muted);
            else draw_touch_panel(BG_GFX_SUB,"START MENU / CITY HUB");
            shown_panel=panel;
        }
        handheld.dirty=0;
        gh_handheld_probe.render_ticks=ds_time()-started;gh_handheld_probe.frames++;
        GhYardRenderStats stats=yard_handheld_stats();
        gh_handheld_probe.faces=stats.faces;gh_handheld_probe.people=stats.people;gh_handheld_probe.furniture=stats.furniture;
        gh_handheld_probe.stage_prepare=stats.stages[0];gh_handheld_probe.stage_near=stats.stages[1];
        gh_handheld_probe.stage_props=stats.stages[2];gh_handheld_probe.stage_ground=stats.stages[3];
        gh_handheld_probe.stage_far=stats.stages[4];gh_handheld_probe.stage_ui=stats.stages[5];
        gh_handheld_probe.gpu_vertices=stats.hardware_vertices;gh_handheld_probe.gpu_polygons=stats.hardware_polygons;
        gh_handheld_probe.gpu_overflow=stats.hardware_overflow;
        gh_handheld_probe.stage_fragments=stats.fragments_ticks;gh_handheld_probe.stage_population=stats.population_ticks;
        gh_handheld_probe.stage_objects=stats.objects_ticks;
        gh_ds_cache_clean_range((const void *)&gh_handheld_probe,sizeof gh_handheld_probe);
        unsigned line=SCANLINE;
        if(line<192||line>=260||ds_time()-last_swap<GH_DS_TIMER_HZ/120)swiWaitForVBlank();
        last_swap=ds_time();MAIN_BG3_CONTROL=BG_256|BG_DIRECT_COLOR|(page?BG_PAGE:0);page^=1;
    }
}
