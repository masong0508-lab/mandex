/* Presentation controls for the fixed native result poses. Platform input
   supplies fresh button edges so a rejected grab cannot steal ownership
   later when a stylus lifts, a pose turns, or a different screen closes. */
#ifndef MX_RESULT_CONTROLS_H
#define MX_RESULT_CONTROLS_H
#include "mx_result_body.h"

enum { MX_RC_STYLUS=1, MX_RC_LEFT, MX_RC_RIGHT, MX_RC_BELLY };
enum { MX_RC_L=1, MX_RC_R=2, MX_RC_A=4 };
enum { MX_RC_NO_ACTION=-1, MX_RC_TURN, MX_RC_CONTINUE, MX_RC_MENU };
typedef struct { int x,y,w,h; } MxResultRect;

/* Both handheld panels use the same fractions of their 256/320 px width.
   Hit testing uses the same rounded rectangle as visible button borders. */
static inline MxResultRect mx_result_button(int action,int width){
  int x=4+84*action;
  return (MxResultRect){x*width/256,170*width/256,80*width/256,20*width/256};
}
static inline int mx_result_button_at(int x,int y,int width){
  for(int i=MX_RC_TURN;i<=MX_RC_MENU;i++){
    MxResultRect r=mx_result_button(i,width);
    if(x>=r.x && x<r.x+r.w && y>=r.y && y<r.y+r.h)return i;
  }
  return MX_RC_NO_ACTION;
}
static inline const char *mx_result_button_label(int action,int won){
  return action==MX_RC_TURN?"TURN":action==MX_RC_MENU?"MENU":won?"CONTINUE":"RETRY";
}

typedef struct {
  MxResultBody body;
  int8_t pair_direction;
} MxResultControls;

static inline void mx_result_controls_reset(MxResultControls *controls){
  mx_result_body_reset(&controls->body);
  controls->pair_direction=0;
}
static inline void mx_result_controls_turn(MxResultControls *controls){
  mx_result_body_turn(&controls->body);
  controls->pair_direction=0;
}
static inline void mx_result_pad(MxResultControls *controls,int down,int held,int dx,int dy){
  MxResultBody *body=&controls->body;
  const MxRbPoint zero={0,0};
  for(int i=0;i<3;i++){
    int owner=MX_RC_LEFT+i, bit=1<<i;
    MxRbRegion region=i==2?MX_RB_BELLY:(MxRbRegion)((body->rear?MX_RB_CHEEK_L:MX_RB_PIT_L)+i);
    if(!(held&bit)){
      if(body->region[region].owner==owner)mx_result_body_release(body,owner);
    }else if(down&bit){
      int captured=mx_result_body_begin(body,region,owner,zero);
      if(captured && bit!=MX_RC_A)controls->pair_direction=0;
    }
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
