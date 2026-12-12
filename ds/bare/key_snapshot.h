#ifndef MX_DS_KEY_SNAPSHOT_H
#define MX_DS_KEY_SNAPSHOT_H
#include <stdint.h>
/* Low bits retain the original IPC X/Y/touch ABI. Bits 3..12 carry
   KEYINPUT from the same ARM7 poll as EXTKEYIN. */
static inline uint16_t mx_key_snapshot_pack(uint16_t regular_active_low,uint16_t extra){
    return (uint16_t)((extra&7u)|((~(unsigned)regular_active_low&0x3ffu)<<3));
}
static inline unsigned mx_key_snapshot_held(uint16_t packet){
    return ((packet>>3)&0x3ffu)|((packet&3u)<<10)|((packet&4u)<<10);
}
#endif
