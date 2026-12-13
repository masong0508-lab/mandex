#include <assert.h>
#include <stdio.h>
#include "../core/mx_walk_latch.h"
int main(void){
 MxWalkLatch l={0};
 mx_walk_poll(&l,1,MX_WALK_JUMP);mx_walk_poll(&l,0,0);
 MxWalkCommand a=mx_walk_tick(&l);assert(a.axis==1 && a.buttons==MX_WALK_JUMP);
 a=mx_walk_tick(&l);assert(a.axis==0 && !a.buttons);
 mx_walk_poll(&l,0,MX_WALK_JUMP);assert(mx_walk_tick(&l).buttons==MX_WALK_JUMP);
 mx_walk_poll(&l,0,0);mx_walk_poll(&l,-1,MX_WALK_JUMP);mx_walk_poll(&l,0,0);
 assert(mx_walk_tick(&l).buttons==0);assert(mx_walk_tick(&l).buttons==MX_WALK_JUMP);
 mx_walk_poll(&l,1,MX_WALK_PUNCH);mx_walk_poll(&l,0,0);mx_walk_poll(&l,-1,MX_WALK_PUNCH);mx_walk_poll(&l,0,0);
 a=mx_walk_tick(&l);assert(a.axis==-1 && a.buttons==MX_WALK_PUNCH);
 assert(mx_walk_tick(&l).buttons==0);assert(mx_walk_tick(&l).buttons==MX_WALK_PUNCH);assert(mx_walk_tick(&l).buttons==0);
 for(int i=0;i<100;i++){mx_walk_poll(&l,1,MX_WALK_STOMP);a=mx_walk_tick(&l);assert(a.axis==1&&a.buttons==MX_WALK_STOMP);}
 mx_walk_poll(&l,0,0);a=mx_walk_tick(&l);assert(a.axis==0&&!a.buttons);
 puts("MX_WALK_INPUT_PASS taps, re-press, release, direction reversal, held controls");
}
