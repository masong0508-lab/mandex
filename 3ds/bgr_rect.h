#ifndef MX_N3DS_BGR_RECT_H
#define MX_N3DS_BGR_RECT_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#ifndef MX_N3DS_RECT_COPY
#define MX_N3DS_RECT_COPY 1
#endif
/* Already clipped: the BGR8 LCD stores columns bottom-to-top.
   Identical disjoint column spans need only one color expansion. */
static inline void mx_n3ds_rect_fill(uint8_t *fb,int sh,int x0,int y0,int x1,int y1,uint32_t c){
    const size_t pitch=(size_t)sh*3, bytes=(size_t)(y1-y0)*3;
    uint8_t *first=fb+(size_t)x0*pitch+(size_t)(sh-y1)*3;
    const uint8_t b=(uint8_t)c,g=(uint8_t)(c>>8),r=(uint8_t)(c>>16);
#if MX_N3DS_RECT_COPY
    if(y1-y0>=8 && x1-x0>=4){
        for(size_t j=0;j<bytes;j+=3){first[j]=b;first[j+1]=g;first[j+2]=r;}
        for(int i=1;i<x1-x0;i++)memcpy(first+(size_t)i*pitch,first,bytes);
        return;
    }
#endif
    for(int i=0;i<x1-x0;i++){
        uint8_t *p=first+(size_t)i*pitch;
        for(size_t j=0;j<bytes;j+=3){p[j]=b;p[j+1]=g;p[j+2]=r;}
    }
}
#endif
