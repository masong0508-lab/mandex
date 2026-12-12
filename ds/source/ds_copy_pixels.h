#ifndef MX_DS_COPY_PIXELS_H
#define MX_DS_COPY_PIXELS_H
#include <stdint.h>
#include <string.h>

/* Non-overlapping RAM buffers only. Giving the ARM compiler a known
   alignment and a small constant size lets it issue grouped loads and
   stores. Keep the library path for odd rows and other compilers. */
#ifndef MX_DS_BLOCK_COPY
#define MX_DS_BLOCK_COPY 1
#endif
static inline void ds_copy_pixels(uint8_t *dst,const uint8_t *src,size_t bytes){
#if MX_DS_BLOCK_COPY && defined(__GNUC__)
  if(!(((uintptr_t)dst|(uintptr_t)src)&3u) && !(bytes&63u)){
    while(bytes){
      __builtin_memcpy(__builtin_assume_aligned(dst,4),
                       __builtin_assume_aligned(src,4),64);
      dst+=64;src+=64;bytes-=64;
    }
    return;
  }
#endif
  memcpy(dst,src,bytes);
}
#endif
