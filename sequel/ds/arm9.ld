OUTPUT_ARCH(arm)
ENTRY(_start)
/* Same tested bare startup and secure-area placement, with a bounded libc
   heap below the ARM9 stacks. ARM7 begins at0x02380000; the system stack
   starts at0x0237e000. Keep at least120KiB free below that stack. */
MEMORY { ram : ORIGIN = 0x02000800, LENGTH = 0x0035F800 }
SECTIONS {
  .crt0 : { *(.crt0) } > ram
  .text : { *(.text .text.*) *(.glue_7t) *(.glue_7) . = ALIGN(4); } > ram
  .rodata : { *(.rodata .rodata.*) . = ALIGN(4); } > ram
  .data : { *(.data .data.*) . = ALIGN(4); } > ram
  __bss_start = .;
  .bss (NOLOAD) : { *(.bss .bss.*) *(COMMON) . = ALIGN(8); } > ram
  __bss_end = .;
  __end__ = __bss_end;
  __heap_limit = ORIGIN(ram) + LENGTH(ram);
  ASSERT(__end__ + 0x10000 <= __heap_limit, "DS native image leaves less than64KiB for libc heap")
  /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.eh_frame*) *(.comment) }
}
