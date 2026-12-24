#include <stdio.h>
#include "../core/market.c"
int main(int argc,char **argv){
  (void)argv;
  for(int bare=0;bare<2;bare++){
    gh_init(); state.area=GH_BATH;state.grounded=1;state.x=GH_BATHER-10;state.y=GH_GROUND;state.facing=1;state.camera=20;state.won=1; state.bath_bare=bare;
    state.bench_ticks=GH_BENCH_TOTAL;state.bench_seen=1;
    say("The market noise fades behind you.");
    for(int t=0;t<GH_BENCH_TOTAL;t++){
      if(argc>1 ? bare : t%3==0){
        gh_draw();
        fwrite(gh_pixels(),2,GH_WIDTH*GH_HEIGHT,stdout);
        fprintf(stderr,"%s\n",state.message);
      }
      gh_step(0);
    }
  }
}
