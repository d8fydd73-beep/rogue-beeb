/* backend.h - what beebcurses needs from a screen/keyboard back end.
 * backend_beeb.c drives the BBC Micro (VDU codes over the Tube);
 * backend_pc.c drives a Linux terminal (ANSI codes) for testing.
 */
#ifndef BACKEND_H
#define BACKEND_H

void be_init(void);              /* set up screen mode and keyboard */
void be_end(void);               /* put things back as they were */
void be_put(int c);              /* output one character (buffered) */
void be_flush(void);             /* send buffered output */
void be_move(int y, int x);      /* move the cursor */
void be_attr(int standout);      /* 1 = inverse video, 0 = normal */
void be_clear(void);             /* clear the whole screen */
int  be_getkey(int timeout_cs);  /* wait for a key; timeout in centiseconds, -1 = forever. Returns -1 on timeout */
void be_flushinp(void);          /* throw away pending key presses */
void be_beep(void);

/* Which character code to actually send for screen position (y,x).
 * Usually just the character itself; the Beeb version swaps in
 * special shapes for room walls and floors. */
int  be_glyph(unsigned long **scr, int lines, int cols, int y, int x);

/* Colour (0-15) for position (y,x), already drawn as glyph g; -1 = no colour. */
int  be_cell_colour(unsigned long **scr, int lines, int cols, int y, int x, int g);
void be_colour(int c);           /* set the text colour */

#endif
