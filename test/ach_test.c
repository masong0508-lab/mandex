/* mx_ach_progress must agree with the real unlock rules: for every counter achievement, cur >= target exactly when it is unlocked. */
#include <stdio.h>
#include <limits.h>
#include <string.h>
#include "mx.h"
#include "mx_meta.h"
#include "mx_contract_awards.h"
static int fails, checked;
int main(void){
  static const int V[] = {0,1,2,3,4,5,9,10,11,19,20,24,25,26,99,100,101,1999,2000,2001,5000,19999,20000,20001,59999,60000,60001};
  for(unsigned vi = 0; vi < sizeof V / sizeof *V; vi++) for(int n = 0; n <= MX_NUM_LEVELS; n++) for(int stars = 1; stars <= 3; stars += 2){
    MxStats S; mx_meta_init(&S);
    int v = V[vi];
    S.kills = S.cells = S.booms = S.maxChain = S.flops = S.oneShots = S.bestScore = S.shots = v;
    for(int l = 0; l < n; l++) S.stars[l] = (uint8_t)stars;
    while(mx_meta_next_unlock(&S) >= 0) {}
    for(int i = 0; i < MX_NUM_ACH; i++){
      int cur, tg;
      if(!mx_ach_progress(&S, i, &cur, &tg)) continue;
      checked++;
      if((cur >= tg) != mx_ach_unlocked(&S, i)){ if(fails < 10) printf("FAIL: ach %d (%s) cur=%d target=%d unlocked=%d (v=%d n=%d)\n", i, mx_ach_name(i), cur, tg, mx_ach_unlocked(&S, i), v, n); fails++; }
    }
  }
  { MxStats S; mx_meta_init(&S); int cur, tg; int counters = 0;
    for(int i = 0; i < MX_NUM_ACH; i++) counters += mx_ach_progress(&S, i, &cur, &tg);
    if(counters != 24){ printf("FAIL: expected 24 counter achievements, got %d\n", counters); fails++; } }
  /* Every prefix, every rating, and every missing contract in an
     otherwise perfect catalog. Include the two larger archive groups. */
  {
    MxStats S;mx_meta_init(&S);unsigned checks=0;
    for(int rating=0;rating<=3;++rating)for(int n=0;n<=MX_CONTRACT_COUNT;++n){
      memset(S.stars,3,MX_CONTRACT_START);memset(S.stars+MX_CONTRACT_START,0,MX_CONTRACT_COUNT);
      memset(S.stars+MX_CONTRACT_START,rating,n);
      MxContractProgress p=mx_contract_progress(S.stars);
      int g=n<16?0:n<24?1:2+(n-24)/4;
      unsigned expected=(p.clear>=1?1u:0u)|(p.clear>=25?2u:0u)|(p.clear>=100?4u:0u)|
        (p.three>=50?8u:0u)|(p.groups>=10?16u:0u)|(p.perfect>=5?32u:0u);
      if(p.clear!=(rating?n:0)||p.three!=(rating==3?n:0)||p.groups!=(rating?g:0)||
         p.perfect!=(rating==3?g:0)||mx_contract_award_mask(p)!=expected){fails++;break;}
      ++checks;
    }
    memset(S.stars,3,sizeof S.stars);
    for(int i=0;i<MX_CONTRACT_COUNT;++i){
      S.stars[MX_CONTRACT_START+i]=0;MxContractProgress p=mx_contract_progress(S.stars);
      if(p.clear!=MX_CONTRACT_COUNT-1||p.three!=MX_CONTRACT_COUNT-1||
         p.groups!=MX_CONTRACT_GROUPS-1||p.perfect!=MX_CONTRACT_GROUPS-1)fails++;
      S.stars[MX_CONTRACT_START+i]=3;++checks;
    }
    printf("CONTRACT_AWARD_PROGRESS cases=%u\n",checks);
  }
  /* No replay farming, immediate star-upgrade milestones, and old-save
     discovery even when a cached empty catalog existed before loading. */
  {
    static MxWorld W;MxStats S,L;mx_meta_init(&S);mx_meta_init(&L);
    while(mx_meta_next_unlock(&S)>=0){}
    W.level=MX_CONTRACT_START;W.men=0;W.score=100;
    mx_meta_win(&S,&W);while(mx_meta_next_unlock(&S)>=0){}
    if(!mx_ach_unlocked(&S,25)||mx_ach_unlocked(&S,26))fails++;
    for(int i=0;i<100;++i)mx_meta_win(&S,&W);
    while(mx_meta_next_unlock(&S)>=0){}
    if(mx_ach_unlocked(&S,26))fails++;
    for(int i=0;i<100;++i){W.level=MX_CONTRACT_START+i;W.men=2;mx_meta_win(&S,&W);}
    while(mx_meta_next_unlock(&S)>=0){}
    for(int i=25;i<31;++i)if(!mx_ach_unlocked(&S,i))fails++;
    uint8_t blob[MX_SAVE_MAX];int outfit=0;
    /* Simulate a save predating these awards: preserve the earned stars. */
    S.ach&=(1u<<25)-1u;
    int n=mx_meta_pack(&S,0,blob,sizeof blob);
    while(mx_meta_next_unlock(&L)>=0){}
    if(!mx_meta_unpack(&L,&outfit,blob,n))fails++;
    while(mx_meta_next_unlock(&L)>=0){}
    for(int i=25;i<31;++i){int cur,target;
      if(!mx_ach_unlocked(&L,i)||!mx_ach_progress(&L,i,&cur,&target)||cur<target)fails++;}
    n=mx_meta_pack(&L,0,blob,sizeof blob);mx_meta_init(&S);
    if(!mx_meta_unpack(&S,&outfit,blob,n)||(S.ach>>25)!=63u)fails++;
  }
  /* Large imported progress must not wrap negative or lose unlocks. */
  {
    static MxWorld W;
    MxStats S; mx_meta_init(&S);
    S.kills = S.cells = S.booms = S.flops = S.shots = INT_MAX - 1;
    S.wins = S.oneShots = S.inflated = S.pops = INT_MAX - 1;
    S.pw[1] = INT_MAX - 1;
    S.lv_booms = S.lv_shots = INT_MAX - 1;
    W.nev = 8;
    for(int k = 0; k < 2; k++){
      W.ev[4*k+0].type = EV_CELL;
      W.ev[4*k+1].type = EV_BOOM;
      W.ev[4*k+2].type = EV_LAUNCH;
      W.ev[4*k+3].type = EV_TARGET;
    }
    W.man.mode = MAN_FLY; W.man.dive = 1;
    W.st_inflated = W.st_pops = W.st_pw[1] = 5;
    mx_meta_events(&S, &W);
    if(S.kills != INT_MAX || S.cells != INT_MAX || S.booms != INT_MAX ||
       S.flops != INT_MAX || S.shots != INT_MAX || S.inflated != INT_MAX ||
       S.pops != INT_MAX || S.pw[1] != INT_MAX || S.lv_shots != INT_MAX ||
       S.lv_booms != INT_MAX || S.maxChain != INT_MAX){
      puts("FAIL: saturating lifetime and level stats"); fails++;
    }
    W.st_inflated = W.st_pops = W.st_pw[1] = 0; W.nev = 0;
    mx_meta_events(&S, &W);
    if(S.inflated != INT_MAX || S.pops != INT_MAX || S.pw[1] != INT_MAX){
      puts("FAIL: world counter resets reduced lifetime totals"); fails++;
    }
    W.st_inflated = W.st_pops = W.st_pw[1] = 2;
    mx_meta_events(&S, &W);
    S.lv_shots = 1; W.level = -1; W.men = 2; W.score = 100;
    mx_meta_win(&S, &W);
    if(S.wins != INT_MAX || S.oneShots != INT_MAX){
      puts("FAIL: win totals wrapped"); fails++;
    }
    /* Save round-trip remains compatible with the existing v2 format. */
    uint8_t save[MX_SAVE_MAX]; MxStats loaded; int outfit = -1;
    mx_meta_init(&loaded);
    int len = mx_meta_pack(&S, 0, save, sizeof save);
    if(!len || !mx_meta_unpack(&loaded, &outfit, save, len) ||
       loaded.kills != INT_MAX || loaded.wins != INT_MAX || loaded.pw[1] != INT_MAX){
      puts("FAIL: saturated stats save round-trip"); fails++;
    }
  }
  printf(fails ? "ach_test: %d FAILED\n" : "ach_test: all passed\n", fails);
  return fails != 0;
}
