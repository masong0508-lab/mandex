#ifndef MX_CONTRACT_AWARDS_H
#define MX_CONTRACT_AWARDS_H
#include <stdint.h>
/* Derived solely from the existing per-level stars. Group boundaries match
   the contract directory: 16 demolition, 8 overtime, then groups of four. */
enum { MX_CONTRACT_AWARD_FIRST=25, MX_CONTRACT_AWARD_COUNT=6 };
typedef struct { int clear,three,groups,perfect; } MxContractProgress;
static inline MxContractProgress mx_contract_progress(const uint8_t *stars){
  MxContractProgress p={0,0,0,0};
  for(int i=0;i<MX_CONTRACT_COUNT;){
    int n=i==0?16:i==16?8:4,clear=0,three=0;
    for(int j=0;j<n;++j){int v=stars[MX_CONTRACT_START+i+j];clear+=v>0;three+=v>=3;}
    p.clear+=clear;p.three+=three;p.groups+=clear==n;p.perfect+=three==n;i+=n;
  }
  return p;
}
static inline int mx_contract_award_progress(MxContractProgress p,int index,int *cur,int *target){
  switch(index){
    case 0:*cur=p.clear;*target=1;return 1;
    case 1:*cur=p.clear;*target=25;return 1;
    case 2:*cur=p.clear;*target=100;return 1;
    case 3:*cur=p.three;*target=50;return 1;
    case 4:*cur=p.groups;*target=10;return 1;
    case 5:*cur=p.perfect;*target=5;return 1;
    default:return 0;
  }
}
static inline unsigned mx_contract_award_mask(MxContractProgress p){
  unsigned mask=0;
  for(int i=0;i<MX_CONTRACT_AWARD_COUNT;++i){int cur=0,target=1;
    if(mx_contract_award_progress(p,i,&cur,&target)&&cur>=target)mask|=1u<<i;
  }
  return mask;
}
#endif
