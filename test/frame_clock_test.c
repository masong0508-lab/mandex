#include <stdio.h>
#include <assert.h>
#include "../core/mx_frame_clock.h"
int main(void){
    unsigned cases=0;
    for(unsigned hz=20;hz<=144;++hz){
        MxFrameClock c={0};unsigned total=mx_clock_steps(&c,0);
        for(unsigned f=1;f<=hz*10;++f)total+=mx_clock_steps(&c,(uint64_t)f*1000/hz);
        assert(total==601);++cases;
    }
    MxFrameClock c={0};assert(mx_clock_steps(&c,0)==1);assert(mx_clock_steps(&c,100)==4);
    assert(mx_clock_steps(&c,117)==3);assert(mx_clock_steps(&c,5000)==1);
    mx_clock_reset(&c);assert(mx_clock_steps(&c,6000)==1);
    printf("MX_CLOCK_PASS display_rates=%u target_sps=60\n",cases);return 0;
}
