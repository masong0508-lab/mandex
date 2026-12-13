/* Render the Dreamcast sling camera in one WebGL draw. All positions
   stay in model units until the vertex shader places the figure. */
#include "sling_hands.h"
#include <stdint.h>
typedef struct { SlingPoint point; uint32_t color; } Vertex;
static Vertex vertices[6*384];
static int count;
static SlingPose pose;

static inline void sling_quad(SlingPoint a,SlingPoint b,SlingPoint c,SlingPoint d,unsigned rgb){
    if(count+6>(int)(sizeof vertices/sizeof *vertices))return;
    vertices[count++]=(Vertex){a,rgb};vertices[count++]=(Vertex){b,rgb};
    vertices[count++]=(Vertex){c,rgb};vertices[count++]=(Vertex){b,rgb};
    vertices[count++]=(Vertex){d,rgb};vertices[count++]=(Vertex){c,rgb};
}
void gh_sling_reset(void){pose=(SlingPose){0};}
void gh_sling_step(float dt,float vx,float vy,float vz,float sy,float cy,float g,
                   int airborne,int charging,int flying,int diving,float valve){
    sling_step(&pose,dt,vx,vy,vz,sy,cy,g,airborne,charging,flying,diving,valve);
}
float gh_sling_pose(int index){
    switch(index){
    case 0:return pose.show;
    case 1:return pose.belly.x;
    case 2:return pose.hip.x;
    default:return pose.sway.x;
    }
}
Vertex *gh_sling_vertices(void){return vertices;}
int gh_sling_draw(float charge,int diving,unsigned cuff,int reduced){
    count=0;
    sling_model(&pose,charge,diving,cuff,reduced);
    return count;
}
int gh_hands_draw(float reach,unsigned cuff,int reduced,float aspect){
    count=0;
    sling_hands(&pose,reach,cuff,reduced,aspect);
    return count;
}
