#ifndef GH_DC_PIXELS_H
#define GH_DC_PIXELS_H
#include <stdint.h>
#include <stddef.h>
#include <string.h>
/* Both 16-bit lanes use exactly the scalar channel exchange. The
   repeated masks are endian independent and never cross pixel lanes. */
static inline uint32_t gh_dc_pair(uint32_t v){
    return 0x80008000u | ((v&0x001f001fu)<<10) |
        (v&0x03e003e0u) | ((v>>10)&0x001f001fu);
}
static inline void gh_dc_pixels(uint16_t *dst,const uint16_t *src,size_t count){
    size_t i=0;
    for(;i+1<count;i+=2){
        uint32_t v;memcpy(&v,src+i,sizeof v);v=gh_dc_pair(v);
        memcpy(dst+i,&v,sizeof v);
    }
    if(i<count){
        unsigned v=src[i];
        dst[i]=(uint16_t)(0x8000u|((v&31u)<<10)|(v&0x03e0u)|((v>>10)&31u));
    }
}
#endif
