#include <3ds.h>
#include "../ds/panel.h"
#include "display.h"
#include "clock.h"
#include "../handheld/runtime.h"
#include "../handheld/yard_render.h"
#include "../handheld/sound.h"
#include "campaign_save.h"

static GhHandheld handheld;
static uint16_t panel_image[GH_WIDTH*GH_HEIGHT];
volatile GhHandheldProbe gh_handheld_probe;
static unsigned panel_key(const GhHandheld *h){
    return (unsigned)(h->menu|h->guide<<1|h->row<<2|h->yard.active<<5|h->yard.board<<6|
        h->yard.cursor<<9|h->yard.option<<12|h->yard.tools<<16|h->yard.unlocked<<17)|
        (h->yard.settings<<18)|(unsigned)h->yard.cleared<<22;
}
int main(void){
    gfxInit(GSP_RGB565_OES,GSP_RGB565_OES,false);gfxSetDoubleBuffering(GFX_BOTTOM,false);
    osSetSpeedupEnable(true);gh_init();gh_campaign_storage_init();(void)gh_campaign_storage_did_io();ghh_audio_init();handheld.dirty=1;
    unsigned borders=2,shown_panel=UINT32_MAX;
    const u64 frame_ticks=SYSCLOCK_ARM11/60;uint64_t next_tick=svcGetSystemTick(),last_audio=next_tick;
    while(aptMainLoop()){
        hidScanInput();unsigned held=hidKeysHeld(),pressed=hidKeysDown();
        const unsigned quit=KEY_L|KEY_R|KEY_START;
        if((held&quit)==quit&&(pressed&quit))break;
        circlePosition circle;hidCircleRead(&circle);
        GhHandheldInput in={.keys=held&0xfffu,.move_x=circle.dx,.move_y=circle.dy,.ctr=1};
        if(held&KEY_TOUCH){touchPosition pen;hidTouchRead(&pen);in.touch=1;in.touch_x=pen.px*4/5;in.touch_y=pen.py*4/5;}
        unsigned ticks=simulation_ticks(svcGetSystemTick(),&next_tick,frame_ticks);
        int show=ghh_update(&handheld,in,ticks);ghh_observe(&handheld,&gh_handheld_probe,ticks);
        if(handheld.yard.request==5){handheld.yard.request=0;gh_campaign_storage_retry();}
        gh_campaign_storage_poll();
        if(gh_campaign_storage_did_io()){next_tick=svcGetSystemTick()+frame_ticks;last_audio=svcGetSystemTick();}
        if(handheld.yard.hub){ghh_campaign_status(&handheld);show|=handheld.dirty;}
        uint64_t audio_now=svcGetSystemTick(),elapsed=(audio_now-last_audio)/frame_ticks;
        last_audio+=elapsed*frame_ticks;ghh_audio_tick(elapsed>240?240:(unsigned)elapsed,handheld.muted);
        if(handheld.dirty)ghh_audio_play(Y_CLICK,128);
        if(handheld.yard.active)ghh_audio_yard(&handheld.yard);
        if(handheld.clock_reset||handheld.menu||(handheld.yard.active&&handheld.yard.board))next_tick=svcGetSystemTick()+frame_ticks;
        if(!show){gspWaitForVBlank();continue;}
        u64 started=svcGetSystemTick();
        if(handheld.yard.active)yard_handheld_draw(&handheld.yard,gh_pixels(),0);
        else{gh_draw();if(handheld.menu)ghh_draw_menu(gh_pixels(),handheld.row,handheld.guide,handheld.muted);}
        u16 *top=(u16 *)gfxGetFramebuffer(GFX_TOP,GFX_LEFT,NULL,NULL);
        unsigned clear_borders=borders!=0;
        if(clear_borders){memset(top,0,40*240*sizeof(u16));memset(top+360*240,0,40*240*sizeof(u16));--borders;}
        fill_3ds_image(top+40*240,gh_pixels());
        if(clear_borders)GSPGPU_FlushDataCache(top,400*240*sizeof(u16));
        else GSPGPU_FlushDataCache(top+40*240,320*240*sizeof(u16));
        gfxScreenSwapBuffers(GFX_TOP,false);
        unsigned panel=panel_key(&handheld);
        if(panel!=shown_panel||handheld.dirty){
            if(handheld.yard.active)ghh_draw_yard_panel(panel_image,&handheld.yard,1);
            else if(handheld.menu)ghh_draw_menu(panel_image,handheld.row,handheld.guide,handheld.muted);
            else draw_touch_panel(panel_image,"START MENU   L+R+START EXIT");
            u16 *bottom=(u16 *)gfxGetFramebuffer(GFX_BOTTOM,GFX_LEFT,NULL,NULL);
            fill_3ds_image(bottom,panel_image);GSPGPU_FlushDataCache(bottom,320*240*sizeof(u16));
            gfxScreenSwapBuffers(GFX_BOTTOM,false);shown_panel=panel;
        }
        handheld.dirty=0;gh_handheld_probe.frames++;
        gh_handheld_probe.render_ticks=(uint32_t)(svcGetSystemTick()-started);
        GhYardRenderStats stats=yard_handheld_stats();
        gh_handheld_probe.faces=stats.faces;gh_handheld_probe.people=stats.people;gh_handheld_probe.furniture=stats.furniture;
        gspWaitForVBlank();
    }
    ghh_audio_close();gfxExit();return 0;
}
