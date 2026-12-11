@ crt0.S - start-up code for C programs on the PiTubeDirect Native ARM co-processor.
@ Loaded and entered at &8000. Sets up a stack, clears BSS, calls C, then exits.

        .section .text.boot, "ax"
        .arm
        .global _start
_start:
        ldr     sp, =__stack_top        @ our own stack, well below ARM BASIC at &0C800000

        ldr     r0, =__bss_start__      @ zero the uninitialised-data area
        ldr     r1, =__bss_end__
        mov     r2, #0
1:      cmp     r0, r1
        strlo   r2, [r0], #4
        blo     1b

        bl      beeb_rt_init            @ in syscalls.c: close any files left open
        bl      beeb_start              @ in syscalls.c (or the program): calls main() then exit()

        swi     0x11                    @ OS_Exit, just in case
2:      b       2b

        .ltorg

@ Empty _init/_fini, which newlib may refer to
        .text
        .global _init
        .global _fini
_init:  bx      lr
_fini:  bx      lr
