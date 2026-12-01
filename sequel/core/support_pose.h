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
#endif
