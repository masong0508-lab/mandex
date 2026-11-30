/* Result clips use the existing sprite IDs on all native ports.
   Include after the frontend has loaded its atlas frame names. */
#ifndef MX_RESULT_FRAMES_H
#define MX_RESULT_FRAMES_H
#include "mx_result_controls.h"

static inline int mx_result_frame_id(MxResultPose pose){
  static const uint8_t frames[]={
    [MX_RP_IDLE]=MSF_IDLE_A, [MX_RP_BRACE]=MSF_IDLE_B,
    [MX_RP_SALUTE]=MSF_BK_B, [MX_RP_CHEER]=MSF_FLEX_B,
    [MX_RP_POINT_L]=MSF_POSE_A, [MX_RP_POINT_R]=MSF_POSE_B,
    [MX_RP_SAD]=MSF_SAD, [MX_RP_BACK]=MSF_BACK_C,
    [MX_RP_DANCE_A]=MSF_DANCE_A, [MX_RP_DANCE_B]=MSF_DANCE_B,
    [MX_RP_REST]=MSF_FLEX_A
  };
  if(pose.frame==MX_RP_SPIN_IN)return MSF_SPIN_0+pose.step;
  if(pose.frame==MX_RP_SPIN_OUT)return MSF_SPIN_R1+pose.step-1;
  return frames[pose.frame];
}
#endif
