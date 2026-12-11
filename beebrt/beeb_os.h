/* beeb_os.h - calls into the BBC Micro's OS from the PiTubeDirect
 * Native ARM co-processor, using its RISC OS-style SWIs.
 */
#ifndef BEEB_OS_H
#define BEEB_OS_H

void os_writec(int c);                        /* OS_WriteC  (&00) - one VDU byte      */
void os_write0(const char *s);                /* OS_Write0  (&02) - zero-ended string */
void os_writen(const char *s, int n);         /* OS_WriteN  (&46) - n raw VDU bytes   */
int  os_readc(void);                          /* OS_ReadC   (&04) - wait for a key; 27 if Escape */
void os_cli(const char *cmd);                 /* OS_CLI     (&05) - star command, no '*' needed */
void os_byte(int a, int x, int y, int *xout, int *yout);  /* OS_Byte (&06) */
void os_word(int a, void *block);             /* OS_Word    (&07) */
int  os_find(int op, const char *name);       /* OS_Find    (&0D) - open; returns handle, 0 = failed */
void os_close(int handle);                    /* OS_Find 0  - close */
int  os_bget(int handle, int *eof);           /* OS_BGet    (&0A) */
void os_bput(int c, int handle);              /* OS_BPut    (&0B) */
int  os_args(int op, int handle, int value);  /* OS_Args    (&09) - returns R2 */
void os_file_load(const char *name, void *address);   /* OS_File 255 (&08) - *LOAD to an address */
void os_file_save(const char *name, unsigned load, unsigned exec,
                  const void *start, const void *end);   /* OS_File 0 (&08) - *SAVE a block */
void os_exit(void);                           /* OS_Exit    (&11) - back to the arm>* prompt */

/* OS_Find open types */
#define OPEN_IN   0x40
#define OPEN_OUT  0x80
#define OPEN_UP   0xC0

/* Handy VDU helpers */
#define vdu(c)        os_writec(c)
void tab(int x, int y);                       /* VDU 31,x,y - move the text cursor */

#endif
