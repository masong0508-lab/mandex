/* Execute the real3DS entry point against deterministic HID/framebuffers.
   This is an adapter regression, not evidence of3DS hardware performance. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
static int stub_ndsp_result;
#define STUB_NDSP_INIT_RESULT stub_ndsp_result
#include <3ds.h>
#define main handheld_3ds_main
#include "../3ds/main.c"
#undef main
typedef struct { unsigned keys;int dx,dy,frames; } Command;
static Command commands[256];static int command_count,command_index,remaining,polls,swaps,exited;
static unsigned current_keys,previous_keys;static int current_dx,current_dy;
static uint64_t system_ticks;
static uint16_t top_image[400*240],bottom_image[320*240];
int stub_snd_plays;
static void command(unsigned keys,int dx,int dy,int frames){commands[command_count++]=(Command){keys,dx,dy,frames};}
static void press(unsigned keys){command(keys,0,0,1);command(0,0,0,1);}
bool aptMainLoop(void){
    if(!remaining){
        if(command_index==command_count)return false;
        Command c=commands[command_index++];remaining=c.frames;
        previous_keys=current_keys;current_keys=c.keys;current_dx=c.dx;current_dy=c.dy;
    }else previous_keys=current_keys;
    remaining--;polls++;system_ticks+=SYSCLOCK_ARM11/60;return true;
}
void hidScanInput(void){}
u32 hidKeysHeld(void){return current_keys;}
u32 hidKeysDown(void){return current_keys&~previous_keys;}
void hidCircleRead(circlePosition *p){p->dx=(int16_t)current_dx;p->dy=(int16_t)current_dy;}
void hidTouchRead(touchPosition *p){*p=(touchPosition){0};}
u64 svcGetSystemTick(void){return system_ticks;}
void osSetSpeedupEnable(bool value){assert(value);}
void gfxInit(int top,int bottom,bool stereo){assert(top==GSP_RGB565_OES&&bottom==GSP_RGB565_OES&&!stereo);}
void gfxSetDoubleBuffering(gfxScreen_t screen,bool value){assert(screen==GFX_BOTTOM&&!value);}
u8 *gfxGetFramebuffer(gfxScreen_t screen,gfx3dSide_t side,u16 *width,u16 *height){
    assert(side==GFX_LEFT&&!width&&!height);return (u8 *)(screen==GFX_TOP?top_image:bottom_image);
}
void GSPGPU_FlushDataCache(const void *p,u32 size){assert(p&&size>0);}
void gfxScreenSwapBuffers(gfxScreen_t screen,bool stereo){assert(!stereo);if(screen==GFX_TOP)swaps++;}
void gspWaitForVBlank(void){}
void gfxExit(void){exited=1;}
int main(void){
    press(KEY_START);press(KEY_DDOWN);press(KEY_A);
    command(0,0,100,8);press(KEY_Y);press(KEY_DDOWN);press(KEY_DDOWN);press(KEY_A);press(KEY_A);
    command(0,0,100,5);press(KEY_DRIGHT);
    for(int job=1;job<6;job++){press(KEY_Y);press(KEY_DDOWN);press(KEY_A);command(0,75,0,3);}
    press(KEY_Y);press(KEY_B);command(KEY_B,0,0,3);command(0,0,0,2);
    command(0,0,100,8);press(KEY_Y);press(KEY_DDOWN);press(KEY_A);
    command(KEY_L|KEY_R|KEY_START,0,0,1);
    assert(handheld_3ds_main()==0&&exited&&polls>30&&swaps>15);
    assert(!handheld.yard.active&&handheld.yard.hub&&!handheld.menu);
    assert(gh_state()->area==GH_MARKET&&gh_state()->x==32);
    assert(stub_snd_plays>5&&!gh_audio.available);
    stub_ndsp_result=-1;memset(&gh_audio,0,sizeof gh_audio);ghh_audio_init();
    assert(!gh_audio.available);ghh_audio_play(Y_CLICK,128);ghh_audio_close();
    int nonzero=0;for(unsigned i=0;i<sizeof bottom_image/sizeof *bottom_image;i++)nonzero+=bottom_image[i]!=0;
    assert(nonzero>1000);
    for(int x=0;x<40;x++)for(int y=0;y<240;y++)assert(!top_image[x*240+y]&&!top_image[(x+360)*240+y]);
    printf("HH_3DS_ADAPTER_PASS actualmain physical hub,all6jobs,%dpolls,%dpresentations,RGB565 output\n",polls,swaps);
    return 0;
}
