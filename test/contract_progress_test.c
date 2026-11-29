#include <stdio.h>
#include <string.h>
#include "mx_save_journal.h"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"contract progress line %d: %s\n",__LINE__,#x);return 1;}}while(0)
static MxWorld w;
int main(void){
  MxStats s,t;MxOptions opt;int outfit;uint32_t seq;
  unsigned char old[5628]={0},disk[6144]={0};mx_meta_init(&s);
  CHECK(MX_SAVE_MAX==6108&&MX_JOURNAL_MAX==6120&&MX_JOURNAL_DISK_BYTES==6144&&MX_SAVE_MAX<8192);
  memcpy(old,"MXS1",4);old[4]=4;old[5]=86;old[6]=4;
  old[67+60]=2;old[67+1109]=3;old[5622]=17;old[5623]=68;
  mx_journal_put32(old+67+1110+5+4*1109,89123);mx_journal_put32(old+5624,mx_crc32(old,5624));
  CHECK(mx_meta_unpack_opt(&s,&outfit,&opt,old,sizeof old)&&s.best[1109]==89123&&s.stars[60]==2&&s.stars[1109]==3&&opt.music_off&&opt.eco&&opt.nofight);
  for(int i=1110;i<1206;i++)CHECK(s.stars[i]==0&&s.best[i]==0);
  for(int i=1110;i<1206;i++)CHECK(mx_level_unlocked(&s,i)==(i<1113||i==1126||i>=1134));
  for(int i=1206;i<=1212;i++){
    CHECK(!mx_level_unlocked(&s,i)&&!mx_is_contract(i));
    mx_load(&w,i);
    CHECK(w.level==0);
  }
  CHECK(mx_campaign_next(&s,1206)==-1);
  mx_load(&w,1205);
  CHECK(w.level==1205&&w.men==9&&mx_mountain_altitude(&w)==0);
  w.level=1205;w.men=3;w.score=48200;mx_meta_win(&s,&w);
  int n=mx_journal_pack(&s,0,&opt,101,disk,sizeof disk);
  CHECK(n==6120&&mx_journal_record_size(disk,6144)==6120);
  CHECK(mx_journal_unpack(&t,&outfit,&opt,&seq,disk,n)&&seq==101&&t.stars[1205]==3&&t.best[1205]==48200&&t.stars[60]==2);
  CHECK(mx_campaign_next(&s,1109)<0&&mx_campaign_next(&s,1205)<0&&mx_campaign_next(&s,1110)==1111);
  return 0;
}
