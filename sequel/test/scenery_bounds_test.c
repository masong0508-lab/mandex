/* Compare whole painted scenery against the original full repeated loops.
   Native renderer and exact framebuffer, not a simplified scene model. */
#include "../core/scene.c"
#include <stdio.h>
#include <string.h>
static GhState pose;
const GhState *gh_state(void){return &pose;}
const char *gh_prompt(void){return "";}
static uint64_t digest=1469598103934665603ull;
static void hash_frame(void){
    for(unsigned i=0;i<GH_WIDTH*GH_HEIGHT;++i){
        digest^=surface[i];digest*=1099511628211ull;
    }
}
int main(void){
    unsigned shots=0;
    for(int cam=-31;cam<=1200;cam+=3){
        int frame=(cam+31)*17;
        memset(surface,0,sizeof surface);
        city(cam,frame);back_street(cam,frame);
        hash_frame();++shots;
        memset(surface,0,sizeof surface);
        bath_wall(cam);hash_frame();++shots;
    }
    /* All district palettes, scroll phases and fixed-building culling.
       Hash full 256x192 pixels, not a partial backdrop sample. */
    for(int theme=0;theme<10;++theme)for(int cam=0;cam<=1200;cam+=31){
        wreck_sky(cam,theme,cam*19);hash_frame();++shots;
        GhCollapse c;gh_collapse_init(&c,512,GH_GROUND,(cam/31)%8,(unsigned)cam,theme);
#ifndef GH_REFERENCE_WRECK_CULL
        if(c.broken||sees(c.center-cam-104,209))
#endif
            wreck_building(&c,cam,theme,cam*19);
        hash_frame();++shots;
    }
    printf("GH_SCENERY_BOUNDS_PASS shots=%u digest=%016llx\n",shots,(unsigned long long)digest);
    return 0;
}
