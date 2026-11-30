/* Presentation controls for the native result clips. Platform input
   supplies fresh button edges so a rejected grab cannot steal ownership
   later when a stylus lifts, a pose turns, or a different screen closes. */
#ifndef MX_RESULT_CONTROLS_H
#define MX_RESULT_CONTROLS_H
#include "mx_result_body.h"

enum { MX_RC_STYLUS=1, MX_RC_LEFT, MX_RC_RIGHT, MX_RC_BELLY };
enum { MX_RC_L=1, MX_RC_R=2, MX_RC_A=4 };
enum { MX_RC_NO_ACTION=-1, MX_RC_CONTINUE, MX_RC_MENU };
typedef struct { int x,y,w,h; } MxResultRect;

/* Both handheld panels use the same fractions of their 256/320 px width.
   Hit testing uses the same rounded rectangle as visible button borders. */
static inline MxResultRect mx_result_button(int action,int width){
  int x=4+126*action;
  return (MxResultRect){x*width/256,170*width/256,122*width/256,20*width/256};
}
static inline int mx_result_button_at(int x,int y,int width){
  for(int i=MX_RC_CONTINUE;i<=MX_RC_MENU;i++){
    MxResultRect r=mx_result_button(i,width);
    if(x>=r.x && x<r.x+r.w && y>=r.y && y<r.y+r.h)return i;
  }
  return MX_RC_NO_ACTION;
}
static inline const char *mx_result_button_label(int action,int won){
  return action==MX_RC_MENU?"MENU":won?"CONTINUE":"RETRY";
}

enum {
  MX_RP_IDLE, MX_RP_BRACE, MX_RP_SALUTE, MX_RP_CHEER, MX_RP_POINT_L, MX_RP_POINT_R,
  MX_RP_SAD, MX_RP_SPIN_IN, MX_RP_SPIN_OUT, MX_RP_BACK, MX_RP_DANCE_A, MX_RP_DANCE_B,
  MX_RP_REST
};
enum {
  MX_RC_FRONT=(1<<MX_RB_BELLY)|(1<<MX_RB_PIT_L)|(1<<MX_RB_PIT_R),
  MX_RC_REAR=(1<<MX_RB_CHEEK_L)|(1<<MX_RB_CHEEK_R)
};
enum { MX_RC_INACTIVE, MX_RC_SALUTE, MX_RC_CHEER, MX_RC_POINT, MX_RC_TURNAROUND, MX_RC_DEFEAT };
typedef struct { uint8_t frame,step,contacts; } MxResultPose;
typedef struct {
  MxResultBody body;
  MxResultPose pose;
  uint8_t clip,tick;
  int8_t pair_direction;
} MxResultControls;

static inline MxResultPose mx_result_sample(int clip,int t){
  if(clip==MX_RC_TURNAROUND){
    if(t<57)return (MxResultPose){MX_RP_SPIN_IN,t*13/57,0};
    if(t<165)return (MxResultPose){MX_RP_BACK,0,MX_RC_REAR};
    if(t<222){
      int step=11-(t-165)*12/57;
      return (MxResultPose){step?MX_RP_SPIN_OUT:MX_RP_SPIN_IN,step,0};
    }
    if(t<240)return (MxResultPose){t<231?MX_RP_DANCE_A:MX_RP_DANCE_B,0,0};
  }else{
    /* Each beat holds its existing artwork until the next start tick. */
    typedef struct { uint8_t end,frame; } Beat;
    static const Beat beats[][7]={
      [MX_RC_SALUTE]={{13,MX_RP_IDLE},{43,MX_RP_BRACE},{121,MX_RP_SALUTE},{159,MX_RP_POINT_L}},
      [MX_RC_CHEER]={{14,MX_RP_IDLE},{37,MX_RP_BRACE},{60,MX_RP_CHEER},{83,MX_RP_POINT_L},
                     {106,MX_RP_CHEER},{128,MX_RP_POINT_R},{165,MX_RP_CHEER}},
      [MX_RC_POINT]={{14,MX_RP_IDLE},{47,MX_RP_BRACE},{114,MX_RP_POINT_L},{181,MX_RP_POINT_R}},
      [MX_RC_DEFEAT]={{73,MX_RP_SAD},{111,MX_RP_BRACE},{144,MX_RP_IDLE}}
    };
    for(unsigned i=0;i<sizeof beats[0]/sizeof beats[0][0];i++){
      if(!beats[clip][i].end)break;
      if(t<beats[clip][i].end)return (MxResultPose){beats[clip][i].frame,0,0};
    }
  }
  return (MxResultPose){MX_RP_REST,0,MX_RC_FRONT};
}
static inline MxResultPose mx_result_controls_pose(const MxResultControls *controls){
  return controls->pose;
}
static inline void mx_result_controls_reset(MxResultControls *controls){
  *controls=(MxResultControls){0};
}
static inline void mx_result_controls_begin(MxResultControls *controls,int won,int level,int score){
  mx_result_controls_reset(controls);
  controls->clip=won?MX_RC_SALUTE+(((unsigned)level+(unsigned)score)&3u):MX_RC_DEFEAT;
  controls->pose=mx_result_sample(controls->clip,0);
}
static inline void mx_result_controls_tick(MxResultControls *controls){
  /* Hold the displayed sample through the tick that settles the last spring.
     An owner can be stationary with zero velocity and displacement. */
  if(controls->body.moving){
    mx_result_body_tick(&controls->body);
    return;
  }
  if(controls->pose.frame==MX_RP_REST || !controls->clip)return;
  for(int i=0;i<MX_RB_COUNT;i++)if(controls->body.region[i].owner)return;
  controls->pose=mx_result_sample(controls->clip,++controls->tick);
  int rear=controls->pose.contacts==MX_RC_REAR;
  if(controls->body.rear!=rear)controls->pair_direction=0;
  mx_result_body_set_rear(&controls->body,rear);
}
static inline void mx_result_pad(MxResultControls *controls,int down,int held,int dx,int dy){
  MxResultBody *body=&controls->body;
  const MxRbPoint zero={0,0};
  for(int i=0;i<3;i++){
    if(!(held&(1<<i)))mx_result_body_release(body,MX_RC_LEFT+i);
  }
  for(int i=0;i<3;i++){
    int bit=1<<i;
    if(!(down&held&bit))continue;
    MxRbRegion region=i==2?MX_RB_BELLY:(MxRbRegion)((body->rear?MX_RB_CHEEK_L:MX_RB_PIT_L)+i);
    if(!(controls->pose.contacts&(1<<region)))continue;
    if(mx_result_body_begin(body,region,MX_RC_LEFT+i,zero) && bit!=MX_RC_A)controls->pair_direction=0;
  }
  int both=body->rear && body->region[MX_RB_CHEEK_L].owner==MX_RC_LEFT &&
                         body->region[MX_RB_CHEEK_R].owner==MX_RC_RIGHT;
  /* After either shoulder lifts, the other keeps its outward target until
     the player centers or reverses the horizontal control. A fresh solo
     grab always gets unrestricted directional movement. */
  int direction=(dx>0)-(dx<0);
  if(both)controls->pair_direction=direction;
  else if(direction!=controls->pair_direction || !(held&(MX_RC_L|MX_RC_R)))controls->pair_direction=0;
  for(int i=0;i<3;i++){
    if(!(held&(1<<i)))continue;
    int x=dx,y=dy;
    if(!dx && !dy){ x=i==0?-256:i==1?256:0; y=i==2?384:0; }
    if((both || controls->pair_direction) && i<2)x=(i==0?-1:1)*mx_rb_abs(x);
    mx_result_body_drag(body,MX_RC_LEFT+i,(MxRbPoint){x,y});
  }
}
#endif
