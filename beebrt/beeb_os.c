/* beeb_os.c - SWI wrappers for the PiTubeDirect Native ARM co-processor */
#include "beeb_os.h"

void os_writec(int c)
{
    register int r0 asm("r0") = c;
    asm volatile ("swi 0x00" : "+r"(r0) : : "memory");
}

void os_write0(const char *s)
{
    register const char *r0 asm("r0") = s;
    asm volatile ("swi 0x02" : "+r"(r0) : : "memory");
}

void os_writen(const char *s, int n)
{
    register const char *r0 asm("r0") = s;
    register int r1 asm("r1") = n;
    asm volatile ("swi 0x46" : "+r"(r0), "+r"(r1) : : "memory");
}

int os_readc(void)
{
    register int r0 asm("r0");
    int esc;
    asm volatile ("swi 0x04\n\t"
                  "movcs %1, #1\n\t"
                  "movcc %1, #0"
                  : "=r"(r0), "=&r"(esc) : : "memory", "cc");
    if (esc) {
        os_byte(126, 0, 0, 0, 0);   /* acknowledge Escape */
        return 27;
    }
    return r0 & 0xFF;
}

void os_cli(const char *cmd)
{
    register const char *r0 asm("r0") = cmd;
    asm volatile ("swi 0x05" : "+r"(r0) : : "memory", "r1", "r2", "r3", "cc");
}

void os_byte(int a, int x, int y, int *xout, int *yout)
{
    register int r0 asm("r0") = a;
    register int r1 asm("r1") = x;
    register int r2 asm("r2") = y;
    asm volatile ("swi 0x06" : "+r"(r0), "+r"(r1), "+r"(r2) : : "memory", "cc");
    if (xout) *xout = r1;
    if (yout) *yout = r2;
}

void os_word(int a, void *block)
{
    register int r0 asm("r0") = a;
    register void *r1 asm("r1") = block;
    asm volatile ("swi 0x07" : "+r"(r0), "+r"(r1) : : "memory", "cc");
}

int os_find(int op, const char *name)
{
    register int r0 asm("r0") = op;
    register const char *r1 asm("r1") = name;
    asm volatile ("swi 0x0D" : "+r"(r0), "+r"(r1) : : "memory", "cc");
    return r0;
}

void os_close(int handle)
{
    register int r0 asm("r0") = 0;
    register int r1 asm("r1") = handle;
    asm volatile ("swi 0x0D" : "+r"(r0), "+r"(r1) : : "memory", "cc");
}

int os_bget(int handle, int *eof)
{
    register int r0 asm("r0");
    register int r1 asm("r1") = handle;
    int c;
    asm volatile ("swi 0x0A\n\t"
                  "movcs %2, #1\n\t"
                  "movcc %2, #0"
                  : "=r"(r0), "+r"(r1), "=&r"(c) : : "memory", "cc");
    *eof = c;
    return r0 & 0xFF;
}

void os_bput(int c, int handle)
{
    register int r0 asm("r0") = c;
    register int r1 asm("r1") = handle;
    asm volatile ("swi 0x0B" : "+r"(r0), "+r"(r1) : : "memory", "cc");
}

int os_args(int op, int handle, int value)
{
    register int r0 asm("r0") = op;
    register int r1 asm("r1") = handle;
    register int r2 asm("r2") = value;
    asm volatile ("swi 0x09" : "+r"(r0), "+r"(r1), "+r"(r2) : : "memory", "cc");
    return r2;
}

void os_file_load(const char *name, void *address)
{
    register int r0 asm("r0") = 255;            /* OS_File 255: load a file */
    register const char *r1 asm("r1") = name;
    register void *r2 asm("r2") = address;
    register int r3 asm("r3") = 0;              /* 0 = load at the address in R2 */
    asm volatile ("swi 0x08"
                  : "+r"(r0), "+r"(r1), "+r"(r2), "+r"(r3)
                  : : "r4", "r5", "memory", "cc");
}

void os_file_save(const char *name, unsigned load, unsigned exec,
                  const void *start, const void *end)
{
    register int r0 asm("r0") = 0;              /* OS_File 0: save a block of memory */
    register const char *r1 asm("r1") = name;
    register unsigned r2 asm("r2") = load;
    register unsigned r3 asm("r3") = exec;
    register const void *r4 asm("r4") = start;
    register const void *r5 asm("r5") = end;
    asm volatile ("swi 0x08"
                  : "+r"(r0), "+r"(r1), "+r"(r2), "+r"(r3), "+r"(r4), "+r"(r5)
                  : : "memory", "cc");
}

void os_exit(void)
{
    asm volatile ("swi 0x11" : : : "memory");
    for (;;) ;
}

void tab(int x, int y)
{
    os_writec(31);
    os_writec(x);
    os_writec(y);
}
