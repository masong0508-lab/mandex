#ifndef GH_SUPPORT_POSE_H
#define GH_SUPPORT_POSE_H
/* Shared silhouette anchors for covered conversational/standing shots.
   Coordinates are relative to the foot midpoint. The two ankle anchors
   remain planted throughout each weight transfer. */
typedef struct {
    int hip_x,hip_y,chest_x,chest_y,head_x,head_y;
    int knee_x[2],knee_y[2],foot_x[2],foot_y[2];
    int shoulder_x[2],shoulder_y[2],elbow_x[2],elbow_y[2],hand_x[2],hand_y[2];
} GhSupportPose;
static inline int gh_support_ease(int start,int end,int t,int duration){
    if(t<=0)return start;
    if(t>=duration)return end;
    int u=t*256/duration;
    int e=u*u*(768-2*u)/65536;
    return start+(end-start)*e/256;
}
static inline int gh_support_wave(int t,int duration,int size){
    int half=duration/2;
    return t<=half?gh_support_ease(0,size,t,half):gh_support_ease(size,0,t-half,duration-half);
}
static inline GhSupportPose gh_support_pose(int tick,int duration,int facing,int gesture){
    int sway=gh_support_wave(tick,duration,3)*facing;
    int bend=gh_support_wave(tick,duration,2);
    int lift=gh_support_wave(tick,duration,gesture);
    GhSupportPose p={0};
    p.hip_x=sway;p.hip_y=-12+bend;
    p.chest_x=sway+facing*bend;p.chest_y=p.hip_y-11;
    p.head_x=p.chest_x+facing*(bend/2);p.head_y=p.chest_y-9;
    for(int i=0;i<2;++i){
        int side=i?1:-1;
        p.foot_x[i]=side*6;p.foot_y[i]=-2;
        p.knee_x[i]=(p.hip_x+side*4+p.foot_x[i])/2+facing*bend;
        p.knee_y[i]=(p.hip_y+p.foot_y[i])/2;
        p.shoulder_x[i]=p.chest_x+side*6;p.shoulder_y[i]=p.chest_y+1;
        int near=side==facing;
        p.elbow_x[i]=p.shoulder_x[i]+side*(2+(near?lift/3:0));
        p.elbow_y[i]=p.shoulder_y[i]+6-(near?lift/2:0);
        p.hand_x[i]=p.elbow_x[i]+side*(near?1+lift/3:-2);
        p.hand_y[i]=p.elbow_y[i]+5-(near?lift:0);
    }
    return p;
}
/* A normal lateral balance step for the covered standing conversation.
   Shift onto the planted foot before the other foot moves. The step
   widens the stance, settles, then returns to the original pose.
   The foot trajectory is independent of camera and ambient time. */
static inline GhSupportPose gh_support_step_pose(int tick,int duration,int facing,int gesture){
    GhSupportPose p=gh_support_pose(tick,duration,facing,gesture);
    /* A linear normalized clock drives individually eased foot phases. */
    int phase=tick<=0?0:tick>=duration?120:tick*120/duration;
    int outer=facing>0?0:1,side=outer?1:-1;
    int out=gh_support_ease(0,5,phase-12,24)-gh_support_ease(0,5,phase-84,24);
    int lift=gh_support_wave(phase<12?0:phase>36?24:phase-12,24,2)+
             gh_support_wave(phase<84?0:phase>108?24:phase-84,24,2);
    int transfer=gh_support_ease(0,2,phase,12)-gh_support_ease(0,2,phase-36,18)
                +gh_support_ease(0,2,phase-72,12)-gh_support_ease(0,2,phase-108,12);
    int bend=out>=3?1:0;
    int lean=-side*transfer;
    p.hip_x+=lean;p.chest_x+=lean;p.head_x+=lean;
    p.hip_y+=bend;p.chest_y+=bend;p.head_y+=bend;
    p.foot_x[outer]+=side*out;p.foot_y[outer]-=lift;
    for(int i=0;i<2;++i){
        int sign=i?1:-1;
        p.knee_x[i]=(p.hip_x+sign*4+p.foot_x[i])/2+facing*(p.hip_y+12);
        p.knee_y[i]=(p.hip_y+p.foot_y[i])/2;
        p.shoulder_x[i]+=lean;p.elbow_x[i]+=lean;p.hand_x[i]+=lean;
        p.shoulder_y[i]+=bend;p.elbow_y[i]+=bend;p.hand_y[i]+=bend;
    }
    return p;
}
#endif
