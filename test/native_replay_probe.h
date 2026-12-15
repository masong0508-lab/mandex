/* Included by the real native frontend harnesses after main.c. This is an
   explicit host fixture, not earned-play evidence. Exercise the production
   replay entry/exit and persistence gates, using independently packed bytes. */
#include <assert.h>
static int native_replay_probe(void){
  uint8_t before[MX_SAVE_MAX],after[MX_SAVE_MAX];
  MxStats saved;
  mx_meta_init(&stats);stats.wins=7;stats.stars[0]=2;stats.best[0]=12345;
  load_level(0);
  for(int i=0;i<100;i++){
    if(i==5){mx_select_power(&world,PW_BREAKER);mx_set_pull(&world,R(-8),R(5));mx_release(&world);}
    mx_update(&world,R(1.0/60.0));
  }
  mx_replay_finish(&replay);assert(mx_replay_available(&replay));
  unsigned count=replay.count;
  saved=stats;
  int n=mx_meta_pack_opt(&stats,outfit_sel,&REPLAY_OPTIONS,before,sizeof before);
  assert(n>0);
  for(int pass=0;pass<3;pass++){
    replay_begin();assert(replay.playing && replay.cursor==0 && replay.count==count);
    assert(!memcmp(&stats,&saved,sizeof saved));
    for(int i=0;i<30;i++){
      mx_update(&world,R(1.0/60.0));
      mx_meta_events(&stats,&world);mx_meta_win(&stats,&world);
      while(mx_meta_next_unlock(&stats)>=0){} /* unclaimed pre-existing eligibility */
      REPLAY_SAVE();
    }
    if(pass==1){
      /* An unexpected frontend retry may reset its world, but can neither
         replace the clip nor reset/update the earned statistics. */
      load_level(world.level);assert(replay.count==count);
      mx_replay_start(&replay,&world);
    }
    if(pass!=0)while(!replay.ended){mx_update(&world,R(1.0/60.0));mx_meta_events(&stats,&world);}
    mx_meta_win(&stats,&world);REPLAY_SAVE();
    assert(!memcmp(&stats,&saved,sizeof saved));
    replay_exit();assert(!replay.playing && replay.count==count);
    assert(!memcmp(&stats,&saved,sizeof saved));
    REPLAY_SAVE();
    int m=mx_meta_pack_opt(&stats,outfit_sel,&REPLAY_OPTIONS,after,sizeof after);
    assert(m==n && !memcmp(before,after,(size_t)n));
  }
  printf("%s_REPLAY: entry, finish, retry, exit preserve all earned stats and save bytes\n",REPLAY_PORT);
  return 0;
}
