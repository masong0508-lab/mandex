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
#ifndef MX_DS_WIDE_COPY
#define MX_DS_WIDE_COPY 1
#endif
static inline void ds_copy_pixels(uint8_t *dst,const uint8_t *src,size_t bytes){
#if MX_DS_BLOCK_COPY && defined(__GNUC__)
  if(!(((uintptr_t)dst|(uintptr_t)src)&3u) && !(bytes&63u)){
#if MX_DS_WIDE_COPY && defined(__arm__) && !defined(__thumb__) && defined(ARM9) && defined(MX_BARE_NDS_H)
    /* The bare ARM9 build uses -fomit-frame-pointer. Copy two groups
       of eight words per iteration. Never run a subtract loop at zero. */
    if(!bytes)return;
    __asm__ volatile (
      "1: ldmia %[s]!, {r4-r11}\n"
      "   stmia %[d]!, {r4-r11}\n"
      "   ldmia %[s]!, {r4-r11}\n"
      "   stmia %[d]!, {r4-r11}\n"
      "   subs %[n], %[n], #64\n"
      "   bne 1b"
      : [s] "+&r" (src), [d] "+&r" (dst), [n] "+&r" (bytes)
      : : "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "cc", "memory");
#else
    while(bytes){
      __builtin_memcpy(__builtin_assume_aligned(dst,4),
                       __builtin_assume_aligned(src,4),64);
      dst+=64;src+=64;bytes-=64;
    }
#endif
    return;
  }
#endif
  memcpy(dst,src,bytes);
}
#endif
