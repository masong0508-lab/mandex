#include "cache.h"

#if defined(__arm__) && defined(ARM9)

#include <stdint.h>
#include <string.h>

/* The NTR image has 4 MiB main RAM. The top 512 KiB belongs to ARM7 and
   includes the physical 0x023ff000 alias of its 0x027ff000 mailbox. Only
   the canonical ARM9-owned address range is cacheable; MMIO, graphics
   memory, BIOS, TCM and every other address use the uncached fallback.

   ARM946E-S TRM DDI 0201D, sections 2.3.5-2.3.10 and 4.2:
   https://documentation-service.arm.com/static/5e8e3ee588295d1e18d3aa82
   Regions overlap in priority order, with region 7 taking precedence.
     0: 0x00000000, 4 GiB, full access, uncached and unbuffered
     1: 0x02000000, 4 MiB, full access, I/D cache and write buffer
     7: 0x02380000, 512 KiB, full access, uncached and unbuffered
   Other regions are disabled. No CP15 TCM or cache-lockdown register is
   changed. The permissive fallback retains the bare runtime's access to
   hardware and BIOS while enabling the MPU required by both caches. */
#define GH_DS_RAM_BEGIN ((uintptr_t)0x02000000u)
#define GH_DS_RAM_END   ((uintptr_t)0x02380000u)
#define GH_DS_CACHE_LINE 32u
#define GH_DS_DCACHE_BYTES 4096u

/* No stack access is permitted while cache attributes change. A loader
   may already have enabled caching, so first clean and invalidate its
   data cache, including any dirty caller stack lines. Cache size comes
   from CP15; ARM946E-S has four ways and 32-byte lines. The entire routine
   uses caller-clobbered registers, preserves LR, and restores CPSR's
   original mode and interrupt masks after the transition. */
__attribute__((naked, noinline)) void gh_ds_cache_init(void) {
    __asm__ volatile(
        "mrs r12, cpsr\n"
        "orr r0, r12, #0xc0\n"
        "msr cpsr_c, r0\n"
        "mrc p15, 0, r3, c1, c0, 0\n"
        "tst r3, #4\n"
        "beq 3f\n"
        /* Each way contains 128 << size_field bytes (1 KiB on DS). */
        "mrc p15, 0, r2, c0, c0, 1\n"
        "mov r2, r2, lsr #18\n"
        "and r2, r2, #15\n"
        "cmp r2, #3\n"
        "blo 3f\n"
        "mov r0, #128\n"
        "mov r2, r0, lsl r2\n"
        "mov r0, #0\n"
        "1: mov r1, r0\n"
        "2: mcr p15, 0, r1, c7, c14, 2\n"
        "adds r1, r1, #0x40000000\n"
        "bcc 2b\n"
        "add r0, r0, #32\n"
        "cmp r0, r2\n"
        "blo 1b\n"
        "3: mov r0, #0\n"
        "mcr p15, 0, r0, c7, c10, 4\n"
        /* Preserve all control bits except MPU, I-cache and D-cache. */
        "bic r3, r3, #0x1000\n"
        "bic r3, r3, #5\n"
        "mcr p15, 0, r3, c1, c0, 0\n"
        "nop\n"
        "nop\n"
        "b 4f\n"
        "4: mcr p15, 0, r0, c7, c5, 0\n"
        "mcr p15, 0, r0, c7, c6, 0\n"
        "mcr p15, 0, r0, c6, c2, 0\n"
        "mcr p15, 0, r0, c6, c3, 0\n"
        "mcr p15, 0, r0, c6, c4, 0\n"
        "mcr p15, 0, r0, c6, c5, 0\n"
        "mcr p15, 0, r0, c6, c6, 0\n"
        "mov r0, #0x3f\n"
        "mcr p15, 0, r0, c6, c0, 0\n"
        "ldr r0, =0x0200002b\n"
        "mcr p15, 0, r0, c6, c1, 0\n"
        "ldr r0, =0x02380025\n"
        "mcr p15, 0, r0, c6, c7, 0\n"
        /* Extended permissions: 3 (full read/write) for all 8 regions.
           Use the ARM946 format also implemented by ROM emulators. */
        "ldr r0, =0x33333333\n"
        "mcr p15, 0, r0, c5, c0, 2\n"
        "mcr p15, 0, r0, c5, c0, 3\n"
        "mov r0, #2\n"
        "mcr p15, 0, r0, c2, c0, 1\n"
#if GH_DS_DCACHE
        "mcr p15, 0, r0, c2, c0, 0\n"
        "mcr p15, 0, r0, c3, c0, 0\n"
#else
        "mov r0, #0\n"
        "mcr p15, 0, r0, c2, c0, 0\n"
        "mcr p15, 0, r0, c3, c0, 0\n"
#endif
        "orr r3, r3, #0x1000\n"
#if GH_DS_DCACHE
        "orr r3, r3, #5\n"
#else
        "orr r3, r3, #1\n"
#endif
        "mcr p15, 0, r3, c1, c0, 0\n"
        "nop\n"
        "nop\n"
        "b 5f\n"
        "5: msr cpsr_c, r12\n"
        "bx lr\n"
    );
}

static int data_cache_enabled(void) {
    uint32_t control;
    __asm__ volatile("mrc p15, 0, %0, c1, c0, 0"
                     : "=r"(control) : : "memory");
    return (control & 5u) == 5u;
}

/* Intersection with the only cacheable address range, without unsigned
   wrap at address + bytes. End need not be cache-line aligned. */
static int cached_range(const void *address, size_t bytes,
                        uintptr_t *first, uintptr_t *end) {
    uintptr_t p = (uintptr_t)address;
    if (!bytes || p >= GH_DS_RAM_END) return 0;
    uintptr_t e = bytes > GH_DS_RAM_END - p ? GH_DS_RAM_END : p + bytes;
    if (e <= GH_DS_RAM_BEGIN) return 0;
    *first = p < GH_DS_RAM_BEGIN ? GH_DS_RAM_BEGIN : p;
    *end = e;
    return 1;
}

void gh_ds_cache_clean_range(const void *address, size_t bytes) {
    uintptr_t first, end;
    if (!cached_range(address, bytes, &first, &end) || !data_cache_enabled())
        return;
    first &= ~(uintptr_t)(GH_DS_CACHE_LINE - 1u);
    if (end - first >= GH_DS_DCACHE_BYTES) {
        /* A full-screen scenery DMA spans 96 KiB, but the DS has only
           4 KiB of data cache. Clean its 128 lines once instead of
           issuing thousands of address-based operations every frame.
           This writes back other dirty data too, without invalidating
           it or discarding neighbouring bytes. */
        for (uint32_t index = 0; index < GH_DS_DCACHE_BYTES / 4u;
             index += GH_DS_CACHE_LINE) {
            for (uint32_t way = 0; way < 4u; ++way) {
                uint32_t entry = index | (way << 30);
                __asm__ volatile("mcr p15, 0, %0, c7, c10, 2"
                                 : : "r"(entry) : "memory");
            }
        }
    } else {
        for (; first < end; first += GH_DS_CACHE_LINE)
            __asm__ volatile("mcr p15, 0, %0, c7, c10, 1"
                             : : "r"(first) : "memory");
    }
    uint32_t zero = 0;
    __asm__ volatile("mcr p15, 0, %0, c7, c10, 4"
                     : : "r"(zero) : "memory");
}

/* The original bare runtime's DC_FlushRange is intentionally a no-op.
   Link the sequel with --wrap=dmaCopy and --wrap=soundPlayWave so its
   hardware readers see current data without changing the original game.
   dmaCopy is synchronous. Cached RAM destinations use the CPU to avoid
   invalidating dirty adjacent bytes in a partial destination cache line.
   The scenery-to-VRAM DMA used by the 2D game keeps its original path. */
extern void __real_dmaCopy(const void *source, void *destination, uint32_t bytes);
void __wrap_dmaCopy(const void *source, void *destination, uint32_t bytes) {
    uintptr_t first, end;
    if (cached_range(destination, bytes, &first, &end)) {
        memcpy(destination, source, bytes);
        return;
    }
    gh_ds_cache_clean_range(source, bytes);
    __real_dmaCopy(source, destination, bytes);
}

extern int __real_soundPlayWave(const signed char *cycle32, uint16_t frequency,
                                uint8_t volume, uint8_t pan);
int __wrap_soundPlayWave(const signed char *cycle32, uint16_t frequency,
                        uint8_t volume, uint8_t pan) {
    gh_ds_cache_clean_range(cycle32, 32u);
    return __real_soundPlayWave(cycle32, frequency, volume, pan);
}

#endif
