#ifndef MX_DC_CONTROLS_H
#define MX_DC_CONTROLS_H

#include <math.h>
#include "dc_axis.h"

typedef struct {
  float x,y;
  int steady,trim_x,trim_y;
  unsigned repeat;
} DcAim;
enum { DC_LINEAR, DC_FINE, DC_QUICK, DC_FEEL_COUNT };

/* Normalize the circular gate once. Component dead zones erase shallow
   shots. Reserve the outer seven counts for pads with limited travel. */
static inline void dc_pull(DcAim *aim,int x,int y,int feel){
  int sq=x*x+y*y;
  if(sq<=16*16){aim->x=aim->y=0;return;}
  float r=sqrtf((float)sq);
  /* Keep full travel and direction identical across response curves.
     At half travel the three pulls are 50%, 37.5% and 62.5%. */
  float u=r>=120 ? 1.0f : (r-16.0f)/104.0f;
  float offset=0.5f*u*(1.0f-u);
  float scale=(feel==DC_FINE ? u-offset : feel==DC_QUICK ? u+offset : u)/r;
  aim->x=x*scale;
  aim->y=y*scale;
}

/* A fresh R press captures this poll's pull. Tapping the pad gives
   a 1/64 step even between simulation ticks. Repeat on simulation time. */
static inline void dc_aim_poll(DcAim *aim,int x,int y,int feel,int capture,int hold,
                               int dx,int dy,unsigned ticks){
  if(!hold || !aim->steady){
    *aim=(DcAim){0};
    dc_pull(aim,x,y,feel);
    aim->steady=hold && capture;
  }
  if(!aim->steady)return;
  if(!dx && !dy){
    aim->trim_x=aim->trim_y=0;
    aim->repeat=0;
    return;
  }
  if(dx!=aim->trim_x || dy!=aim->trim_y){
    aim->trim_x=dx;aim->trim_y=dy;
    aim->repeat=15;
  }else if(ticks<aim->repeat){
    aim->repeat-=ticks;
    return;
  }else{
    /* Repeat every four ticks, the maximum batch from mx_clock_steps. */
    aim->repeat=4-(ticks-aim->repeat);
  }
  aim->x+=dx*(1.0f/64);
  aim->y+=dy*(1.0f/64);
  float sq=aim->x*aim->x+aim->y*aim->y;
  if(sq>1.0f){
    float scale=1.0f/sqrtf(sq);
    aim->x*=scale;aim->y*=scale;
  }
}

static inline int dc_trigger(int pressure,int was_down){
  return pressure>(was_down?96:128);
}
#endif
