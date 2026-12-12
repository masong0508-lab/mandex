#include "mx_trial_nav.h"
#include <stdio.h>

#define CHECK(x) do { if(!(x)){fprintf(stderr,"Contract navigation, line %d: %s\n",__LINE__,#x);return 1;} } while(0)

int main(void){
  MxStats s;
  mx_meta_init(&s);
  CHECK(mx_contract_toggle(0)==1110);
  CHECK(MX_CONTRACT_COUNT==480 && MX_CONTRACT_GROUPS==116);
  CHECK(mx_contract_toggle(1205)==0);
  CHECK(mx_contract_toggle(MX_TOTAL_LEVELS-1)==0);

  int selected=1110;
  for(int i=MX_CONTRACT_START;i<MX_TOTAL_LEVELS;i++){
    CHECK(selected==i);
    CHECK(mx_level_visible(&s,selected));
    CHECK(mx_visible_level_step(&s,selected,-1)==(i==MX_CONTRACT_START?MX_TOTAL_LEVELS-1:i-1));
    selected=mx_visible_level_step(&s,selected,1);
  }
  CHECK(selected==1110);

  for(int g=0;g<MX_CONTRACT_GROUPS;g++){
    int first=g==0?1110:g==1?1126:1134+(g-2)*4;
    int end=g==0?1126:g==1?1134:first+4;
    CHECK(selected==first);
    CHECK(mx_trial_next_unfinished(&s,selected)==first);
    CHECK(mx_campaign_next(&s,end-1)==-1);
    if(g)CHECK(mx_visible_district_step(&s,selected,-1)==(g==1?1110:g==2?1126:first-4));
    selected=mx_visible_district_step(&s,selected,1);
  }
  CHECK(selected==1110);
  CHECK(mx_visible_district_step(&s,1110,-1)==MX_TOTAL_LEVELS-4);

  s.stars[1110]=3;
  CHECK(mx_trial_next_unfinished(&s,1110)==1111);
  CHECK(mx_campaign_next(&s,1110)==1111);
  CHECK(!mx_level_unlocked(&s,1113));
  s.stars[1112]=1;
  CHECK(mx_level_unlocked(&s,1113));
  int count=0;
  CHECK(mx_contract_summary(&s,1110,&count)==2&&count==16);
  CHECK(mx_contract_summary(&s,0,&count)==0&&count==0);
  int stars=0;
  CHECK(mx_contract_summary_full(&s,1110,&count,&stars)==2&&count==16&&stars==4);
  CHECK(mx_contract_summary_full(&s,0,&count,&stars)==0&&count==0&&stars==0);
  for(int g=0;g<MX_CONTRACT_GROUPS;++g){
    int first=mx_contract_first(g),n=mx_contract_count(g),expected=0;
    for(int i=0;i<n;++i){s.stars[first+i]=(uint8_t)(i%5);expected+=i%5>3?3:i%5;}
    CHECK(mx_contract_summary_full(&s,first,&count,&stars)==n-(n+4)/5&&count==n&&stars==expected);
  }
  /* Every possible lone remaining job is discoverable from any group.
     All preceding unlock prerequisites are satisfied in this fixture. */
  int checks=0;
  for(int i=MX_CONTRACT_START;i<MX_TOTAL_LEVELS;++i){
    memset(s.stars+MX_CONTRACT_START,3,MX_CONTRACT_COUNT);
    s.stars[i]=0;
    for(int g=0;g<MX_CONTRACT_GROUPS;++g){
        CHECK(mx_trial_next_unfinished(&s,mx_contract_first(g))==i);
        ++checks;
    }
  }
  memset(s.stars+MX_CONTRACT_START,3,MX_CONTRACT_COUNT);
  CHECK(mx_trial_next_unfinished(&s,1110)==-1);
  CHECK(mx_contract_next_star(&s,1110)==-1&&mx_contract_next_star(&s,0)==-1);
  for(int i=MX_CONTRACT_START;i<MX_TOTAL_LEVELS;++i){
    s.stars[i]=1+i%2;
    for(int g=0;g<MX_CONTRACT_GROUPS;++g)
        CHECK(mx_contract_next_star(&s,mx_contract_first(g))==i);
    s.stars[i]=3;
  }
  s.stars[1110]=1;s.stars[1134]=2;
  CHECK(mx_contract_next_star(&s,1134)==1134);
  CHECK(mx_contract_next_star(&s,1110)==1110);
  mx_meta_init(&s);
  CHECK(mx_contract_finish_district(&s,0)==-1);
  CHECK(mx_contract_finish_district(&s,1110)==-1);
  s.stars[1110]=1;
  s.stars[1134]=2;s.stars[1136]=1;
  s.stars[1490]=1;s.stars[1491]=2;s.stars[1492]=3;
  CHECK(mx_contract_finish_district(&s,1134)==1493);
  s.stars[1135]=1;
  CHECK(mx_contract_finish_district(&s,1134)==1137);
  CHECK(mx_contract_finish_district(&s,1138)==1493);
  s.stars[1493]=1;
  CHECK(mx_contract_finish_district(&s,1490)==1137);
  s.stars[1137]=2;
  CHECK(mx_contract_finish_district(&s,1134)==1111);
  memset(s.stars+MX_CONTRACT_START,3,MX_CONTRACT_COUNT);
  CHECK(mx_contract_finish_district(&s,1110)==-1);
  for(int i=MX_CONTRACT_START;i<MX_TOTAL_LEVELS;i++){
    s.stars[i]=0;
    CHECK(mx_contract_finish_district(&s,MX_TOTAL_LEVELS-1)==i);
    s.stars[i]=3;
  }
  /* Only fully cleared districts participate. Every isolated upgrade
     is selected from every group, with no changes to progress. */
  mx_meta_init(&s);
  CHECK(mx_contract_perfect_district(&s,0)==-1);
  CHECK(mx_contract_perfect_district(&s,1110)==-1);
  memset(s.stars+MX_CONTRACT_START,3,MX_CONTRACT_COUNT);
  CHECK(mx_contract_perfect_district(&s,1110)==-1);
  unsigned perfect_checks=0;
  for(int i=MX_CONTRACT_START;i<MX_TOTAL_LEVELS;++i){
    s.stars[i]=1+i%2;
    for(int g=0;g<MX_CONTRACT_GROUPS;++g){
      CHECK(mx_contract_perfect_district(&s,mx_contract_first(g))==i);
      ++perfect_checks;
    }
    s.stars[i]=0; /* one missing clear is not a three-star replay */
    CHECK(mx_contract_perfect_district(&s,i)==-1);
    s.stars[i]=3;
  }
  s.stars[1110]=1;s.stars[1111]=1;
  s.stars[1134]=2;s.stars[1138]=1;
  CHECK(mx_contract_perfect_district(&s,1110)==1134);
  CHECK(mx_contract_perfect_district(&s,1138)==1138);
  s.stars[1135]=0;
  CHECK(mx_contract_perfect_district(&s,1134)==1138);
  s.stars[1138]=3;
  CHECK(mx_contract_perfect_district(&s,1134)==1110);
  char label[20];
  for(int g=0;g<MX_CONTRACT_GROUPS;++g){
    int n=mx_contract_count(g);
    for(int cleared=0;cleared<=n;++cleared){
      char expected[32];
      snprintf(expected,sizeof expected,"GROUP %03d/%03d %02d/%02d",g+1,MX_CONTRACT_GROUPS,cleared,n);
      mx_contract_card_progress(label,g+1,MX_CONTRACT_GROUPS,cleared,n);
      CHECK(!strcmp(label,expected));
    }
  }
  printf("CONTRACT_PERFECT_DISTRICT_PASS %u cross-group cases and three-digit labels\n",perfect_checks);
  puts("CONTRACT_FINISH_DISTRICT_PASS 480 final jobs, group ranking, wrap and empty routes");
  puts("CONTRACT_STAR_REPLAY_PASS 55680 cross-group cases");
  puts("CONTRACT_NATIVE_NAV_PASS 480 jobs, 116 groups and independent completion routes");
  printf("CONTRACT_RESUME_PASS %d cross-group cases\n",checks);
  return 0;
}
