/* Compare production material grids before load-time physics. Public relay
   entrances may mask a packed layout that appears later in the mission. */
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include "mx.c"

static MxWorld world;
static uint8_t contracts[MX_CONTRACT_COUNT][MX_ROWS * MX_COLS];
static uint32_t fingerprints[MX_CONTRACT_COUNT];

static void reset(void){
  memset(&world,0,sizeof world);
  world.rng=0x2545F491u;
}

static uint32_t fingerprint(void){
  uint32_t h=2166136261u;
  for(int i=0;i<MX_ROWS*MX_COLS;i++)h=(h^world.grid[i])*16777619u;
  return h;
}

static int unique_against(const char *kind,int id,int phase,int count){
  uint32_t h=fingerprint();
  for(int i=0;i<count;i++){
    if(fingerprints[i]==h&&!memcmp(contracts[i],world.grid,sizeof world.grid)){
      fprintf(stderr,"%s ID %d phase %d duplicates contract ID %d (hash %08" PRIx32 ")\n",
              kind,id,phase,MX_CONTRACT_START+i,h);
      return 0;
    }
  }
  return 1;
}

int main(void){
  init_tables();init_mats();
  for(int i=0;i<MX_CONTRACT_COUNT;i++){
    int id=MX_CONTRACT_START+i;
    reset();build(&world,id);
    if(!unique_against("Contract",id,0,i))return 1;
    fingerprints[i]=fingerprint();
    memcpy(contracts[i],world.grid,sizeof world.grid);
  }

  int public_maps=0;
  for(int id=0;id<MX_NUM_LEVELS;id++){
    for(int p=0;p<mx_level_stage_count(id);p++){
      reset();world.district=p;build(&world,id);
      if(!unique_against("Campaign",id,p,MX_CONTRACT_COUNT))return 1;
      public_maps++;
    }
  }
  const int packed_maps=MX_TRIAL_COUNT+MX_METRO_STAGES;
  for(int i=0;i<packed_maps;i++){
    reset();build_trial(&world,i);
    if(!unique_against("Packed Trial index",i,0,MX_CONTRACT_COUNT))return 1;
  }
  /* Every appended job is loaded using the real engine. Check that
     its support geometry survives settling and no tenants vanish at spawn. */
  for(int i=MX_RECOVERED_CONTRACTS;i<MX_CONTRACT_COUNT;i++){
    int id=MX_CONTRACT_START+i;
    reset();build(&world,id);
    int tenants=world.ntargets;
    if(tenants<2||tenants>12){fprintf(stderr,"bad tenant count %d\n",id);return 1;}
    mx_load(&world,id);
    if(world.level!=id||world.ntargets!=tenants||mx_targets_alive(&world)!=tenants||
       memcmp(contracts[i],world.grid,sizeof world.grid)){
      fprintf(stderr,"Contract %d differs after load or spawn settling\n",id);return 1;
    }
  }
  printf("CONTRACT_DISJOINT_PASS %d contracts, %d public stages and %d packed maps\n",
         MX_CONTRACT_COUNT,public_maps,packed_maps);
  return public_maps!=1264||packed_maps!=1057;
}
