/* The same probe runs against the two original PRs and the current engine.
   Archive staging places the corresponding mx.c on the include path. */
#include <stdio.h>
#include <string.h>
#include "mx.c"
static MxWorld world;
static unsigned grid_hash(void){
  unsigned h=2166136261u;
  for(int i=0;i<MX_COLS*MX_ROWS;i++)h=(h^world.grid[i])*16777619u;
  return h;
}
int main(void){
  init_tables();init_mats();
#ifdef ARCHIVE
  int first=60,count=ARCHIVE==58?24:72;
#else
  int first=1110,count=96;
#endif
  for(int i=0;i<count;i++){
    int level=first+i;
    memset(&world,0,sizeof world);world.rng=0x2545F491u;
#ifdef ARCHIVE
    build_contract(&world,i);
#else
    mx_load(&world,level);
    if(world.level!=level){fprintf(stderr,"Requested contract %d, loaded %d\n",level,world.level);return 1;}
    memset(&world,0,sizeof world);world.rng=0x2545F491u;build(&world,level);
#endif
    printf("{\"name\":\"%s\",\"tip\":\"%s\",\"grid\":%u,\"targets\":[",mx_level_name(level),mx_level_tactic(level),grid_hash());
    for(int j=0;j<world.ntargets;j++){
      const MxTarget *t=&world.targets[j];
      printf("%s[%d,%d,%u,%d,%u,%u,%u]",j?",":"",rfloor(t->x),rfloor(t->y)+1,t->kind,rfloor(t->range),t->hp,t->hpmax,t->armor);
    }
    printf("],\"rooms\":[");
    for(int j=0;j<world.nrooms;j++){const MxRoom *r=&world.rooms[j];printf("%s[%u,%u,%u,%u,%u]",j?",":"",r->x,r->y,r->w,r->h,r->pal);}
    printf("],\"pads\":[");
    for(int j=0;j<world.npads;j++){const MxPad *p=&world.pads[j];printf("%s[%u,%u,%u]",j?",":"",p->x,p->y,p->w);}
    printf("],\"tubes\":[");
    for(int j=0;j<world.ntubes;j++){const MxTube *t=&world.tubes[j];printf("%s[%d,%d,%d,%d]",j?",":"",rfloor(4*t->ax),rfloor(4*t->ay),rfloor(4*t->bx),rfloor(4*t->by));}
    mx_load(&world,level);mx_set_fight(&world,0);
    printf("],\"men\":%d,\"walk\":%d,\"stock\":[",world.men,world.walk);
    for(int j=1;j<PW_COUNT;j++)printf("%s%u",j>1?",":"",world.pw_left[j]);
    puts("]}");
    for(int k=0;k<60;k++)mx_update(&world,R(1.0/60));
    if(world.state!=MX_PLAY||!mx_targets_alive(&world))return 2;
  }
  return 0;
}
