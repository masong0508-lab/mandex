/* Independent occupancy-count reference. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "mx.h"
static MxWorld w;
static uint32_t seed=0x518eaf7bu;
static uint32_t rnd(void){seed=seed*1664525u+1013904223u;return seed;}
static int reference(void){
  int n=0;for(int i=0;i<MX_ROWS*MX_COLS;i++)n+=w.grid[i]!=0;return n;
}
int main(void){
  unsigned cases=0;
  for(int f=0;f<4096;f++){
    for(int i=0;i<MX_ROWS*MX_COLS;i++){
      uint32_t r=rnd();
      w.grid[i]=(r%101u<(unsigned)(f%101))?(uint8_t)(r>>24):0;
    }
    if(mx_cells_left(&w)!=reference()){fprintf(stderr,"CELL_COUNT_FAIL grid=%d\n",f);return 1;}
    cases++;
  }
  for(int lane=0;lane<4;lane++)for(int value=0;value<256;value++){
    memset(w.grid,0,sizeof w.grid);w.grid[lane]=(uint8_t)value;
    if(mx_cells_left(&w)!=reference()){fprintf(stderr,"CELL_COUNT_FAIL lane=%d value=%d\n",lane,value);return 1;}
    cases++;
  }
  printf("CELL_COUNT_PASS grids=%u\n",cases);return 0;
}
