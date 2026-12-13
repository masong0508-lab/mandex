/* The DS draws straight into alternate VRAM pages. No shot may depend on
   which page was last used, even after a skip or a switch of camera. */
#include "../core/market.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static GhState pose;
const GhState *gh_state(void){return &pose;}
const char *gh_prompt(void){return pose.kiss_ticks?"Walk to step away":"Move or press USE to leave";}
enum { SIZE=GH_WIDTH*GH_HEIGHT };
static uint16_t pages[2][SIZE+4] __attribute__((aligned(4)));
static unsigned draws;
static uint32_t digest=2166136261u;

static const uint16_t *paint(int bank){
    uint16_t *p=pages[bank]+2;
    memset(pages[bank],bank?0x35:0xa1,sizeof pages[bank]);
#ifdef GH_DS_VRAM
    gh_draw_page(p);
#else
    memset(gh_pixels(),bank?0x35:0xa1,SIZE*sizeof(*p));
    gh_draw();
    memcpy(p,gh_pixels(),SIZE*sizeof(*p));
#endif
    assert(p[-1]==(bank?0x3535:0xa1a1) && p[SIZE]==p[-1]);
    return p;
}
static void compare(void){
    const uint16_t *a=paint(0),*b=paint(1);
    assert(!memcmp(a,b,sizeof(uint16_t)*SIZE));
    for(int i=0;i<SIZE;i++)digest=(digest^a[i])*16777619u;
    ++draws;
}
static unsigned close_hash(void){
    unsigned h=2166136261u;
    for(int y=38;y<125;y++)for(int x=72;x<184;x++)
        h=(h^pages[0][2+y*GH_WIDTH+x])*16777619u;
    return h;
}
/* Column 69 is outside the guest portrait. Mandex reaches across
   this gap, holds the other hand, and withdraws before the cut. */
static void farewell(void){
    uint16_t gap[50];
    pose.bench_ticks=GH_BENCH_OUTRO;
    compare();
    for(int i=0;i<50;i++)gap[i]=pages[0][2+(85+i)*GH_WIDTH+69];
    for(int tick=1;tick<60;tick++){
        pose.bench_ticks=GH_BENCH_OUTRO-tick;
        compare();
        int changed=0;
        for(int i=0;i<50;i++)changed+=gap[i]!=pages[0][2+(85+i)*GH_WIDTH+69];
        if(tick>=22 && tick<=45)assert(changed>=10);
        if(tick==59)assert(changed==0);
    }
}
int main(void){
    pose.grounded=1;pose.x=GH_BATHER-10;pose.y=GH_GROUND;pose.facing=1;
    for(int area=GH_MARKET;area<=GH_WHARF;area++){
        pose.area=area;
        for(int cam=0;cam<240;cam+=4){
            pose.camera=cam;
            for(int j=0;j<3;++j){pose.frame+=3;compare();}
        }
    }
    pose.camera=20;pose.area=GH_BATH;pose.message_ticks=100;pose.message="Come closer.";
    for(int bare=0;bare<2;bare++){
        pose.bath_bare=bare;
        unsigned previous=0,changes=0;
        for(int t=GH_KISS_TICKS;t>0;--t){
            pose.kiss_ticks=t;
            compare();
            unsigned hash=close_hash();
            changes+=hash!=previous;previous=hash;
        }
        assert(changes>=32);
        pose.kiss_ticks=0;
        for(int t=GH_BENCH_TOTAL;t>=0;--t){
            pose.bench_ticks=t;
            compare();
        }
    }
    farewell();
    /* Jump between cameras with overlapping keys, including a return
       to the same city key after a bench shot replaced its backdrop. */
    for(int pass=0;pass<3;pass++){
        pose.bath_bare=pass&1;
        for(int cam=0;cam<=2;cam++){
            pose.camera=cam;
            for(int shot=0;shot<4;shot++){
                pose.area=shot==0 || shot==3?GH_MARKET:GH_BATH;
                pose.bench_ticks=shot==2?GH_BENCH_ROCK-43*cam:0;
                for(int t=0;t<6;t++){pose.frame+=11;compare();}
            }
        }
    }
    printf("After Hours and streets passed %u pairs of independent RGB555 pages, digest %08x\n",draws,(unsigned)digest);
    return 0;
}
