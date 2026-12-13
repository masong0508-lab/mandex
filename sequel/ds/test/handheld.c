#include <assert.h>
#include <stdio.h>
#ifdef GH_TEST_CTR
#include <3ds.h>
#else
#include <nds.h>
#endif
#include "../controls.h"
#include "../../core/input_latch.h"
#include "../../3ds/display.h"
#include "../../3ds/clock.h"
#include "../clock.h"

static unsigned seen[16],count;
void gh_step(unsigned actions){
    assert(count<sizeof seen/sizeof seen[0]);
    seen[count++]=actions;
}
static void check_taps(void){
    GhInputLatch l={0};
    gh_advance_input(&l,GH_LEFT|GH_JUMP,0);
    assert(!count);
    gh_advance_input(&l,0,3);
    assert(count==3 && seen[0]==(GH_LEFT|GH_JUMP) && !seen[1] && !seen[2]);
    gh_advance_input(&l,GH_LEFT,0);
    gh_advance_input(&l,GH_RIGHT,0);
    gh_advance_input(&l,0,1);
    assert(count==4 && seen[3]==GH_RIGHT);
    gh_advance_input(&l,GH_RIGHT|GH_PUNCH,2);
    gh_advance_input(&l,GH_RIGHT|GH_PUNCH,0);
    gh_advance_input(&l,0,1);
    assert(count==7 && seen[4]==(GH_RIGHT|GH_PUNCH) && seen[5]==seen[4] && !seen[6]);
    gh_advance_input(&l,GH_RIGHT,0);
    gh_advance_input(&l,GH_LEFT|GH_RIGHT,0);
    gh_advance_input(&l,0,1);
    assert(count==8 && !seen[7]);
    gh_advance_input(&l,GH_USE,0);
    gh_advance_input(&l,GH_RESTART,0);
    gh_advance_input(&l,0,4);
    assert(count==12 && seen[8]==GH_RESTART && !seen[9] && !seen[10] && !seen[11]);
}

static void check_rapid_taps(void){
    GhInputLatch l={0}; count=0;
    gh_advance_input(&l,GH_JUMP,1);
    gh_advance_input(&l,0,0);
    gh_advance_input(&l,GH_JUMP,0);
    gh_advance_input(&l,0,2);
    assert(count==3 && seen[0]==GH_JUMP && !seen[1] && seen[2]==GH_JUMP);
    l=(GhInputLatch){0}; count=0;
    gh_advance_input(&l,GH_USE,0);gh_advance_input(&l,0,0);
    gh_advance_input(&l,GH_USE,0);gh_advance_input(&l,0,3);
    assert(count==3 && seen[0]==GH_USE && !seen[1] && seen[2]==GH_USE);
}
static void check_inputs(void)
{
    assert(physical_actions(KEY_A | KEY_B | KEY_X, KEY_A) ==
           (GH_JUMP | GH_PUNCH | GH_USE));
    assert(physical_actions(KEY_RIGHT | KEY_X, 0) == (GH_RIGHT | GH_USE));
    assert(physical_actions(KEY_SELECT, KEY_SELECT) == 0);
    assert(physical_actions(KEY_START, KEY_START) == 0);
    assert(physical_actions(KEY_SELECT | KEY_START, KEY_START) == GH_RESTART);
    assert(physical_actions(KEY_SELECT | KEY_START, 0) == 0);
#ifdef GH_TEST_CTR
    assert(physical_actions(KEY_CPAD_LEFT, 0) == GH_LEFT);
    assert(physical_actions(KEY_DRIGHT, 0) == GH_RIGHT);
#endif
    assert(touch_action(64, 60) == GH_LEFT);
    assert(touch_action(192, 60) == GH_RIGHT);
    assert(touch_action(40, 104) == GH_JUMP);
    assert(touch_action(128, 104) == GH_PUNCH);
    assert(touch_action(208, 104) == GH_USE);
    assert(touch_action(128, 60) == 0);  /* gutter between Left and Right */
    assert(touch_action(80, 150) == 0);  /* instructions */
    assert(touch_action(256, 192) == 0);
}

static uint16_t image[GH_WIDTH * GH_HEIGHT], display[400 * 240];
static void check_screen(void)
{
    /* All 16-bit input values, including bit 15, in both packed lanes. */
    for(unsigned i=0;i<65536u;++i){
        uint32_t pair=(i<<16)|(65535u-i);
        uint32_t expected=((uint32_t)rgb565((uint16_t)i)<<16)|
                           rgb565((uint16_t)(65535u-i));
        assert(rgb565_pair(pair)==expected);
    }
    for (int i = 0; i < GH_WIDTH * GH_HEIGHT; ++i)
        image[i] = (uint16_t)(0x8000 | ((i * 71u + (i / GH_WIDTH) * 139u) % 32768));
    fill_3ds_image(display + 40 * 240, image);
    for (int x = 0; x < 400; ++x) {
        for (int y = 0; y < 240; ++y) {
            uint16_t expected = 0;
            if (x >= 40 && x < 360) {
                uint16_t c = image[(y * 4 / 5) * GH_WIDTH + (x - 40) * 4 / 5];
                unsigned r = c & 31, g = c >> 5 & 31, b = c >> 10 & 31;
                expected = (uint16_t)(r << 11 | ((g << 1 | g >> 4) << 5) | b);
            }
            assert(display[x * 240 + 239 - y] == expected);
        }
    }
}
static void check_3ds_clock(void)
{
    /* Poll every 12 ms, then every 20 ms. Both intervals must yield the
       same 60 ticks/second regardless of display jitter. */
    uint64_t next = 0, now = 0;
    const uint64_t period = 1000;
    unsigned ticks = simulation_ticks(now, &next, period);
    for (int i = 0; i < 100; ++i) {
        now += 720;
        ticks += simulation_ticks(now, &next, period);
    }
    for (int i = 0; i < 40; ++i) {
        now += 1200;
        ticks += simulation_ticks(now, &next, period);
    }
    assert(ticks == 121); /* includes the opening tick at time zero */
    now += 20 * period;
    assert(simulation_ticks(now, &next, period) == 1); /* resumed from sleep */
    /* Exactly four periods late previously admitted five steps in a
       single frame. The fifth step must survive as bounded debt. */
    next=1000;
    assert(simulation_ticks(5000,&next,period)==4&&next==5000);
    assert(simulation_ticks(5000,&next,period)==1&&next==6000);
    assert(simulation_ticks(5999,&next,period)==0);
    assert(simulation_ticks(10001,&next,period)==1&&next==11001);
    assert(simulation_ticks(11001,&next,0)==0&&next==11001);
    for(unsigned hz=20;hz<=144;++hz){
        unsigned total=0;next=0;
        for(unsigned f=0;f<=hz*10;++f){
            unsigned n=simulation_ticks((uint64_t)f*60000/hz,&next,period);
            assert(n<=4);total+=n;
        }
        assert(total==601);
    }
}
static void check_ds_clock(void)
{
    /* All rates cross the 16-bit timer wrap repeatedly. Ten elapsed
       seconds must remain 600 ticks plus the initial opening step. */
    for(unsigned hz=20;hz<=144;++hz){
        unsigned phase=GH_DS_TIMER_HZ,ticks=0;
        uint16_t last=65000;
        for(unsigned i=0;i<=hz*10;++i){
            uint16_t now=(uint16_t)(65000u+(uint64_t)i*GH_DS_TIMER_HZ/hz);
            ticks+=gh_ds_clock_steps(&phase,(uint16_t)(now-last));
            last=now;
        }
        assert(ticks==601);
    }
    unsigned phase=GH_DS_TIMER_HZ;
    for(unsigned i=0;i<1000;++i){
        assert(gh_ds_clock_steps(&phase,65535u)<=GH_DS_MAX_STEPS);
        assert(phase<=4u*GH_DS_TIMER_HZ);
    }
    assert(gh_ds_clock_steps(&phase,0)==4);
    assert(gh_ds_clock_steps(&phase,0)==0);
    assert(phase==0);
}
static void check_presentation_cache(void)
{
    static GhState s;
    static uint8_t marks[5];
    GhPresentCache cache={0};
    s.job_bits=&marks[0];s.master_bits=&marks[1];s.wreck_bits=&marks[2];
    s.sky_bits=&marks[3];s.pace_bits=&marks[4];
    assert(gh_present_needed(&cache,&s,0)); /* opening picture */
    assert(!gh_present_needed(&cache,&s,0));
    assert(gh_present_needed(&cache,&s,1)); /* animated scene */
    s.board_open=1;
    assert(gh_present_needed(&cache,&s,1));
    for(int i=0;i<120;++i){++s.frame;assert(!gh_present_needed(&cache,&s,1));}
    s.job_selected=1;
    assert(gh_present_needed(&cache,&s,1));
    assert(!gh_present_needed(&cache,&s,1));
    for(int i=0;i<5;++i){
        marks[i]=2;assert(gh_present_needed(&cache,&s,1));
        assert(!gh_present_needed(&cache,&s,1));
    }
    int *totals[]={&s.jobs_completed,&s.jobs_mastered,&s.jobs_wrecked,&s.jobs_sky,&s.jobs_paced};
    for(int i=0;i<5;++i){
        ++*totals[i];assert(gh_present_needed(&cache,&s,1));
        assert(!gh_present_needed(&cache,&s,1));
    }
    s.crisis.active=1;assert(gh_present_needed(&cache,&s,1));assert(gh_present_needed(&cache,&s,1));
    s.crisis.active=0;assert(gh_present_needed(&cache,&s,1));assert(!gh_present_needed(&cache,&s,1));
    s.chapter_ticks=9;s.chapter_scene=1;
    assert(gh_present_needed(&cache,&s,1));assert(gh_present_needed(&cache,&s,1));
    s.chapter_ticks=0;assert(gh_present_needed(&cache,&s,1));
    s.area=GH_TOWN;assert(gh_present_needed(&cache,&s,1));assert(gh_present_needed(&cache,&s,1));
    s.area=GH_WRECK;assert(gh_present_needed(&cache,&s,1));assert(gh_present_needed(&cache,&s,1));
    s.area=GH_MARKET;s.board_open=0;assert(gh_present_needed(&cache,&s,1));
    s.board_open=1;assert(gh_present_needed(&cache,&s,1));assert(!gh_present_needed(&cache,&s,1));
    puts("GH_PRESENT_CACHE_PASS directory keys, zero ticks and scene transitions");
}
int main(void)
{
    check_presentation_cache();
    check_ds_clock();
    check_taps();
    check_rapid_taps();
    check_inputs();
    check_screen();
    check_3ds_clock();
    puts("Handheld input, touch, 3DS color, scaling and 60 Hz clock passed.");
    return 0;
}
