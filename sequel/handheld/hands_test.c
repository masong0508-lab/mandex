#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Compare the cache against the private full-frame path using the same
   shared models. No second model or approximate reference is maintained. */
#define GH_HANDHELD_HANDS_TEST 1
#include "yard_hands.c"

static Yard yard;
static struct {
    unsigned before;
    uint16_t pixels[256*192];
    unsigned after;
} direct_frame,cached_frame;
static unsigned seed=0x13ac493u,comparisons;

static unsigned random_bits(void){
    seed=seed*1664525u+1013904223u;return seed;
}
static void compare_pixels(int low,unsigned background){
    direct_frame.before=cached_frame.before=0x13579bdf;
    direct_frame.after=cached_frame.after=0x2468ace0;
    for(int i=0;i<256*192;i++){
        uint16_t value=background==0?0:background==1?(uint16_t)random_bits():
            (uint16_t)(0x8000|(i*23));
        direct_frame.pixels[i]=cached_frame.pixels[i]=value;
    }
    direct_hands(direct_frame.pixels,&yard,low);
    yard_handheld_hands(cached_frame.pixels,&yard,low);
    if(memcmp(direct_frame.pixels,cached_frame.pixels,sizeof direct_frame.pixels)){
        fprintf(stderr,"hand cache mismatch: case%u low%d charge%.3f inflate%.3f tools%d flying%d\n",
            comparisons,low,yard.charge,yard.pose.inflate,yard.tools,yard.flying);
        assert(0);
    }
    assert(direct_frame.before==0x13579bdf&&cached_frame.before==0x13579bdf);
    assert(direct_frame.after==0x2468ace0&&cached_frame.after==0x2468ace0);
    comparisons++;
}
int main(void){
    for(int low=0;low<=1;low++)for(int i=0;i<180;i++){
        memset(&yard,0,sizeof yard);
        yard.flying=i%3!=0;yard.diving=i&1;yard.tools=i%17==0;
        yard.settings=i%11==0?Y_HIDE_MODEL:0;
        yard.charge=(float)(i%19)/18.f;yard.fist=i%5==0?.26f:0;
        yard.pose.inflate=(float)(i%13)/12.f;
        yard.pose.lean=(float)(i%9)/8.f;
        yard.pose.belly.x=(float)(i%7-3)*.4f;
        yard.pose.hip.x=(float)(i%5-2)*.5f;
        yard.pose.sway.x=(float)(i%11-5)*.2f;
        yard.pose.towel.x=(float)(i%3-1);
        /* Repeated poses over unrelated backgrounds expose opaque tile
           copies and cached background pixels, including alpha-bit loss. */
        compare_pixels(low,0);compare_pixels(low,1);compare_pixels(low,2);
    }
    memset(&yard,0,sizeof yard);yard.flying=1;
    compare_pixels(1,1);
    assert(fists.ready==1&&body.ready==1);
    uint32_t charge=body_charge,inflate=body_inflate;
    yard.pose.hip.x=1.5f;yard.pose.belly.x=-1.5f;yard.pose.sway.x=1.5f;
    yard.pose.lean=1;yard.pose.towel.x=-1.5f;yard.fist=.15f;
    compare_pixels(1,2);
    assert(body_charge==charge&&body_inflate==inflate&&body.ready==1);
    /* A future enlarged pose must remain visible outside the bounded
       tile. Repeating it also checks the cached overflow decision. */
    yard.pose.inflate=20;
    compare_pixels(1,0);compare_pixels(1,1);assert(body.ready==-1);
    yard.pose.inflate=0;compare_pixels(1,1);assert(body.ready==1);
    size_t bytes=yard_handheld_hands_scratch();
    assert(bytes==sizeof fist_pixels+sizeof body_pixels+sizeof fists+sizeof body+
        sizeof body_charge+sizeof body_inflate+sizeof body_diving);
    assert(bytes<=32u*1024u);
    printf("HH_HANDS_PASS %u exact pixel comparisons; pose keys,transparency,tools,full detail,overflow fallback; cache%zu bytes\n",
        comparisons,bytes);
    return 0;
}
