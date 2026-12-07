/* Actual native grounding path vs the original three samples; active
   sector naming must identify the current source rather than the relay ID. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../core/mx.c"
static MxWorld w;
static uint32_t seed=42;
static uint32_t rnd(void){seed=1664525u*seed+1013904223u;return seed;}
int main(void){
  unsigned checks=0,names=0;
  for(int f=0;f<128;f++){
    for(unsigned i=0;i<sizeof w.grid;i++)
      w.grid[i]=(rnd()%101<(unsigned)(f%101))?1+(rnd()%8):0;
    for(int k=0;k<4096;k++){
      real x=R(((int)(rnd()%143360)-10240)/1024.0);
      real feet=R(((int)(rnd()%81920)-10240)/1024.0);
      int old=solid_at(&w,x,feet)||solid_at(&w,x-R(0.5),feet)||solid_at(&w,x+R(0.5),feet);
      if(target_grounded(&w,x,feet)!=old){fprintf(stderr,"TARGET_GROUND_FAIL fixture=%d sample=%d\n",f,k);return 1;}
      checks++;
    }
  }
  for(int l=0;l<MX_TOTAL_LEVELS;l++)for(int d=0;d<mx_level_stage_count(l);d++){
    w.level=l;w.district=d;
    int source=mx_stage_source(l,d);
    const char *expected=source>=MX_METRO_START&&source<MX_METRO_START+MX_METRO_STAGES?
      MX_TRIALS[mx_trial_source_index(source)].name:mx_level_name(source);
    if(strcmp(mx_stage_name(&w),expected)){fprintf(stderr,"STAGE_NAME_FAIL level=%d district=%d\n",l,d);return 1;}
    names++;
  }
  printf("TARGET_GROUND_PASS samples=%u stage_names=%u\n",checks,names);return 0;
}
