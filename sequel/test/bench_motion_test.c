#include "../core/market.h"
#include "../core/support_pose.h"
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

static int check_motion(const char *stage,int start,int end){
  unsigned hashes[GH_BENCH_DANCE-GH_BENCH_STEAM];
  unsigned previous=0;
  int unique=0, longest=0, hold=0, settled_changes=0;
  for(int t=start;t>end;t--){
    unsigned h=bench_pixels(t);
    int known=0;
    for(int j=0;j<unique;j++)if(hashes[j]==h)known=1;
    if(!known)hashes[unique++]=h;
    hold=(h==previous)?hold+1:1;
    if(hold>longest)longest=hold;
    if(t<end+12 && h!=previous)settled_changes++;
    previous=h;
  }
  printf("%s: %d distinct couple poses, longest hold %d ticks, %d end-beat changes\n",
         stage,unique,longest,settled_changes);
  return (unique<14 || longest>12 || settled_changes<2);
}

static int support_geometry(void){
  for(int facing=-1;facing<=1;facing+=2)for(int gesture=0;gesture<=8;gesture+=2){
    GhSupportPose first=gh_support_pose(0,120,facing,gesture),prev=first;
    for(int tick=1;tick<=120;++tick){
      GhSupportPose p=gh_support_pose(tick,120,facing,gesture);
      if(p.hip_y<-12||p.hip_y>-10||p.chest_y!=p.hip_y-11||p.head_y!=p.chest_y-9)return 1;
      for(int i=0;i<2;++i){
        if(p.foot_x[i]!=first.foot_x[i]||p.foot_y[i]!=-2||
           p.knee_y[i]<=p.hip_y||p.knee_y[i]>=p.foot_y[i]||
           p.shoulder_y[i]!=p.chest_y+1)return 1;
        if(gh_phys_abs(p.knee_x[i]-prev.knee_x[i])>2 ||
           gh_phys_abs(p.hand_y[i]-prev.hand_y[i])>2)return 1;
      }
      prev=p;
    }
    if(prev.hip_x!=first.hip_x||prev.hip_y!=first.hip_y)return 1;
  }
  return 0;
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
  int wide=check_motion("Seated dance",GH_BENCH_DANCE,GH_BENCH_ROCK);
  int close=check_motion("Close shots",GH_BENCH_ROCK,GH_BENCH_STEAM);
  /* Freeze ambient time, and verify distinct framing and reaction motion. */
  pose.bath_bare=0;
  unsigned greeting=bench_pixels(GH_BENCH_GREETING-1);
  unsigned reply=bench_pixels(GH_BENCH_REPLY-1);
  unsigned welcome=bench_pixels(GH_BENCH_WELCOME-1);
  unsigned settle=bench_pixels(GH_BENCH_SETTLE-1);
  unsigned goodbye=bench_pixels(GH_BENCH_OUTRO-1);
  unsigned returned=bench_pixels(GH_BENCH_RETURN-1);
  int reaction_failure=(greeting==reply || goodbye==returned ||
      greeting==bench_pixels(GH_BENCH_GREETING-22) ||
      reply==bench_pixels(GH_BENCH_REPLY-22) ||
      goodbye==bench_pixels(GH_BENCH_OUTRO-22) ||
      welcome==bench_pixels(GH_BENCH_WELCOME-60) ||
      settle==bench_pixels(GH_BENCH_SETTLE-60));
  if(reaction_failure) puts("Invitation framing lacks a distinct animated reaction");
  int geometry=support_geometry();
  if(geometry)puts("Covered support geometry lost planted feet or a connected joint");
  return wide || close || reaction_failure || geometry;
}
