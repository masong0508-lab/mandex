/* Compare the real DS predecode cull with the published wide projection.
   Count calls into the existing single-point path so a correct but twice-
   projected point cannot silently restore the measured ARM9 work. */
#include <assert.h>
#include <float.h>
#include <stdio.h>
#define ARM9 1
#define GH_HANDHELD_DS 1
#include "yard_render.c"

static unsigned cases,point_calls,rejected;
void __attribute__((no_instrument_function)) __cyg_profile_func_enter(void *fn,void *caller){
    (void)caller;if(fn==(void *)visible_fixed)point_calls++;
}
void __attribute__((no_instrument_function)) __cyg_profile_func_exit(void *fn,void *caller){
    (void)fn;(void)caller;
}
/* Frozen from599e73a before the point shortcut. Keep the full interval
   arithmetic, coefficient checks and comparison order independent. */
static int published_range(const YardFurnitureRange *q){
    if(!isfinite(render.eye.x)||!isfinite(render.eye.y)||!isfinite(render.eye.z)||
       fabsf(render.eye.x)>=65536||fabsf(render.eye.y)>=65536||fabsf(render.eye.z)>=65536)return 1;
    int lo[3],hi[3],radius=q->radius,bound=2*105*128+radius;
    for(int a=0;a<3;a++){
        lo[a]=q->lo[a]-render.eye_fixed[a];hi[a]=q->hi[a]-render.eye_fixed[a];
        if(lo[a]>bound||hi[a]< -bound)return 0;
        if(lo[a]< -bound)lo[a]=-bound;
        if(hi[a]>bound)hi[a]=bound;
    }
    int64_t low[3]={0},high[3]={0};
    for(int a=0;a<3;a++){
        for(int j=0;j<3;j++){
            int coefficient=render.view_fixed[j][a];if(coefficient< -4096||coefficient>4096)return 1;
            low[a]+=(int64_t)coefficient*(coefficient<0?hi[j]:lo[j]);
            high[a]+=(int64_t)coefficient*(coefficient<0?lo[j]:hi[j]);
        }
        low[a]>>=12;high[a]>>=12;
    }
    if(high[2]+radius<=23||low[2]-radius>=105*128)return 0;
    if(low[0]-radius>=(high[2]*2498>>12)||-high[0]-radius>=(high[2]*2498>>12)||
       low[1]-radius>=(high[2]*1873>>12)||-high[1]-radius>=(high[2]*1873>>12))return 0;
    return 1;
}
static void compare(YardFurnitureRange q){
    int expected=published_range(&q),actual=furnishing_range_visible(&q);
    if(actual!=expected){
        fprintf(stderr,"POINT_RANGE_MISMATCH case%u radius%d expected%d actual%d\n",cases,q.radius,expected,actual);
        for(int a=0;a<3;a++)fprintf(stderr,"axis%d lo%d hi%d eye%d\n",a,q.lo[a],q.hi[a],render.eye_fixed[a]);
        assert(actual==expected);
    }
    cases++;rejected+=!actual;
}
static void basis(float yaw,float pitch){
    render.sy=sinf(yaw);render.cy=cosf(yaw);render.sp=sinf(pitch);render.cp=cosf(pitch);view_basis();
    for(int a=0;a<3;a++){
        render.view_fixed[a][0]=fixed(render.view[a].x,12);
        render.view_fixed[a][1]=fixed(render.view[a].y,12);
        render.view_fixed[a][2]=fixed(render.view[a].z,12);
    }
}
static YardFurnitureRange point(int x,int y,int z,int radius){
    YardFurnitureRange q={.lo={x,y,z},.hi={x,y,z},.radius=radius};return q;
}
static uint32_t seed=0xa37e19b5u;
static uint32_t next(void){seed=seed*1664525u+1013904223u;return seed;}
static int span(unsigned n){return (int)(next()%(2*n+1))-(int)n;}
int main(void){
    /* Literal near/far and side-plane edges in the identity camera. */
    basis(0,0);
    const int radii[]={0,1,23,128,4096,147881,147882,147883,1000000};
    for(unsigned r=0;r<sizeof radii/sizeof *radii;r++){
        int radius=radii[r],bound=2*105*128+radius;
        int zs[]={23-radius,23+radius,1280,105*128-radius,105*128+radius};
        for(unsigned iz=0;iz<sizeof zs/sizeof *zs;iz++)for(int dz=-1;dz<=1;dz++){
            int z=zs[iz]+dz;
            int sides[]={(int)(((int64_t)z*2498)>>12)+radius,(int)(((int64_t)z*1873)>>12)+radius};
            for(int side=-1;side<=1;side+=2)for(int edge=-1;edge<=1;edge++){
                compare(point(side*(sides[0]+edge),0,z,radius));
                compare(point(0,side*(sides[1]+edge),z,radius));
            }
        }
        for(int sign=-1;sign<=1;sign+=2)for(int edge=-1;edge<=1;edge++){
            compare(point(sign*(bound+edge),0,0,radius));
            compare(point(0,sign*(bound+edge),0,radius));
            compare(point(0,0,sign*(bound+edge),radius));
        }
    }
    /* The32-bit proof boundary and maximum coefficient sums. Larger
       radii deliberately retain the published64-bit interval arithmetic. */
    for(int a=0;a<3;a++)for(int j=0;j<3;j++)render.view_fixed[j][a]=4096;
    int maximum=(int)(INT_MAX/(3u*4096u));
    for(int edge=-1;edge<=1;edge++)for(int sign=-1;sign<=1;sign+=2){
        int b=maximum+edge;compare(point(sign*b,sign*b,sign*b,b-2*105*128));
    }
    for(unsigned i=0;i<300000;i++){
        int eye[3];for(int a=0;a<3;a++){eye[a]=span(8000000);render.eye_fixed[a]=eye[a];}
        render.eye=(Vec){eye[0]/128.f,eye[1]/128.f,eye[2]/128.f};
        basis(span(31416)/10000.f,span(15500)/10000.f);
        if(i%8==0)for(int a=0;a<3;a++)for(int j=0;j<3;j++)render.view_fixed[j][a]=span(4096);
        int radius=i%17==0?1000000:i%16==0?maximum-2*105*128+(int)(i%5)-2:(int)(next()%4097);
        YardFurnitureRange q={.radius=radius};
        for(int a=0;a<3;a++){
            q.lo[a]=q.hi[a]=eye[a]+span(i%3?300000:23000);
            if(i&1){q.lo[a]-=(int)(next()%1025);q.hi[a]+=(int)(next()%1025);}
        }
        compare(q);
    }
    render.eye=(Vec){0};memset(render.eye_fixed,0,sizeof render.eye_fixed);basis(0,0);
    /* Invalid matrices must remain conservative; the ordinary point
       helper alone assumes normalized coefficients and cannot validate it. */
    const int invalid[]={-4097,4097,INT_MIN,INT_MAX};
    for(int a=0;a<3;a++)for(int j=0;j<3;j++)for(unsigned k=0;k<sizeof invalid/sizeof *invalid;k++){
        basis(0,0);render.view_fixed[j][a]=invalid[k];unsigned before=point_calls;
        compare(point(0,0,1280,128));assert(point_calls==before);
        compare(point(8388607,0,0,128));assert(point_calls==before);
    }
    basis(0,0);
    const float invalid_eye[]={NAN,INFINITY,-INFINITY,65536,-65536,FLT_MAX,-FLT_MAX};
    for(unsigned i=0;i<sizeof invalid_eye/sizeof *invalid_eye;i++)for(int a=0;a<3;a++){
        render.eye=(Vec){0};
        if(a==0)render.eye.x=invalid_eye[i];else if(a==1)render.eye.y=invalid_eye[i];else render.eye.z=invalid_eye[i];
        unsigned before=point_calls;compare(point(0,0,1280,128));assert(point_calls==before);
    }
    if(!point_calls)fprintf(stderr,"FURNITURE_POINT_PROJECTION_MISSING: all%u exact checks passed but no single-point projection was used\n",cases);
    assert(point_calls>10000);
    printf("FURNITURE_POINT_RANGE_PASS cases%u exact rejection equality,culls%u,single point projections%u,wide/interval/invalid fallback preserved\n",cases,rejected,point_calls);
    return 0;
}
