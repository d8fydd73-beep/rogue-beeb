/* beeb.ld - memory layout for programs on the PiTubeDirect Native ARM co-processor.
 *   &8000        program code and data (load and exec address)
 *   end ...      heap for malloc, up to __heap_limit
 *   __stack_top  stack grows down from here
 *   &0C800000    ARM BASIC (don't touch)
 *   &0D400000    PiTubeDirect itself (don't touch)
 */
ENTRY(_start)

__heap_limit = 0x0B000000;   /* 176MB */
__stack_top  = 0x0C000000;   /* 192MB */

SECTIONS
{
  . = 0x8000;

  .text : {
    KEEP(*(.text.boot))
    *(.text .text.* .gnu.linkonce.t.*)
    *(.glue_7) *(.glue_7t) *(.vfp11_veneer) *(.v4_bx)
    KEEP(*(.init))
    KEEP(*(.fini))
  }

  .rodata : { *(.rodata .rodata.* .gnu.linkonce.r.*) }

  .ARM.extab : { *(.ARM.extab* .gnu.linkonce.armextab.*) }
  .ARM.exidx : {
    __exidx_start = .;
    *(.ARM.exidx* .gnu.linkonce.armexidx.*)
    __exidx_end = .;
  }

  .preinit_array : {
    PROVIDE_HIDDEN(__preinit_array_start = .);
    KEEP(*(.preinit_array))
    PROVIDE_HIDDEN(__preinit_array_end = .);
  }
  .init_array : {
    PROVIDE_HIDDEN(__init_array_start = .);
    KEEP(*(SORT(.init_array.*)))
    KEEP(*(.init_array))
    PROVIDE_HIDDEN(__init_array_end = .);
  }
  .fini_array : {
    PROVIDE_HIDDEN(__fini_array_start = .);
    KEEP(*(SORT(.fini_array.*)))
    KEEP(*(.fini_array))
    PROVIDE_HIDDEN(__fini_array_end = .);
  }

  .data : { *(.data .data.* .gnu.linkonce.d.*) }

  . = ALIGN(4);
  __bss_start__ = .;
  .bss : { *(.bss .bss.* .gnu.linkonce.b.*) *(COMMON) }
  . = ALIGN(4);
  __bss_end__ = .;

  end = .;
  _end = .;
}
