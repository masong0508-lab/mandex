#include "../core/market.h"
#include <stdio.h>

static GhState pose;
const GhState *gh_state(void){return &pose;}
const char *gh_prompt(void){return "";}

/* Freeze the camera and ambient clock. Only motions in the bench
   choreography can change pixels around the two characters. */
static unsigned bench_pixels(int remaining){
  pose.bench_ticks=remaining;
  gh_draw();
  const uint16_t *fb=gh_pixels();
  unsigned hash=2166136261u;
  for(int y=GH_GROUND-57;y<=GH_GROUND;y++){
    for(int x=GH_BATHER-32;x<GH_BATHER+32;x++){
      hash^=fb[y*GH_WIDTH+x-pose.camera];
      hash*=16777619u;
    }
  }
  return hash;
}

int main(void){
  pose.area=GH_BATH;
  pose.x=GH_BATHER;
  pose.y=GH_GROUND;
  pose.camera=pose.x-110;
  pose.facing=1;
  pose.grounded=1;
  pose.bench_seen=1;
  pose.won=1;
  pose.frame=127;
  pose.bath_bare=1;
  unsigned hashes[GH_BENCH_DANCE-GH_BENCH_STEAM];
  unsigned previous=0;
  int unique=0, longest=0, hold=0, settled_changes=0;
  for(int t=GH_BENCH_DANCE;t>GH_BENCH_STEAM;t--){
    unsigned h=bench_pixels(t);
    int known=0;
    for(int j=0;j<unique;j++)if(hashes[j]==h)known=1;
    if(!known)hashes[unique++]=h;
    hold=(h==previous)?hold+1:1;
    if(hold>longest)longest=hold;
    if(t<GH_BENCH_STEAM+12 && h!=previous)settled_changes++;
    previous=h;
  }
  printf("Pre-steam dance: %d distinct couple poses, longest hold %d ticks, %d end-beat changes\n",
         unique,longest,settled_changes);
  return (unique<14 || longest>12 || settled_changes<2);
}
