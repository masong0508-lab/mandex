#ifndef GH_DS_HEAP_BOUNDS_H
#define GH_DS_HEAP_BOUNDS_H
#include <stddef.h>
#include <stdint.h>
static inline void *gh_ds_heap_adjust(uintptr_t *current,uintptr_t start,uintptr_t limit,ptrdiff_t increment){
    uintptr_t before=*current?*current:start;
    if(start>limit||before<start||before>limit)return (void *)UINTPTR_MAX;
    if(increment>=0){
        uintptr_t bytes=(uintptr_t)increment;
        if(bytes>limit-before)return (void *)UINTPTR_MAX;
        *current=before+bytes;
    }else{
        uintptr_t bytes=(uintptr_t)(-(increment+1))+1;
        if(bytes>before-start)return (void *)UINTPTR_MAX;
        *current=before-bytes;
    }
    return (void *)before;
}
#endif
