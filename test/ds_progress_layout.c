/* Build native fixed-point layout metadata for read-only ROM observations. */
#include <stddef.h>
#include <stdio.h>
#include "mx.h"
#include "mx_meta.h"
#include "mx_replay.h"
#define O(type,field) printf("\"%s.%s\":%zu,",#type,#field,offsetof(type,field))
int main(void){
  puts("{");
  O(MxWorld,targets);O(MxWorld,ntargets);O(MxWorld,man);
  O(MxWorld,level);O(MxWorld,state);O(MxWorld,men);O(MxWorld,score);
  O(MxWorld,time);O(MxWorld,banner);O(MxWorld,pw_sel);O(MxWorld,pw_left);
  O(MxWorld,collapse);O(MxWorld,substeps);O(MxWorld,stat_cells);
  O(MxWorld,walk);O(MxWorld,nofight);O(MxWorld,rng);
  O(MxMan,mode);O(MxMan,x);O(MxMan,y);O(MxMan,vx);O(MxMan,vy);
  O(MxMan,wt);O(MxMan,gr);O(MxMan,stun);
  O(MxTarget,x);O(MxTarget,y);O(MxTarget,alive);O(MxTarget,kind);O(MxTarget,hp);
  O(MxStats,stars);O(MxStats,best);O(MxStats,wins);
  O(MxReplay,playing);O(MxReplay,ended);O(MxReplay,speed);
  O(MxReplay,count);O(MxReplay,steps);O(MxReplay,truncated);
  printf("\"sizeof_MxWorld\":%zu,\"sizeof_MxTarget\":%zu,"
         "\"sizeof_MxMan\":%zu,\"sizeof_MxStats\":%zu,"
         "\"levels\":%d,\"contracts\":%d}\n",
         sizeof(MxWorld),sizeof(MxTarget),sizeof(MxMan),sizeof(MxStats),
         MX_NUM_LEVELS,MX_CONTRACT_COUNT);
  return 0;
}
