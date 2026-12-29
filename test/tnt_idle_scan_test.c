/* Compare every byte of production fuse updates with the e306c33 scan.
 * Native DS/DSi, 3DS and Dreamcast all use this core. The reference differs
 * only in the explicit owner argument and resetting the new padding byte.
 * Work counters measure cell visits, not hardware frame rate. */
#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#define MX_TNT_SCAN_PROFILE
#include "../core/mx.c"
static MxWorld actual, expected;
static unsigned long long reference_cells, cases;
static unsigned failures;
#define CHECK(v,msg) do{if(!(v)){fprintf(stderr,"TNT_IDLE_FAIL %s\n",msg);failures++;}}while(0)
static void reference_update_moving_tnt(MxWorld *w){
  /* Keep the HUD honest at almost zero cost: reuse the same per-charge
     loop that already decrements every fuse once per frame. */
  w->tnt_live=0;w->tnt_soonest=0;
  for(int c=0;c<MX_MAX_CHUNKS;c++){
    MxChunk *ch=&w->chunks[c];
    if(!ch->active||!ch->has_tnt)continue;
    if(ch->tnt_hit>=0 && ch->tnt_hit<ch->count && ch->tnt_impact>=RI(28)){
      /* A burning charge does not protect a DIFFERENT TNT voxel in the same
         rubble body. Assess the impacted cell, not the chunk-wide fuse bit.
         An already armed voxel cannot misleadingly report a safe landing. */
      MxCell *a=&ch->cells[ch->tnt_hit];
      if(!a->dead&&a->m==MX_TNT&&!a->fuse){
        /* Frame/stage/slot hash, not renderer random: stable replays and
           identical DS hardware-vs-software fixed-point decisions. */
        int tick=rfloor(rmul(w->time,RI(8)));
        int light=ch->tnt_impact>=RI(55) || ((w->level*13+c*7+tick)&3)==0;
        if(light)arm_moving_tnt(w,ch,a,TNT_FUSE_TICKS);
        else if(!ch->tnt_warned){ev(w,EV_TNT_SAFE,a->wx,a->wy,0,0,0);ch->tnt_warned=1;}
      }
    }
    int still_fused=0,any_tnt=0;
    for(int k=0;k<ch->count;k++){
      ++reference_cells;
      MxCell *a=&ch->cells[k];
      if(a->dead||a->m!=MX_TNT)continue;
      if(a->fuse){
        a->fuse--;
        if(!a->fuse)destroy_moving_tnt(w,ch,a);
        else {
          still_fused=1;
          w->tnt_live++;
          if(!w->tnt_soonest||a->fuse<w->tnt_soonest)
            w->tnt_soonest=a->fuse;
        }
      }
      if(!a->dead)any_tnt=1;
    }
    /* Retire a rubble chunk's TNT flag when its last charge dies:
       no further per-frame cell scans for exhausted bodies. */
    ch->has_tnt=(uint8_t)any_tnt;
    ch->tnt_fused=(uint8_t)still_fused;
    ch->tnt_dirty=0; /* New bookkeeping byte is not gameplay state. */
    ch->tnt_impact=0;ch->tnt_hit=-1;
  }
}
static void setup(int count,int slots){
  memset(&actual,0,sizeof actual);actual.state=MX_PLAY;actual.level=1;
  init_tables();init_mats();
  for(int c=0;c<slots;c++){
    MxChunk *ch=&actual.chunks[c];ch->active=1;ch->count=count;
    ch->cs=RI(1);ch->rad=RI(40);ch->x=RI(40);ch->y=RI(30);ch->tnt_hit=-1;
    for(int k=0;k<count;k++){
      MxCell *a=&ch->cells[k];a->m=MX_WOOD;a->h=RI(20);a->edge=1;
      a->lx=RI(k%32-16);a->ly=RI(k/32-8);a->wx=ch->x+a->lx;a->wy=ch->y+a->ly;
    }
    ch->cells[count/3].m=MX_TNT;ch->cells[count-1].m=MX_TNT;recompute(ch);
  }
}
static void compare(void){
  memcpy(&expected,&actual,sizeof actual);
  reference_update_moving_tnt(&expected);update_moving_tnt(&actual);cases++;
  if(memcmp(&actual,&expected,sizeof actual)){
    size_t i=0;while(i<sizeof actual&&((unsigned char*)&actual)[i]==((unsigned char*)&expected)[i])i++;
    fprintf(stderr,"TNT_IDLE_FAIL full state case %llu byte %zu\n",cases,i);exit(1);
  }
  actual.nev=actual.nexpl=0;actual.time+=R(1.0/60.0);
}
static void scenarios(void){
  for(int count=1;count<=MX_CHUNK_CELLS;count=count==1?9:count==9?MX_CHUNK_CELLS:MX_CHUNK_CELLS+1){
    setup(count,MX_MAX_CHUNKS);
    for(int tick=0;tick<120;tick++){
      for(int c=0;c<MX_MAX_CHUNKS;c++){
        MxChunk *ch=&actual.chunks[c];MxCell *a=&ch->cells[count/3],*last=&ch->cells[count-1];
        if(tick==2){ch->tnt_hit=count/3;ch->tnt_impact=RI(29);}
        if(tick==5&&c%2==0)destroy_moving_tnt(&actual,ch,a);
        if(tick==9){ch->tnt_hit=count-1;ch->tnt_impact=RI(56);}
        if(tick==13)arm_moving_tnt(&actual,ch,last,8);
        if(tick==32){destroy_moving_tnt(&actual,ch,a);destroy_moving_tnt(&actual,ch,last);}
        if(tick==40){ch->cells[0].m=MX_TNT;ch->cells[0].dead=ch->cells[0].fuse=0;recompute(ch);}
        if(tick==45){ch->tnt_hit=count;ch->tnt_impact=RI(80);} /* invalid target */
        if(tick==46){ch->tnt_hit=-1;ch->tnt_impact=RI(80);}
        if(tick==50)arm_moving_tnt(&actual,ch,&ch->cells[0],1);
        if(tick==70){ch->active=0;ch->tnt_dirty=1;} /* inactive/reused slot */
        if(tick==75){ch->active=1;ch->cells[0].dead=0;recompute(ch);}
        if(tick==80)blast_moving_tnt(&actual,ch->cells[0].wx,ch->cells[0].wy);
      }
      compare();
    }
  }
}
int main(void){
  CHECK(offsetof(MxChunk,cells)==124,"cell array ABI moved");
  CHECK(sizeof(MxChunk)==124+24*MX_CHUNK_CELLS,"chunk grew beyond existing padding");
  setup(MX_CHUNK_CELLS,MX_MAX_CHUNKS);
  for(int tick=0;tick<120;tick++)compare();
  unsigned long long idle_before=reference_cells,idle_after=tnt_scan_cells;
  CHECK(idle_before==(unsigned long long)MX_CHUNK_CELLS*MX_MAX_CHUNKS*120,"idle reference exercised every cell");
  CHECK(idle_after==0,"idle unarmed rubble still scans cells");
  scenarios();
  printf("TNT_IDLE_SCAN_%s comparisons=%llu idle_cell_visits=%llu->%llu total_cell_visits=%llu->%u chunk_bytes=%zu\n",
    failures?"FAIL":"PASS",cases,idle_before,idle_after,reference_cells,tnt_scan_cells,sizeof(MxChunk));
  return failures?1:0;
}
