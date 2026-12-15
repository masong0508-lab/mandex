#ifndef GH_YARD_FURNITURE_VIEW_H
#define GH_YARD_FURNITURE_VIEW_H
#include "yard.h"
#include <float.h>

/* Query-local, outward Q7 centre intervals and a summed half-extent bound.
   A negative slot encloses every attached/deferred part of one owner.
   Zero means uncertain: callers must retain the original visual accessor. */
typedef struct { int lo[3],hi[3],radius; } YardFurnitureRange;
int yard_furniture_render_range(const Yard *y,int bay,int slot,YardFurnitureRange *out);

/* Q7 endpoints here are exactly binary32. Expand each camera operation
   to its neighbouring float, including its rounding error; this remains
   outward if a target contracts multiply/add. No scene-dependent epsilon. */
typedef struct { float lo,hi; } YardViewInterval;
static inline float yard_view_outward(float value,int upper){
#if FLT_RADIX == 2 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128
    union {float f;uint32_t u;} bits={value};uint32_t magnitude=bits.u&UINT32_C(0x7fffffff);
    if(magnitude>=UINT32_C(0x7f800000))return value;
    if(!magnitude)bits.u=upper?1:UINT32_C(0x80000001);
    else if((bits.u>>31)==(unsigned)upper)bits.u--;else bits.u++;
    return bits.f;
#else
    (void)value;return upper?INFINITY:-INFINITY;
#endif
}
static inline YardViewInterval yard_view_scale(YardViewInterval a,float k){
    return k<0?(YardViewInterval){yard_view_outward(a.hi*k,0),yard_view_outward(a.lo*k,1)}:
        (YardViewInterval){yard_view_outward(a.lo*k,0),yard_view_outward(a.hi*k,1)};
}
static inline YardViewInterval yard_view_add(YardViewInterval a,YardViewInterval b){
    return (YardViewInterval){yard_view_outward(a.lo+b.lo,0),yard_view_outward(a.hi+b.hi,1)};
}
static inline YardViewInterval yard_view_sub(YardViewInterval a,YardViewInterval b){
    return (YardViewInterval){yard_view_outward(a.lo-b.hi,0),yard_view_outward(a.hi-b.lo,1)};
}
static inline float yard_view_nearest(YardViewInterval a){return a.lo>0?a.lo:a.hi<0?-a.hi:0;}
static inline int yard_furniture_view_range(const YardFurnitureRange *q,Vec eye,
    float sy,float cy,float sp,float cp,YardViewInterval d[3],YardViewInterval v[3]){
    if(!isfinite(eye.x)||!isfinite(eye.y)||!isfinite(eye.z)||
       !isfinite(sy)||!isfinite(cy)||!isfinite(sp)||!isfinite(cp))return 0;
    float e[]={eye.x,eye.y,eye.z};
    for(int a=0;a<3;a++)d[a]=(YardViewInterval){yard_view_outward(q->lo[a]/128.f-e[a],0),yard_view_outward(q->hi[a]/128.f-e[a],1)};
    YardViewInterval z=yard_view_add(yard_view_scale(d[0],sy),yard_view_scale(d[2],cy));
    v[0]=yard_view_sub(yard_view_scale(d[0],cy),yard_view_scale(d[2],sy));
    v[1]=yard_view_sub(yard_view_scale(d[1],cp),yard_view_scale(z,sp));
    v[2]=yard_view_add(yard_view_scale(d[1],sp),yard_view_scale(z,cp));
    for(int a=0;a<3;a++)if(!isfinite(d[a].lo)||!isfinite(d[a].hi)||
        !isfinite(v[a].lo)||!isfinite(v[a].hi))return 0;
    return 1;
}
#endif
