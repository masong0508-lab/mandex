/* Rebuild the two fixture journals with each original core (see fixture README).
 * On the current core, read each converted file and verify against a native save.
 * The archived/core-specific branches compile in their respective checkouts. */
#include "mx_save_journal.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv){
  if(argc != 2 || (strcmp(argv[1], "pr58") && strcmp(argv[1], "pr59"))) return 2;
  int pr58 = !strcmp(argv[1], "pr58");
  int count = pr58 ? 84 : 132;
  MxStats want;
  MxOptions opts;
  mx_meta_init(&want);
  mx_options_default(&opts);
  want.kills=1; want.cells=2; want.booms=3; want.maxChain=4; want.shots=5;
  want.flops=6; want.wins=7; want.oneShots=8; want.bestScore=987654;
  want.inflated=10; want.pops=11; want.ach=0x120041;
  for(int i=0;i<4;i++) want.pw[i]=12+i;
  opts.tool=pr58 ? 7 : 6;
  opts.collapse=1; opts.nofight=1;
  for(int i=0;i<count;i++){
    int dest=i;
#if MX_SAVE_VERSION >= 4
    if(i>=60) dest=(pr58 ? 1110 : 1134)+i-60;
#endif
    want.stars[dest]=(i%3)+1;
    want.best[dest]=100001u + 113u*i;
  }

  const uint32_t generation=0xfffffffeu;
  const int outfit=8;
#if MX_SAVE_VERSION == 2
  uint8_t journal[MX_JOURNAL_MAX];
  if((int)sizeof want.stars != count) return 2;
  int n=mx_journal_pack(&want,outfit,&opts,generation,journal,sizeof journal);
  return n<=0 || fwrite(journal,1,n,stdout)!=(size_t)n;
#else
  MxStats got;
  MxOptions got_opts;
  int got_outfit=-1;
  uint8_t input[8192], expected[MX_SAVE_MAX], decoded[MX_SAVE_MAX];
  int size=(int)fread(input,1,sizeof input,stdin);
  if(fgetc(stdin)!=EOF || size<4) return 1;
  mx_meta_init(&got);
  const uint8_t *payload=input;
  if(!memcmp(input,"MXJ1",4)){
    payload=input+8;
    uint32_t gen;
    int n=mx_journal_record_size(input,size);
    if(n!=MX_JOURNAL_MAX || !mx_journal_unpack(&got,&got_outfit,&got_opts,&gen,input,n) ||
       gen!=generation) return 1;
  }else if(size < MX_SAVE_MAX || !mx_meta_unpack_opt(&got,&got_outfit,&got_opts,input,size)) return 1;
  int n=mx_meta_pack_opt(&want,outfit,&opts,expected,sizeof expected);
  int m=mx_meta_pack_opt(&got,got_outfit,&got_opts,decoded,sizeof decoded);
  return n!=MX_SAVE_MAX || m!=n || memcmp(expected,decoded,n)!=0 || memcmp(expected,payload,n)!=0;
#endif
}
