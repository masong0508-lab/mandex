#ifndef MX_DC_AXIS_H
#define MX_DC_AXIS_H

/* The original games activate beyond 40. Once moving, ignore small
   excursions around the boundary, but allow reversal in a single poll. */
static inline int dc_axis(int value,int previous,int engage,int release){
  if(value>engage)return 1;
  if(value< -engage)return -1;
  if(previous>0 && value>release)return 1;
  if(previous<0 && value< -release)return -1;
  return 0;
}

/* A digital command owns its axis. Clear the analog latch so releasing
   the pad cannot revive a small tilt in the opposite direction. */
static inline int dc_horizontal(int x,int left,int right,int *previous){
  if(left || right){
    *previous=0;
    return !!right-!!left;
  }
  *previous=dc_axis(x,*previous,40,28);
  return *previous;
}
#endif
