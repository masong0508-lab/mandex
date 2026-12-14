/* Newlib/libm may request a small libc allocation. Its default devkitARM
   _sbrk_r does not know this bare startup's reserved stacks and ARM7 image. */
#include <reent.h>
#include <errno.h>
#include "heap_bounds.h"
extern char __end__,__heap_limit;
static uintptr_t heap_break;
void *_sbrk_r(struct _reent *reent,ptrdiff_t increment){
    void *p=gh_ds_heap_adjust(&heap_break,(uintptr_t)&__end__,(uintptr_t)&__heap_limit,increment);
    if(p==(void *)UINTPTR_MAX)reent->_errno=ENOMEM;
    return p;
}
void *_sbrk(ptrdiff_t increment){
    void *p=gh_ds_heap_adjust(&heap_break,(uintptr_t)&__end__,(uintptr_t)&__heap_limit,increment);
    if(p==(void *)UINTPTR_MAX)errno=ENOMEM;
    return p;
}
