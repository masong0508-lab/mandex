#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "mx_ds_tile_fast.h"
static uint8_t a[1040] __attribute__((aligned(4))),b[1040] __attribute__((aligned(4))),tile[24] __attribute__((aligned(4)));
static uint32_t seed=0x84f561u;
static uint32_t next(void){seed=seed*1664525u+1013904223u;return seed;}
int main(void){
  unsigned copies=0,rows=0,hidden=0;
  for(int n=2;n<=4;n+=2)for(int d=0;d<4;d++)for(int s=0;s<4;s++)for(int k=0;k<1024;k++){
    for(unsigned i=0;i<sizeof tile;i++)tile[i]=(uint8_t)(next()>>24);
    memset(a,0x75,sizeof a);memset(b,0x75,sizeof b);
    if(n==4)mx_ds_copy4(a+4+d,tile+s);else mx_ds_copy2(a+4+d,tile+s);
    for(int y=0;y<n;y++)for(int x=0;x<n;x++)b[4+d+y*256+x]=tile[s+y*n+x];
    if(memcmp(a,b,sizeof a)){fprintf(stderr,"TILE_COPY_FAIL n=%d d=%d s=%d\n",n,d,s);return 1;}
    ++copies;
  }
  static const int windows[3][2]={{0,192},{0,164},{12,149}};
  for(int p=2;p<=4;p++)for(int cy=-240;cy<=360;cy++)for(int mode=0;mode<3;mode++){
    int lo=windows[mode][0],hi=windows[mode][1],first=0,end=60;
    mx_ds_clip_rows(cy,p,lo,hi,&first,&end);
    for(int y=0;y<60;y++){
      int py=y*p-cy,visible=py<hi&&py+p>lo,retained=y>=first&&y<end;
      if(visible&&!retained){fprintf(stderr,"TILE_ROW_FAIL p=%d cy=%d y=%d\n",p,cy,y);return 1;}
      hidden+=!retained;++rows;
    }
  }
  printf("DS_PACKED_TILE_PASS copies=%u row_checks=%u omitted_rows=%u\n",copies,rows,hidden);
  return 0;
}
