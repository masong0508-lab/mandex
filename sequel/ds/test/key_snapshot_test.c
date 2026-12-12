#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "key_snapshot.h"
int main(void){
    unsigned count=0;
    for(unsigned want=0;want<8192;want++){
        const uint16_t active_low=(uint16_t)(~want&0x3ffu);
        const uint16_t extra=(uint16_t)((want>>10)&7u);
        const uint16_t packet=mx_key_snapshot_pack(active_low,extra);
        assert((packet&7u)==extra);
        assert(mx_key_snapshot_held(packet)==want);
        assert(mx_key_snapshot_pack((uint16_t)(active_low|0xfc00u),(uint16_t)(extra|0xfff8u))==packet);
        count++;
    }
    /* A and X in the same packet remain a chord even if the renderer
       catches up four simulation ticks before the next mailbox poll. */
    const unsigned chord=(1u<<0)|(1u<<10);
    unsigned previous=0,edges=0;
    uint16_t packet=mx_key_snapshot_pack((uint16_t)~1u,1u);
    for(int i=0;i<4;i++){
        unsigned held=mx_key_snapshot_held(packet);
        unsigned pressed=held&~previous;
        assert(held==chord&&pressed==(i==0?chord:0));
        edges+=!!pressed;previous=held;
    }
    assert(edges==1);
    assert(mx_key_snapshot_held(mx_key_snapshot_pack(0xffffu,0))==0);
    printf("DS_KEY_SNAPSHOT_PASS combinations=%u coherent_chord=1\n",count);
    return 0;
}
