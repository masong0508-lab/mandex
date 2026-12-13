#include <stdio.h>
#include <string.h>
#include "mx_save_journal.h"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"contract progress line %d: %s\n",__LINE__,#x);return 1;}}while(0)
static MxWorld w;
int main(void){
  MxStats s,t;MxOptions opt;int outfit;uint32_t seq;
  unsigned char old[5628]={0},disk[MX_JOURNAL_DISK_BYTES]={0};mx_meta_init(&s);
  CHECK(MX_SAVE_MAX==8148&&MX_JOURNAL_MAX==8160&&MX_JOURNAL_DISK_BYTES==8192&&MX_SAVE_MAX<8192);
  memcpy(old,"MXS1",4);old[4]=4;old[5]=86;old[6]=4;
  old[67+60]=2;old[67+1109]=3;old[5622]=17;old[5623]=68;
  mx_journal_put32(old+67+1110+5+4*1109,89123);mx_journal_put32(old+5624,mx_crc32(old,5624));
  CHECK(mx_meta_unpack_opt(&s,&outfit,&opt,old,sizeof old)&&s.best[1109]==89123&&s.stars[60]==2&&s.stars[1109]==3&&opt.music_off&&opt.eco&&opt.nofight);
  for(int i=1110;i<MX_TOTAL_LEVELS;i++)CHECK(s.stars[i]==0&&s.best[i]==0);
  for(int i=1110;i<MX_TOTAL_LEVELS;i++)CHECK(mx_level_unlocked(&s,i)==(i<1113||i==1126||i>=1134));
  for(int i=MX_TOTAL_LEVELS;i<MX_TOTAL_LEVELS+7;i++){
    CHECK(!mx_level_unlocked(&s,i)&&!mx_is_contract(i));
    mx_load(&w,i);
    CHECK(w.level==0);
  }
  CHECK(mx_campaign_next(&s,MX_TOTAL_LEVELS)==-1);
  mx_load(&w,1205);
  CHECK(w.level==1205&&w.men==9&&mx_mountain_altitude(&w)==0);
  w.level=1205;w.men=3;w.score=48200;mx_meta_win(&s,&w);
  /* The previous 1,206-record v4 format has the same IDs. Exercise the
     last recovered job and verify the new records are blank after migration. */
  unsigned char prior[6120]={0};
  memcpy(prior,"MXJ1",4);mx_journal_put32(prior+4,99);
  unsigned char *payload=prior+8;
  memcpy(payload,"MXS1",4);payload[4]=4;payload[5]=182;payload[6]=4;
  payload[67+60]=2;payload[67+1205]=3;
  mx_journal_put32(payload+67+1206+5+4*1205,48200);
  mx_journal_put32(payload+6104,mx_crc32(payload,6104));
  mx_journal_put32(prior+6116,mx_crc32(prior,6116));
  CHECK(mx_journal_record_size(prior,sizeof prior)==6120);
  CHECK(mx_journal_unpack(&t,&outfit,&opt,&seq,prior,sizeof prior)&&seq==99&&
        t.stars[1205]==3&&t.best[1205]==48200&&t.stars[60]==2);
  for(int i=1206;i<MX_TOTAL_LEVELS;i++)CHECK(t.stars[i]==0&&t.best[i]==0);
  /* Previous 384-contract journal retains its exact slots. */
  unsigned char previous[7560]={0};
  memcpy(previous,"MXJ1",4);mx_journal_put32(previous+4,100);
  unsigned char *p=previous+8;
  memcpy(p,"MXS1",4);p[4]=4;p[5]=214;p[6]=5;
  p[67+1493]=3;
  mx_journal_put32(p+67+1494+5+4*1493,34567);
  mx_journal_put32(p+7544,mx_crc32(p,7544));
  mx_journal_put32(previous+7556,mx_crc32(previous,7556));
  CHECK(mx_journal_record_size(previous,sizeof previous)==7560);
  CHECK(mx_journal_unpack(&t,&outfit,&opt,&seq,previous,sizeof previous)&&
        seq==100&&t.stars[1493]==3&&t.best[1493]==34567);
  for(int i=1494;i<MX_TOTAL_LEVELS;i++)CHECK(!t.stars[i]&&!t.best[i]);
  /* Last 408-contract build: the exact 15-block journal stays readable. */
  unsigned char renewal[7680]={0};
  memcpy(renewal,"MXJ1",4);mx_journal_put32(renewal+4,101);
  unsigned char *r=renewal+8;
  memcpy(r,"MXS1",4);r[4]=4;r[5]=238;r[6]=5; /* 1518 records */
  r[67+1517]=3;
  mx_journal_put32(r+67+1518+5+4*1517,65432);
  mx_journal_put32(r+7664,mx_crc32(r,7664));
  mx_journal_put32(renewal+7676,mx_crc32(renewal,7676));
  CHECK(mx_journal_record_size(renewal,sizeof renewal)==7680);
  CHECK(mx_journal_unpack(&t,&outfit,&opt,&seq,renewal,sizeof renewal)&&
        seq==101&&t.stars[1517]==3&&t.best[1517]==65432);
  for(int i=1518;i<MX_TOTAL_LEVELS;i++)CHECK(!t.stars[i]&&!t.best[i]);
  /* v4 from the first 16-block release has the same disk footprint.
     Use the stored count, including when the rest of the block is padded. */
  unsigned char complexes[8192]={0};
  memcpy(complexes,"MXJ1",4);mx_journal_put32(complexes+4,102);
  unsigned char *q=complexes+8;
  memcpy(q,"MXS1",4);q[4]=4;q[5]=30;q[6]=6; /* 1566 records */
  q[67+1565]=2;mx_journal_put32(q+67+1566+5+4*1565,87654);
  mx_journal_put32(q+7904,mx_crc32(q,7904));
  mx_journal_put32(complexes+7916,mx_crc32(complexes,7916));
  CHECK(mx_journal_record_size(complexes,sizeof complexes)==7920);
  CHECK(mx_journal_unpack(&t,&outfit,&opt,&seq,complexes,7920)&&
        seq==102&&t.stars[1565]==2&&t.best[1565]==87654);
  for(int i=1566;i<MX_TOTAL_LEVELS;i++)CHECK(!t.stars[i]&&!t.best[i]);
  /* Preserve the most recent 480-contract archive, including its last ID. */
  unsigned char dispatch[8192]={0};
  memcpy(dispatch,"MXJ1",4);mx_journal_put32(dispatch+4,103);
  unsigned char *dp=dispatch+8;
  memcpy(dp,"MXS1",4);dp[4]=4;dp[5]=54;dp[6]=6;
  dp[67+1589]=3;mx_journal_put32(dp+67+1590+5+4*1589,56701);
  mx_journal_put32(dp+8024,mx_crc32(dp,8024));
  mx_journal_put32(dispatch+8036,mx_crc32(dispatch,8036));
  CHECK(mx_journal_record_size(dispatch,sizeof dispatch)==8040);
  CHECK(mx_journal_unpack(&t,&outfit,&opt,&seq,dispatch,8040)&&seq==103&&t.stars[1589]==3&&t.best[1589]==56701);
  for(int i=1590;i<MX_TOTAL_LEVELS;i++)CHECK(!t.stars[i]&&!t.best[i]);
  mx_load(&w,MX_TOTAL_LEVELS-1);
  CHECK(w.level==MX_TOTAL_LEVELS-1&&w.men==10&&mx_mountain_altitude(&w)==0);
  w.men=3;w.score=56789;mx_meta_win(&s,&w);
  int n=mx_journal_pack(&s,0,&opt,101,disk,sizeof disk);
  CHECK(n==MX_JOURNAL_MAX&&mx_journal_record_size(disk,sizeof disk)==n);
  CHECK(mx_journal_unpack(&t,&outfit,&opt,&seq,disk,n)&&seq==101&&
        t.stars[1205]==3&&t.best[1205]==48200&&t.stars[60]==2&&
        t.stars[MX_TOTAL_LEVELS-1]==3&&t.best[MX_TOTAL_LEVELS-1]==56789);
  CHECK(mx_campaign_next(&s,1109)<0&&mx_campaign_next(&s,1205)<0&&
        mx_campaign_next(&s,MX_TOTAL_LEVELS-1)<0&&mx_campaign_next(&s,1110)==1111);
  return 0;
}
