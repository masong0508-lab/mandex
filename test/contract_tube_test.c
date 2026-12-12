/* Launch through every new inlet with a real, unpowered sling shot.
   The same three pulls have to work in the float and fixed builds. */
#include <assert.h>
#include <stdio.h>
#include "mx.h"

static MxWorld world;
static const real pulls[3][2]={{R(-6.0),R(9.5)},{R(-9.5),R(5.5)},{R(-11.25),R(-2.0)}};

static void launch(int lane){
  mx_set_pull(&world,pulls[lane][0],pulls[lane][1]);
  mx_release(&world);
}

/* Play through with ordinary inputs only. Cycle the inlets, skipping
   empty decks. In Air Mail Row / Fuse the middle shot starts a cascade
   before a sprinter can drop below the reach of the high outlet. */
static int clear_job(int level){
  mx_load(&world,level);
  int last=level==1568?0:-1;
  for(int tick=0;tick<3600 && world.state==MX_PLAY;tick++){
    if(world.man.mode==MAN_AIM && world.man.stun<=0 && mx_targets_alive(&world)){
      int next=-1;
      for(int k=1;k<=3 && next<0;k++){
        int i=(last+k)%3;
        for(int j=0;j<world.ntargets;j++){
          const MxTarget *target=&world.targets[j];
          real dx=target->x-world.tubes[i].bx;
          if(target->alive && dx>0 && dx<RI(20)){next=i;break;}
        }
      }
      last=next<0?(last+1)%3:next;
      launch(last);
    }
    if(world.man.mode==MAN_WALK)mx_walk_quit(&world);
    mx_update(&world,R(1.0/60.0));
  }
  return world.state==MX_WIN;
}

int main(void){
  int launches=0;
  for(int level=1566;level<1590;level++)for(int lane=0;lane<3;lane++){
    mx_load(&world,level);
    assert(world.level==level && world.walk && world.ntubes==3 && world.ntargets==3);
    launch(lane);
    int step=0;
    while(step<42 && !world.tubes[lane].pulse){
      mx_update(&world,R(1.0/60.0));
      ++step;
    }
    const MxTube *tube=&world.tubes[lane];
    if(!tube->pulse || world.man.mode!=MAN_FLY || world.man.vx<RI(90)){
      fprintf(stderr,"Route %d inlet %d missed after %d steps\n",level,lane,step);
      return 1;
    }
    for(int j=0;j<3;j++)assert((world.tubes[j].pulse>0)==(lane==j));
    assert(world.man.x>=tube->bx && world.man.x<=tube->bx+RI(2));
    ++launches;
  }
  for(int level=1566;level<1590;level++)if(!clear_job(level)){
    fprintf(stderr,"Unable to clear %s (%d)\n",mx_level_name(level),level);
    return 1;
  }
  printf("CONTRACT_TUBE_PASS %d launches and 24 complete jobs\n",launches);
  return 0;
}
