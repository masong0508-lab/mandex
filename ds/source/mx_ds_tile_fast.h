#ifndef MX_DS_TILE_FAST_H
#define MX_DS_TILE_FAST_H
#include <stdint.h>
#include <string.h>
#ifndef MX_DS_PACKED_TILES
#define MX_DS_PACKED_TILES 0 /* host A/B: median -0.9% gain, 4/60 faster; retain opt-in for native measurement */
#endif
/* Full visible opaque tiles only. Both pointers must be aligned before
   using word/halfword copies; odd camera offsets keep the byte path.
   memcpy avoids strict-aliasing violations and preserves byte order. */
static inline void mx_ds_copy4(uint8_t *d,const uint8_t *t){
#if MX_DS_PACKED_TILES
  if(!(((uintptr_t)d|(uintptr_t)t)&3u)){
    __builtin_memcpy(__builtin_assume_aligned(d,4),__builtin_assume_aligned(t,4),4);
    __builtin_memcpy(__builtin_assume_aligned(d+256,4),__builtin_assume_aligned(t+4,4),4);
    __builtin_memcpy(__builtin_assume_aligned(d+512,4),__builtin_assume_aligned(t+8,4),4);
    __builtin_memcpy(__builtin_assume_aligned(d+768,4),__builtin_assume_aligned(t+12,4),4);
    return;
  }
#endif
  d[0]=t[0];d[1]=t[1];d[2]=t[2];d[3]=t[3];d+=256;t+=4;
  d[0]=t[0];d[1]=t[1];d[2]=t[2];d[3]=t[3];d+=256;t+=4;
  d[0]=t[0];d[1]=t[1];d[2]=t[2];d[3]=t[3];d+=256;t+=4;
  d[0]=t[0];d[1]=t[1];d[2]=t[2];d[3]=t[3];
}
static inline void mx_ds_copy2(uint8_t *d,const uint8_t *t){
#if MX_DS_PACKED_TILES
  if(!(((uintptr_t)d|(uintptr_t)t)&1u)){
    __builtin_memcpy(__builtin_assume_aligned(d,2),__builtin_assume_aligned(t,2),2);
    __builtin_memcpy(__builtin_assume_aligned(d+256,2),__builtin_assume_aligned(t+2,2),2);
    return;
  }
#endif
  d[0]=t[0];d[1]=t[1];d[256]=t[2];d[257]=t[3];
}
static inline int mx_ds_paper_nonzero4(const uint8_t *p){
    uint32_t q;memcpy(&q,p,4);
    return !((q-0x01010101u)&~q&0x80808080u);
}
/* Caller guarantees four cells and both side and vertical neighbors. */
static inline int mx_ds_rip_intact4(const uint8_t *p,int stride){
    return p[-1]&&p[4]&&mx_ds_paper_nonzero4(p)&&
        mx_ds_paper_nonzero4(p-stride)&&mx_ds_paper_nonzero4(p+stride);
}

/* Intersect the existing tile-row range with the unobscured screen
   band. All world row indices are nonnegative; division truncation
   for negative camera coordinates can only retain extra candidates. */
static inline void mx_ds_clip_rows(int cy,int ppc,int lo,int hi,int *first,int *end){
  if(lo==0&&hi==192)return;
  int a=(cy+lo)/ppc,b=(cy+hi+ppc-1)/ppc;
  if(*first<a)*first=a;
  if(*end>b)*end=b;
}
#endif
