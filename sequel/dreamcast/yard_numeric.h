#ifndef GH_YARD_NUMERIC_H
#define GH_YARD_NUMERIC_H
#include <float.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

/* These conversions preserve the original binary32 arithmetic. Callers
   keep their preceding additions/divisions in the same order. The usual
   fractional scales are constants in 0..16; larger scales use ldexpf. */
static inline int yard_trunc_scaled(float value,unsigned fraction){
    if(fraction>16)return (int)ldexpf(value,(int)fraction);
#if defined(GH_HANDHELD_DS) && FLT_RADIX == 2 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128
    uint32_t bits;memcpy(&bits,&value,sizeof bits);
    /* The fast result has magnitude strictly below 2^31. This also keeps
       all shifts and signed negation defined. Preserve the old expression
       for larger/nonfinite inputs, including the valid negative endpoint. */
    if((bits&UINT32_C(0x7fffffff))<((158u-fraction)<<23)){
        int shift=(int)((bits>>23)&255u)-150+(int)fraction;
        if(shift< -23)return 0;
        uint32_t magnitude=(bits&UINT32_C(0x7fffff))|UINT32_C(0x800000);
        magnitude=shift<0?magnitude>>-shift:magnitude<<shift;
        return bits>>31?-(int)magnitude:(int)magnitude;
    }
#endif
    return (int)(value*(float)(1u<<fraction));
}
static inline int yard_floor_int(float value){
#if defined(GH_HANDHELD_DS) && FLT_RADIX == 2 && FLT_MANT_DIG == 24 && FLT_MAX_EXP == 128
    uint32_t bits;memcpy(&bits,&value,sizeof bits);
    uint32_t absolute=bits&UINT32_C(0x7fffffff);
    if(absolute<UINT32_C(0x4f000000)){
        if(absolute<UINT32_C(0x3f800000))return (bits>>31)&&absolute?-1:0;
        uint32_t magnitude=(bits&UINT32_C(0x7fffff))|UINT32_C(0x800000);
        int shift=(int)((bits>>23)&255u)-150;
        if(shift<0){
            uint32_t remainder=magnitude&((UINT32_C(1)<<-shift)-1);
            magnitude>>=-shift;if((bits>>31)&&remainder)magnitude++;
        }else magnitude<<=shift;
        return bits>>31?-(int)magnitude:(int)magnitude;
    }
#endif
    return (int)floorf(value);
}
#endif
