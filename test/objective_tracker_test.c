#include <stdio.h>
#include <string.h>
#include "mx_objective.h"

static MxWorld w;
static int fails;
#define CHECK(x,msg) do{if(!(x)){fprintf(stderr,"FAIL: %s\n",msg);fails++;}}while(0)
static MxObjective snap(void){return mx_objective_snapshot(&w);}

int main(void){
  memset(&w,0,sizeof w);
  w.state=MX_PLAY; w.level=0; w.ntargets=3; w.men=3;
  w.man.mode=MAN_AIM; w.man.x=RI(20);
  for(int i=0;i<3;i++){w.targets[i].alive=1;w.targets[i].x=RI(40+i*5);}
  MxObjective o=snap();
  CHECK(o.phase==MX_OBJ_EVICT && o.remaining==3 && o.total==3,
        "damage percentage never replaces the actual three-landlord objective");
  w.targets[0].alive=0;w.targets[1].alive=0;
  o=snap();
  CHECK(o.phase==MX_OBJ_LAST && o.remaining==1 && o.direction==1,
        "last living landlord is right of the player");
  w.man.x=RI(70);
  CHECK(snap().direction==-1,"last landlord direction follows the player's position");
  w.man.x=w.targets[2].x;
  CHECK(snap().direction==0,"aligned target has no misleading arrow");
  w.man.mode=MAN_NONE;w.men=0;
  CHECK(snap().phase==MX_OBJ_NO_MEN,
        "no lives remain: do not promise a new shot");
  w.targets[2].alive=0;
  CHECK(snap().phase==MX_OBJ_SECURE,
        "all landlords gone but 1.6 second win confirmation still running");
  w.level=MX_HQ_LEVEL;w.district=0;
  CHECK(snap().phase==MX_OBJ_DISTRICT,"HQ first district will advance");
  w.district=1;
  CHECK(snap().phase==MX_OBJ_DISTRICT,"HQ second district will advance");
  w.district=MX_HQ_DISTRICTS-1;
  CHECK(snap().phase==MX_OBJ_SECURE,"HQ final district will end normally");
  w.state=MX_WIN;
  CHECK(snap().phase==MX_OBJ_COMPLETE,"completed game state overrides settling");
  w.state=MX_LOSE;
  CHECK(snap().phase==MX_OBJ_FAILED,"loss overrides any remaining landlord counts");
  /* Edge hints are evaluated in screen pixels, independently of camera
     scale and stereo projection. Never draw a cue over a visible actor. */
  MxObjectiveEdge e=mx_objective_edge(110,110,256,192,64,12);
  CHECK(e.dir==MX_EDGE_NONE,"visible final landlord receives no compass");
  e=mx_objective_edge(-40,110,256,192,64,12);
  CHECK(e.dir==MX_EDGE_LEFT && e.x==22 && e.y==110,"offscreen left");
  e=mx_objective_edge(330,105,256,192,64,12);
  CHECK(e.dir==MX_EDGE_RIGHT && e.x==234,"offscreen right");
  e=mx_objective_edge(100,-80,256,192,64,12);
  CHECK(e.dir==MX_EDGE_UP && e.y==73,"above the camera/header");
  e=mx_objective_edge(180,330,256,192,64,12);
  CHECK(e.dir==MX_EDGE_DOWN && e.y==170,"below playfield/controls");
  CHECK(mx_objective_edge(-1,-80,256,192,64,12).dir==MX_EDGE_UP,"just left, far above");
  CHECK(mx_objective_edge(257,330,256,192,64,12).dir==MX_EDGE_DOWN,"just right, far below");
  e=mx_objective_edge(-42,340,256,192,64,12);
  CHECK(e.dir==MX_EDGE_LEFT && e.y==170,"diagonal target clamps safely");
  e=mx_objective_edge(100,100,30,192,64,12);
  CHECK(e.dir==MX_EDGE_NONE,"very narrow screen disables unsafe locator");
  /* The full native marker must not overlap mission text or controls. */
  const int marker_sizes[][9]={{640,480,74,34,44,14,13,43,13},
                               {400,240,54,30,30,10,10,29,9}};
  for(int i=0;i<2;i++){
    const int *q=marker_sizes[i];
    for(int sy=-100;sy<=q[1]+100;sy+=20)for(int sx=-100;sx<=q[0]+100;sx+=20){
      e=mx_objective_edge_inset(sx,sy,q[0],q[1],q[2],q[3],q[4],q[5],q[6]);
      if(e.dir)CHECK(e.x-q[7]>=0 && e.x+q[7]<=q[0] &&
        e.y-q[8]>=q[2] && e.y+q[8]<=q[1]-q[3],"entire large marker inside usable view");
    }
  }
  w.state=MX_PLAY;w.level=0;w.men=3;w.man.mode=MAN_AIM;
  w.targets[2].alive=1;
  CHECK(snap().target_index==2,"last landlord index points to actual live NPC");
  w.targets[2].alive=0;
  CHECK(snap().remaining==0 && snap().target_index==-1,
        "no stale locator after final eviction");
  CHECK(strcmp(mx_objective_label(MX_OBJ_LAST),"LAST LANDLORD")==0,
        "shared, understandable short label");
  CHECK(strcmp(mx_objective_label(MX_OBJ_DISTRICT),"NEXT DISTRICT")==0,
        "multi-district stage label");
  /* The mountain flag becomes the navigation target after the last
     eviction, without clearing or bypassing the real summit condition. */
  w.level=MX_MOUNTAIN_LEVEL;w.district=MX_MOUNTAIN_STAGES-1;
  w.summit_reached=0;w.men=1;w.man.mode=MAN_WALK;
  real x=0,y=0;o=snap();
  CHECK(o.phase==MX_OBJ_SUMMIT&&o.target_index==-1,"summit phase only after last eviction");
  CHECK(mx_objective_locator(&w,&o,&x,&y)&&x==RI(105)&&y==RI(9),"summit locator equals flag position");
  CHECK(strcmp(mx_objective_hint(o.phase,MX_EDGE_RIGHT,1),"PEAK >")==0,"right summit hint");
  CHECK(strcmp(mx_objective_hint(o.phase,MX_EDGE_DOWN,0),"PEAK DOWN")==0,"down summit hint");
  CHECK(strcmp(mx_objective_hint(MX_OBJ_LAST,MX_EDGE_DOWN,1),"LAST DN")==0,"old DS label preserved");
  CHECK(mx_objective_edge(330,25,256,192,64,12).dir==MX_EDGE_RIGHT,"summit offscreen direction");
  CHECK(mx_objective_edge(180,100,256,192,64,12).dir==MX_EDGE_NONE,"visible summit no extra cue");
  w.summit_reached=1;o=snap();
  CHECK(o.phase==MX_OBJ_SECURE&&!mx_objective_locator(&w,&o,&x,&y),"no stale cue after arrival");
  w.summit_reached=0;w.men=0;w.man.mode=MAN_NONE;o=snap();
  CHECK(o.phase==MX_OBJ_NO_MEN&&!mx_objective_locator(&w,&o,&x,&y),"no misleading peak cue after no lives remain");
  w.men=1;w.man.mode=MAN_WALK;w.targets[2].alive=1;o=snap();
  CHECK(o.phase==MX_OBJ_LAST&&mx_objective_locator(&w,&o,&x,&y)&&x==w.targets[2].x,"last landlord takes priority");
  w.state=MX_WIN;
  CHECK(!mx_objective_locator(&w,&o,&x,&y),"stale locator suppressed on win");
  CHECK(!mx_objective_missed_summit(&w),"win cannot display a missed peak");
  w.state=MX_LOSE;
  CHECK(!mx_objective_missed_summit(&w),"living landlord retains eviction failure");
  w.targets[2].alive=0;
  CHECK(mx_objective_missed_summit(&w),"cleared eviction but missed summit has an accurate reason");
  w.summit_reached=1;
  CHECK(!mx_objective_missed_summit(&w),"arrived summit cannot be missed");
  w.summit_reached=0;w.district=MX_MOUNTAIN_STAGES-2;
  CHECK(!mx_objective_missed_summit(&w),"earlier sector cannot report summit failure");
  w.district=MX_MOUNTAIN_STAGES-1;w.state=MX_PLAY;
  CHECK(!mx_objective_missed_summit(&w),"active mission is not a failure");
  if(fails)return 1;
  puts("OBJECTIVE_TRACKER_PASS eviction=1 final_target=1 directions=3 hq_stages=3 summit_locator=1");
  return 0;
}
