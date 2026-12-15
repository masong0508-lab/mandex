#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "mx_replay.h"

static MxWorld live,view;
static MxReplay tape;
static uint64_t snapshots[720];
static uint64_t hash_world(const MxWorld *w){
  const unsigned char *p=(const unsigned char *)w;
  uint64_t h=UINT64_C(14695981039346656037);
  for(size_t i=0;i<sizeof *w;i++){h^=p[i];h*=UINT64_C(1099511628211);}
  return h;
}
static void ordered_commands(int level){
  memset(&live,0,sizeof live);memset(&tape,0,sizeof tape);
  mx_set_substeps(&live,3);mx_set_wobble(&live,1);mx_set_wobble_budget(&live,200);
  mx_set_collapse(&live,1);mx_load(&live,level);live.rng=0x77112233u;
  mx_replay_record(&tape,&live);
  assert(!mx_replay_available(&tape));
  for(int i=0;i<720;i++){
    if(i==3){live.valve_ok=1;mx_replay_seat(&tape,&live);}
    if(i==5){
      mx_replay_drag(&tape,&live,R(-11),R(-1));
      mx_replay_power(&tape,&live,PW_BREAKER);mx_replay_release(&tape,&live);
    }
    if(i==30)mx_replay_dive(&tape,&live);
    if(i==75){
      mx_replay_setting(&tape,&live,MX_R_WOBBLE,0);
      mx_replay_setting(&tape,&live,MX_R_WOBBLE,1);
      mx_replay_setting(&tape,&live,MX_R_BUDGET,48);
      mx_replay_setting(&tape,&live,MX_R_SUBSTEPS,2);
    }
    if(i==120){
      mx_replay_setting(&tape,&live,MX_R_COLLAPSE,0);
      mx_replay_setting(&tape,&live,MX_R_FIGHT,0);
      live.valve_ok=0;
    }
    if(i==185)mx_replay_setting(&tape,&live,MX_R_BUDGET,0);
    if(live.man.mode==MAN_WALK){
      mx_replay_walk(&tape,&live,i<400?1:-1,i%90<40,1,i%70==0);
      if(i==600)mx_replay_quit(&tape,&live);
    }
    mx_replay_update(&tape,&live,R(1.0/60.0));snapshots[i]=hash_world(&live);
  }
  mx_replay_finish(&tape);
  unsigned recorded=tape.steps;
  assert(recorded>100 && !tape.truncated);
  for(int speed=0;speed<3;speed++){
    assert(mx_replay_start(&tape,&view));
    for(int s=0;s<speed;s++)mx_replay_speed(&tape);
    unsigned i=0;
    for(unsigned frame=0;frame<(recorded<<speed);frame++){
      unsigned budget=mx_replay_budget(&tape,1);
      if(!budget)continue;
      assert(budget==1);
      /* Playback ignores caller dt; the recorded step is authoritative. */
      assert(mx_replay_update(&tape,&view,R(0.1))==1);
      assert(hash_world(&view)==snapshots[i++]);
    }
    assert(i==recorded && tape.ended);
    uint64_t done=hash_world(&view);
    assert(!mx_replay_update(&tape,&view,R(1.0/60.0)));
    mx_replay_pull(&tape,&view,R(9),R(9));mx_replay_release(&tape,&view);
    mx_replay_record(&tape,&view); /* restart controls cannot overwrite a playing clip */
    assert(hash_world(&view)==done && tape.steps==recorded);
    mx_replay_leave(&tape);
  }
}
static void bounds(void){
  memset(&live,0,sizeof live);memset(&tape,0,sizeof tape);mx_load(&live,0);
  mx_replay_record(&tape,&live);mx_replay_pull(&tape,&live,R(-8),R(4));
  mx_replay_finish(&tape);assert(!mx_replay_start(&tape,&view));
  mx_load(&live,0);mx_replay_record(&tape,&live);
  mx_replay_update(&tape,&live,R(1.0/60.0));uint64_t first=hash_world(&live);
  for(unsigned i=0;i<MX_REPLAY_CAPACITY+10;i++)mx_replay_pull(&tape,&live,R(-8),R(4));
  assert(tape.truncated==MX_REPLAY_FULL && !tape.recording);
  assert(tape.count==1 && tape.steps==1); /* partial trailing inputs rolled back */
  assert(mx_replay_start(&tape,&view));assert(mx_replay_step(&tape,&view));
  assert(hash_world(&view)==first && tape.ended);
  mx_replay_leave(&tape);
  mx_load(&live,0);mx_replay_record(&tape,&live);
  for(unsigned i=0;i<MX_REPLAY_MAX_STEPS;i++)mx_replay_update(&tape,&live,R(1.0/60.0));
  uint64_t last=hash_world(&live);
  assert(tape.truncated==MX_REPLAY_TIME && tape.steps==MX_REPLAY_MAX_STEPS);
  mx_replay_update(&tape,&live,R(1.0/60.0));assert(hash_world(&live)!=last);
  assert(mx_replay_start(&tape,&view));
  while(mx_replay_step(&tape,&view)){}
  assert(hash_world(&view)==last);
  assert(strstr(mx_replay_offer(&tape),"FIRST 60S"));
  assert(!mx_replay_budget(&tape,4));
}
int main(void){
  assert(sizeof(MxReplayEntry)==12 && sizeof(MxReplay)<99*1024);
  ordered_commands(0);ordered_commands(MX_TOTAL_LEVELS-1);bounds();
  puts("ordered native replay, settings, RNG, speed and bounded clips: passed");
  return 0;
}
