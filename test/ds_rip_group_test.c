#include "mx_ds_tile_fast.h"
#include <assert.h>
#include <stdio.h>
static uint8_t paper[24];
static const int pos[]={1,2,3,4,8,9,10,11,12,13,17,18,19,20};
int main(void){unsigned pass=0,skips=0;
 for(unsigned bits=0;bits<(1u<<14);bits++){
  memset(paper,0,sizeof paper);
  for(unsigned j=0;j<14;j++)paper[pos[j]]=(bits&(1u<<j))?(uint8_t)(1+(j*17)%255):0;
  const uint8_t *p=paper+9;
  int want=1;
  for(int i=0;i<4;i++)if(!p[i]||!p[i-1]||!p[i+1]||!p[i-8]||!p[i+8])want=0;
  int got=mx_ds_rip_intact4(p,8);assert(got==want);pass++;skips+=got;
 }
 for(unsigned v=0;v<65536;v++){
  uint8_t p[]={ (uint8_t)v,(uint8_t)(v>>8),(uint8_t)(255-(v&255)),(uint8_t)(255-(v>>8))};
  assert(mx_ds_paper_nonzero4(p)==!!(p[0]&&p[1]&&p[2]&&p[3]));pass++;
 }
 printf("RIP_INTACT_PASS cases=%u fully_intact_masks=%u\n",pass,skips);
}
