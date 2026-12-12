#ifndef MX_CONTACT_GEOMETRY_H
#define MX_CONTACT_GEOMETRY_H
#include <stdint.h>
/* For 20.12 positions, fraction = pos - floor(pos)*4096 is in [0,4095].
   A candidate is at most one cell from floor(pos). The nearest-point
   delta is therefore exact without an additional coordinate clamp. */
static inline int32_t mx_contact_axis_delta(int32_t fraction,int step){
    return step<0?fraction:step>0?fraction-4096:0;
}
#endif
