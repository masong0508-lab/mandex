#ifndef GH_DS_CACHE_H
#define GH_DS_CACHE_H

#include <stddef.h>

/* Set to zero for an instruction-cache-only hardware comparison. */
#ifndef GH_DS_DCACHE
#define GH_DS_DCACHE 1
#endif

#if defined(__arm__) && defined(ARM9)

/* Call once, at the beginning of ARM9 main, before game or device setup.
   This is specific to sequel/ds/arm9.ld and the original bare ARM7 image.
   It preserves the loader's TCM, vector, endian and interrupt settings. */
void gh_ds_cache_init(void);

/* Publish CPU-written ordinary ARM9 RAM to a hardware reader (or debugger).
   The shared ARM7 area, all RAM mirrors and device memory stay uncached.
   This does not invalidate CPU data or make incoming DMA coherent. */
void gh_ds_cache_clean_range(const void *address, size_t bytes);

#else

/* The handheld adapter is also compiled in the host regression suite. */
static inline void gh_ds_cache_init(void) {}
static inline void gh_ds_cache_clean_range(const void *address, size_t bytes) {
    (void)address;
    (void)bytes;
}

#endif

#endif
