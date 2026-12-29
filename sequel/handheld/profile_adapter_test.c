/* Cold-start the shipping 3DS adapter with real temporary SD files.
   Only HID, clocks, displays and audio are stubbed. No save state or
   earned progress is injected into the game. */
#define _POSIX_C_SOURCE 200809L
#include <stdlib.h>
#include <unistd.h>
#define __3DS__ 1
#define GH_CAMPAIGN_SD_ROOT "."
#define GH_CAMPAIGN_SD_PARENT "."
#define GH_CAMPAIGN_SD_DIRECTORY "."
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
static void cold_process(void){
    memset(&handheld,0,sizeof handheld);
    memset(&gh_audio,0,sizeof gh_audio);
    memset((void *)&gh_handheld_probe,0,sizeof gh_handheld_probe);
    command_index=remaining=polls=swaps=exited=0;
    current_keys=previous_keys=0;system_ticks=0;
    assert(handheld_3ds_main()==0&&exited);
}
static void read_file(const char *name,uint8_t *out,size_t size){
    FILE *f=fopen(name,"rb");assert(f&&fread(out,1,size,f)==size&&fgetc(f)==EOF&&!fclose(f));
}
int main(void){
    char before[4096],directory[]="/tmp/gh-native-profile-XXXXXX";
    assert(getcwd(before,sizeof before)&&mkdtemp(directory));
    assert(!chdir(directory));
    command(KEY_DRIGHT,0,0,22);press(KEY_X);command(0,0,0,150);
    cold_process();
    assert(gh_state()->visits==1); /* Earned by walking to the eel seller. */
    command_count=0;command(0,0,0,2);
    cold_process();
    if(gh_state()->visits!=1){
        fprintf(stderr,"GH_PROFILE_ADAPTER_FAIL cold start lost earned eel visit (%d)\n",gh_state()->visits);
        return 1;
    }
    uint8_t campaign[32],check_campaign[32];read_file("campaign-a.sav",campaign,sizeof campaign);
    /* Exercise the existing pause/city/Options menus, including all six
       crowd rows. Values below are independent expected UI outcomes. */
    command_count=0;press(KEY_START);press(KEY_L);press(KEY_DDOWN);press(KEY_A);
    press(KEY_START);
    for(int i=0;i<4;i++){press(KEY_A);press(KEY_DDOWN);} /* All four switches off. */
    press(KEY_A);press(KEY_A); /* Pedestrians HIGH. */
    press(KEY_DDOWN);press(KEY_A); /* Guards NORMAL. */
    press(KEY_DDOWN);press(KEY_A); /* Detail FULL. */
    press(KEY_DDOWN);press(KEY_A); /* Ragdolls FULL. */
    press(KEY_DDOWN);press(KEY_A);press(KEY_A);press(KEY_A); /* Population 64X. */
    press(KEY_DDOWN);press(KEY_A);press(KEY_A); /* Maximum rig capacity. */
    command(0,0,0,3);cold_process();
    assert(handheld.yard.settings==15&&handheld.muted==1&&handheld.yard.board==2);
    const int prefs[]={3,2,2,2,3,3};for(int i=0;i<6;i++)assert(yp_value(&handheld.yard,i)==prefs[i]);
    uint8_t before_profiles[2][3584],after_profiles[2][3584];
    read_file("profile-a.sav",before_profiles[0],3584);read_file("profile-b.sav",before_profiles[1],3584);
    command_count=0;command(0,0,0,3);cold_process();
    assert(gh_state()->visits==1&&handheld.yard.settings==15&&handheld.muted==1);
    for(int i=0;i<6;i++)assert(yp_value(&handheld.yard,i)==prefs[i]);
    read_file("profile-a.sav",after_profiles[0],3584);read_file("profile-b.sav",after_profiles[1],3584);
    assert(!memcmp(before_profiles,after_profiles,sizeof before_profiles));
    read_file("campaign-a.sav",check_campaign,sizeof check_campaign);assert(!memcmp(campaign,check_campaign,sizeof campaign));
    command_count=0;command(KEY_DRIGHT,0,0,4);press(KEY_START|KEY_SELECT);command(0,0,0,3);cold_process();
    assert(gh_state()->visits==1&&gh_state()->x==32&&handheld.yard.settings==15&&handheld.muted==1);
    assert(gh_native_save_status(GH_CAMPAIGN_SAVE_FAILED,GH_PROFILE_SAVED)==GH_CAMPAIGN_SAVE_FAILED);
    assert(gh_native_save_status(GH_CAMPAIGN_SAVED,GH_PROFILE_FAILED)==GH_CAMPAIGN_SAVE_FAILED);
    assert(gh_native_save_status(GH_CAMPAIGN_SAVED,GH_PROFILE_CAPACITY)==GH_CAMPAIGN_SAVE_FAILED);
    assert(gh_native_save_status(GH_CAMPAIGN_SAVED,GH_PROFILE_SAVING)==GH_PROFILE_SAVING);
    unlink("profile-a.sav");unlink("profile-b.sav");
    unlink("campaign-a.sav");unlink("campaign-b.sav");
    assert(!chdir(before)&&!rmdir(directory));
    puts("GH_PROFILE_ADAPTER_PASS actual 3DS main: earned visit, all ten 3D Options, mute, native Restart and byte-identical cold reload");
    return 0;
}
