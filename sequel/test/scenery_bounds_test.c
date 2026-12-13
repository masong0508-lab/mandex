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
    /* Market overdraw culling must stay exact at every scroll offset,
       including repeated restores and transitions to a full-height city. */
    for(int cam=0;cam<=GH_MARKET_WIDTH-GH_WIDTH;cam++){
        pose.camera=cam;pose.visits=cam%8;
        for(int i=0;i<3;i++){
            memset(surface,0x45+i,sizeof surface);
            pose.frame=cam*7+i*10;market(&pose);hash_frame();++shots;
        }
        if(!(cam%8)){city(cam,cam);hash_frame();++shots;}
    }
    memset(&pose,0,sizeof pose);
    /* Repeated camera keys must restore only the opaque city, with fresh
       soot and the caller's untouched pixels below the skyline. */
    for(int cam=-26;cam<=420;cam+=7)for(int tick=0;tick<12;tick++){
        memset(surface,0x12+tick,sizeof surface);
        city(cam+(tick>8),tick*13);hash_frame();++shots;
    }
    /* Compare the phase of every visible kitchen brick mark after
       skipping offscreen repeats, including narrow and extended walls. */
    for(int x=-1150;x<GH_WIDTH+16;x+=13)
        for(int width=1;width<=1200;width+=73){
            memset(surface,0,sizeof surface);
            kitchen_wall(x,width,(x+1150)*3+width);
            hash_frame();++shots;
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
    /* Cart visibility and pickup independence, including the last
       few pixels of its widest boost trail and every load threshold.
       The reference build issues every old draw call. */
    for(int x=-90;x<GH_WIDTH+90;x+=3)
        for(int load=0;load<=GH_WRECK_CAP;++load){
            pose.camera=120;pose.frame=load*7+x+90;
            pose.wreck.cart_x=x+pose.camera;
            pose.wreck.cart_v=(load%7-3)*7;
            pose.wreck.load=load;pose.wreck.boost=load&1;
            for(int i=0;i<GH_WRECK_TRAIL;++i){
                pose.wreck.pickup[i].age=(i+load)%3;
                pose.wreck.pickup[i].x=pose.camera-9+i*25+(x%5);
                pose.wreck.pickup[i].y=20+i*14+(load%6);
                pose.wreck.pickup[i].material=i&3;
            }
            memset(surface,0,sizeof surface);
            wreck_trolley(&pose);hash_frame();++shots;
        }
    /* Long and short rails, with every tie phase crossing the edges. */
    for(int x=-900;x<GH_WIDTH+80;x+=7)
        for(int span=0;span<=1000;span+=47){
            memset(surface,0,sizeof surface);
            wreck_rail(x,x+span);hash_frame();++shots;
        }
    printf("GH_SCENERY_BOUNDS_PASS shots=%u digest=%016llx\n",shots,(unsigned long long)digest);
    return 0;
}
