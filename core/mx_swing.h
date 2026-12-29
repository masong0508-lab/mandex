#ifndef MX_SWING_H
#define MX_SWING_H
#include "mx.h"

/* Short trailing strokes make an upper floor's swing readable even on
   the overview screen. Select opposing extremities using <=16 samples,
   never a full slab walk. The velocity of a point on a rotating body is
   v + omega cross r. No per-frame history, random input or allocations. */
typedef struct { real x,y,tx,ty; } MxSwing;
static inline int mx_swing_trails(const MxChunk *ch,MxSwing trails[2]){
  if(ch->rest||ch->count<5||ch->rad<RI(3)||rabs(ch->w)<R(.35))return 0;
  const int stride=(ch->count+15)>>4;
  real far[2]={RI(2),RI(2)};
  const MxCell *tips[2]={0,0};
  for(int k=0;k<ch->count;k+=stride){
    const MxCell *a=&ch->cells[k];
    if(a->dead||a->fuse)continue;
    const int side=a->lx+a->ly<0;
    const real r2=rmul(a->lx,a->lx)+rmul(a->ly,a->ly);
    if(r2>far[side]){far[side]=r2;tips[side]=a;}
  }
  int n=0;
  for(int s=0;s<2;s++)if(tips[s]){
    const MxCell *a=tips[s];
    const real vx=ch->vx-rmul(ch->w,a->wy-ch->y);
    const real vy=ch->vy+rmul(ch->w,a->wx-ch->x);
    if(rabs(vx)+rabs(vy)<RI(14))continue;
    const real dx=rclamp(rmul(vx,R(.0625)),-RI(3),RI(3));
    const real dy=rclamp(rmul(vy,R(.0625)),-RI(3),RI(3));
    trails[n++]=(MxSwing){a->wx,a->wy,a->wx-dx,a->wy-dy};
  }
  return n;
}
#endif
