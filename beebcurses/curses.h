/* curses.h - beebcurses: a small curses for Rogue on the BBC Micro
 * (PiTubeDirect Native ARM co-processor), with a PC terminal back end for testing.
 * Implements just what Rogue 5.4.4 uses.
 */
#ifndef BEEBCURSES_H
#define BEEBCURSES_H

#include <stdio.h>
#include <stdarg.h>

#define BEEBCURSES 1

typedef unsigned long chtype;
typedef unsigned long attr_t;
#ifndef __cplusplus
#ifndef bool
typedef unsigned char bool;
#endif
#endif

#ifndef TRUE
#define TRUE  1
#endif
#ifndef FALSE
#define FALSE 0
#endif
#ifndef ERR
#define ERR (-1)
#endif
#ifndef OK
#define OK  0
#endif

#define A_NORMAL     0UL
#define A_CHARTEXT   0xFFUL
#define A_ATTRIBUTES (~A_CHARTEXT)
#define A_STANDOUT   0x10000UL
#define A_REVERSE    A_STANDOUT
#define A_BOLD       A_STANDOUT
#define A_UNDERLINE  A_STANDOUT

typedef struct _win_st {
    short   _cury, _curx;       /* cursor position in the window */
    short   _maxy, _maxx;       /* last row / last column (size - 1) */
    short   _begy, _begx;       /* position on the screen */
    attr_t  _attrs;             /* current attribute (standout) */
    bool    _clear;             /* clear the whole screen on next refresh */
    bool    _leaveok;           /* don't bother placing the cursor */
    bool    _use_keypad;
    struct _win_st *_parent;    /* for subwindows */
    short   _pary, _parx;       /* position inside the parent */
    chtype **_y;                /* row pointers */
    chtype  *_data;             /* storage (NULL for subwindows) */
    unsigned char *_touched;    /* per-row "changed since last refresh" */
} WINDOW;

extern WINDOW *stdscr, *curscr;
extern int LINES, COLS, ESCDELAY;

/* ---- functions ---- */
WINDOW *initscr(void);
int     endwin(void);
bool    isendwin(void);
WINDOW *newwin(int nlines, int ncols, int begy, int begx);
WINDOW *subwin(WINDOW *orig, int nlines, int ncols, int begy, int begx);
int     delwin(WINDOW *w);
int     mvwin(WINDOW *w, int y, int x);

int     waddch(WINDOW *w, chtype ch);
int     waddnstr(WINDOW *w, const char *s, int n);
int     wprintw(WINDOW *w, const char *fmt, ...);
int     printw(const char *fmt, ...);
int     mvprintw(int y, int x, const char *fmt, ...);
int     mvwprintw(WINDOW *w, int y, int x, const char *fmt, ...);
int     vw_printw(WINDOW *w, const char *fmt, va_list ap);

int     wmove(WINDOW *w, int y, int x);
int     getcurx(const WINDOW *w);
int     getcury(const WINDOW *w);
int     getmaxx(const WINDOW *w);
int     getmaxy(const WINDOW *w);
int     getbegx(const WINDOW *w);
int     getbegy(const WINDOW *w);
chtype  winch(WINDOW *w);

int     wclear(WINDOW *w);
int     werase(WINDOW *w);
int     wclrtoeol(WINDOW *w);
int     wclrtobot(WINDOW *w);
int     clearok(WINDOW *w, bool bf);
int     wrefresh(WINDOW *w);
int     wnoutrefresh(WINDOW *w);
int     doupdate(void);
int     wtouchln(WINDOW *w, int y, int n, int changed);
int     wattrset(WINDOW *w, int attrs);
int     wattron(WINDOW *w, int attrs);
int     wattroff(WINDOW *w, int attrs);

int     wgetch(WINDOW *w);
int     wgetnstr(WINDOW *w, char *buf, int n);
char   *unctrl(chtype c);

int     noecho(void);
int     echo(void);
int     cbreak(void);
int     nocbreak(void);
int     raw(void);
int     noraw(void);
int     nl(void);
int     nonl(void);
int     keypad(WINDOW *w, bool bf);
int     halfdelay(int tenths);
int     idlok(WINDOW *w, bool bf);
int     leaveok(WINDOW *w, bool bf);
int     scrollok(WINDOW *w, bool bf);
int     flushinp(void);
char    erasechar(void);
char    killchar(void);
int     baudrate(void);
int     mvcur(int oldrow, int oldcol, int newrow, int newcol);
int     beep(void);
int     flash(void);

/* ---- macros (as in real curses) ---- */
#define getyx(w, y, x)     ((y) = getcury(w), (x) = getcurx(w))
#define getbegyx(w, y, x)  ((y) = getbegy(w), (x) = getbegx(w))
#define getmaxyx(w, y, x)  ((y) = getmaxy(w), (x) = getmaxx(w))

#define addch(c)              waddch(stdscr, (c))
#define mvaddch(y, x, c)      mvwaddch(stdscr, (y), (x), (c))
#define mvwaddch(w, y, x, c)  (wmove((w), (y), (x)) == ERR ? ERR : waddch((w), (c)))
#define addstr(s)             waddnstr(stdscr, (s), -1)
#define addnstr(s, n)         waddnstr(stdscr, (s), (n))
#define waddstr(w, s)         waddnstr((w), (s), -1)
#define mvaddstr(y, x, s)     mvwaddstr(stdscr, (y), (x), (s))
#define mvwaddstr(w, y, x, s) (wmove((w), (y), (x)) == ERR ? ERR : waddnstr((w), (s), -1))
#define inch()                winch(stdscr)
#define mvinch(y, x)          mvwinch(stdscr, (y), (x))
#define mvwinch(w, y, x)      (wmove((w), (y), (x)) == ERR ? (chtype)ERR : winch(w))
#define move(y, x)            wmove(stdscr, (y), (x))
#define clear()               wclear(stdscr)
#define erase()               werase(stdscr)
#define clrtoeol()            wclrtoeol(stdscr)
#define clrtobot()            wclrtobot(stdscr)
#define refresh()             wrefresh(stdscr)
#define getch()               wgetch(stdscr)
#define getstr(s)             wgetnstr(stdscr, (s), 1024)
#define wgetstr(w, s)         wgetnstr((w), (s), 1024)
#define standout()            wattrset(stdscr, A_STANDOUT)
#define standend()            wattrset(stdscr, A_NORMAL)
#define wstandout(w)          wattrset((w), A_STANDOUT)
#define wstandend(w)          wattrset((w), A_NORMAL)
#define attrset(a)            wattrset(stdscr, (a))
#define attron(a)             wattron(stdscr, (a))
#define attroff(a)            wattroff(stdscr, (a))
#define touchwin(w)           wtouchln((w), 0, getmaxy(w), 1)
#define untouchwin(w)         wtouchln((w), 0, getmaxy(w), 0)
#define touchline(w, y, n)    wtouchln((w), (y), (n), 1)
#define crmode()              cbreak()
#define nocrmode()            nocbreak()

#endif
