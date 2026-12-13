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

/* Compare snapshot bytes for equality only. The bare ARM9 can compare
   four aligned words with two block loads. A mismatch branches before
   decrementing the block count, so zero means every full block matched.
   Unaligned spans and the final 0..15 bytes use the library. */
static inline int ds_changed(const uint8_t *a,const uint8_t *b,size_t size){
#if MX_DS_BLOCK_COPY && MX_DS_WIDE_COPY && defined(__arm__) && !defined(__thumb__) && defined(ARM9) && defined(MX_BARE_NDS_H)
  unsigned remaining=size>>4;
  if(remaining && !(((uintptr_t)a|(uintptr_t)b)&3u)){
    __asm__ volatile (
        "1: ldmia %[a]!, {r4-r7}\n"
        "   ldmia %[b]!, {r8-r11}\n"
        "   cmp r4, r8\n"
        "   cmpeq r5, r9\n"
        "   cmpeq r6, r10\n"
        "   cmpeq r7, r11\n"
        "   bne 2f\n"
        "   subs %[n], %[n], #1\n"
        "   bne 1b\n"
        "2:"
        : [a] "+&r" (a),[b] "+&r" (b),[n] "+&r" (remaining)
        : : "r4","r5","r6","r7","r8","r9","r10","r11","cc","memory");
    if(remaining)return 1;
    size&=15;
  }

#endif
  return size && memcmp(a,b,size);
}
#endif
