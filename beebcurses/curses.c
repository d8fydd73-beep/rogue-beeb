/* curses.c - beebcurses core: windows, drawing and screen updates.
 * Keeps a copy of every window in memory; wrefresh() works out which
 * characters changed and sends only those to the back end.
 */
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include "curses.h"
#include "backend.h"

int LINES = 24;
int COLS  = 80;
int ESCDELAY = 0;

WINDOW *stdscr = NULL;
WINDOW *curscr = NULL;          /* what is physically on the screen */
static WINDOW *newscr = NULL;   /* what should be on the screen */

static int ended = 0;           /* endwin() called */
static int force_full = 0;      /* clear and redraw everything on next update */
static int key_delay = -1;      /* halfdelay timeout in centiseconds, -1 = wait */
static int phys_y = -1, phys_x = -1;  /* where the real cursor is (-1 = unknown) */
static int phys_attr = -1;      /* attribute currently set on the real screen */
static unsigned short *shown = NULL;  /* glyph + attribute + colour actually on the screen */
static int phys_col = -1;       /* colour currently set on the real screen (-1 = unknown) */
static int want_y = 0, want_x = 0, want_leave = 0;   /* cursor after update */

#define BLANK ((chtype)' ')

/* ---------------- windows ---------------- */

static WINDOW *alloc_win(int nl, int nc, int by, int bx, WINDOW *parent)
{
    if (nl <= 0 || nc <= 0)
        return NULL;
    WINDOW *w = calloc(1, sizeof *w);
    if (!w) return NULL;
    w->_maxy = nl - 1;
    w->_maxx = nc - 1;
    w->_begy = by;
    w->_begx = bx;
    w->_parent = parent;
    w->_y = calloc(nl, sizeof(chtype *));
    w->_touched = malloc(nl);
    if (!w->_y || !w->_touched) { free(w->_y); free(w->_touched); free(w); return NULL; }
    if (parent) {
        w->_pary = by - parent->_begy;
        w->_parx = bx - parent->_begx;
        for (int i = 0; i < nl; i++)
            w->_y[i] = parent->_y[w->_pary + i] + w->_parx;
    } else {
        w->_data = malloc((size_t)nl * nc * sizeof(chtype));
        if (!w->_data) { free(w->_y); free(w->_touched); free(w); return NULL; }
        for (int i = 0; i < nl * nc; i++)
            w->_data[i] = BLANK;
        for (int i = 0; i < nl; i++)
            w->_y[i] = w->_data + (size_t)i * nc;
    }
    memset(w->_touched, 1, nl);
    return w;
}

/* mark a row changed, in this window and any parent it shares memory with */
static void touch_row(WINDOW *w, int y)
{
    while (w) {
        w->_touched[y] = 1;
        if (!w->_parent) break;
        y += w->_pary;
        w = w->_parent;
    }
}

WINDOW *newwin(int nlines, int ncols, int begy, int begx)
{
    if (nlines == 0) nlines = LINES - begy;
    if (ncols == 0)  ncols  = COLS - begx;
    return alloc_win(nlines, ncols, begy, begx, NULL);
}

WINDOW *subwin(WINDOW *orig, int nlines, int ncols, int begy, int begx)
{
    if (!orig) return NULL;
    int py = begy - orig->_begy, px = begx - orig->_begx;
    if (nlines == 0) nlines = orig->_maxy + 1 - py;
    if (ncols == 0)  ncols  = orig->_maxx + 1 - px;
    if (py < 0 || px < 0 || py + nlines > orig->_maxy + 1 || px + ncols > orig->_maxx + 1)
        return NULL;
    return alloc_win(nlines, ncols, begy, begx, orig);
}

int delwin(WINDOW *w)
{
    if (!w) return ERR;
    free(w->_data);
    free(w->_y);
    free(w->_touched);
    free(w);
    return OK;
}

int mvwin(WINDOW *w, int y, int x)
{
    if (!w || y < 0 || x < 0 || y + w->_maxy >= LINES || x + w->_maxx >= COLS)
        return ERR;
    w->_begy = y;
    w->_begx = x;
    memset(w->_touched, 1, w->_maxy + 1);
    return OK;
}

/* ---------------- start and finish ---------------- */

WINDOW *initscr(void)
{
    be_init();
    curscr = alloc_win(LINES, COLS, 0, 0, NULL);
    newscr = alloc_win(LINES, COLS, 0, 0, NULL);
    stdscr = alloc_win(LINES, COLS, 0, 0, NULL);
    if (!curscr || !newscr || !stdscr) {
        be_end();
        fprintf(stderr, "initscr: out of memory\n");
        exit(1);
    }
    ended = 0;
    force_full = 1;
    return stdscr;
}

int endwin(void)
{
    if (ended) return OK;
    be_attr(0);
    phys_attr = 0;
    phys_col = -1;
    be_move(LINES - 1, 0);
    be_end();
    ended = 1;
    phys_y = phys_x = -1;
    return OK;
}

bool isendwin(void)
{
    return ended;
}

/* ---------------- writing into windows ---------------- */

int wmove(WINDOW *w, int y, int x)
{
    if (!w || y < 0 || x < 0 || y > w->_maxy || x > w->_maxx)
        return ERR;
    w->_cury = y;
    w->_curx = x;
    return OK;
}

int waddch(WINDOW *w, chtype ch)
{
    if (!w) return ERR;
    int c = (int)(ch & A_CHARTEXT);
    attr_t a = ch & A_ATTRIBUTES;
    if (!a) a = w->_attrs;
    int y = w->_cury, x = w->_curx;

    switch (c) {
    case '\n':
        wclrtoeol(w);
        w->_curx = 0;
        if (y < w->_maxy) w->_cury++;
        return OK;
    case '\r':
        w->_curx = 0;
        return OK;
    case '\b':
        if (x > 0) w->_curx--;
        return OK;
    case '\t': {
        int n = 8 - (x % 8);
        while (n--)
            if (waddch(w, ' ' | a) == ERR) return ERR;
        return OK;
    }
    }
    if (c < 32 || c == 127) {          /* show control codes as ^X */
        const char *s = unctrl(c);
        while (*s)
            if (waddch(w, (unsigned char)*s++ | a) == ERR) return ERR;
        return OK;
    }

    w->_y[y][x] = (chtype)c | a;
    touch_row(w, y);
    if (++x > w->_maxx) {
        if (y < w->_maxy) {
            x = 0;
            y++;
        } else {
            return ERR;                /* bottom-right corner: stay put */
        }
    }
    w->_cury = y;
    w->_curx = x;
    return OK;
}

int waddnstr(WINDOW *w, const char *s, int n)
{
    if (!w || !s) return ERR;
    while (*s && n-- != 0)
        if (waddch(w, (unsigned char)*s++) == ERR)
            return ERR;
    return OK;
}

int vw_printw(WINDOW *w, const char *fmt, va_list ap)
{
    char buf[1024];
    vsnprintf(buf, sizeof buf, fmt, ap);
    return waddnstr(w, buf, -1);
}

int wprintw(WINDOW *w, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = vw_printw(w, fmt, ap);
    va_end(ap);
    return r;
}

int printw(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int r = vw_printw(stdscr, fmt, ap);
    va_end(ap);
    return r;
}

int mvprintw(int y, int x, const char *fmt, ...)
{
    if (wmove(stdscr, y, x) == ERR) return ERR;
    va_list ap;
    va_start(ap, fmt);
    int r = vw_printw(stdscr, fmt, ap);
    va_end(ap);
    return r;
}

int mvwprintw(WINDOW *w, int y, int x, const char *fmt, ...)
{
    if (wmove(w, y, x) == ERR) return ERR;
    va_list ap;
    va_start(ap, fmt);
    int r = vw_printw(w, fmt, ap);
    va_end(ap);
    return r;
}

int getcurx(const WINDOW *w) { return w ? w->_curx : ERR; }
int getcury(const WINDOW *w) { return w ? w->_cury : ERR; }
int getmaxx(const WINDOW *w) { return w ? w->_maxx + 1 : ERR; }
int getmaxy(const WINDOW *w) { return w ? w->_maxy + 1 : ERR; }
int getbegx(const WINDOW *w) { return w ? w->_begx : ERR; }
int getbegy(const WINDOW *w) { return w ? w->_begy : ERR; }

chtype winch(WINDOW *w)
{
    if (!w) return (chtype)ERR;
    return w->_y[w->_cury][w->_curx];
}

/* ---------------- clearing ---------------- */

int wclrtoeol(WINDOW *w)
{
    if (!w) return ERR;
    int y = w->_cury;
    for (int x = w->_curx; x <= w->_maxx; x++)
        w->_y[y][x] = BLANK;
    touch_row(w, y);
    return OK;
}

int wclrtobot(WINDOW *w)
{
    if (!w) return ERR;
    wclrtoeol(w);
    for (int y = w->_cury + 1; y <= w->_maxy; y++) {
        for (int x = 0; x <= w->_maxx; x++)
            w->_y[y][x] = BLANK;
        touch_row(w, y);
    }
    return OK;
}

int werase(WINDOW *w)
{
    if (!w) return ERR;
    for (int y = 0; y <= w->_maxy; y++) {
        for (int x = 0; x <= w->_maxx; x++)
            w->_y[y][x] = BLANK;
        touch_row(w, y);
    }
    w->_cury = w->_curx = 0;
    return OK;
}

int wclear(WINDOW *w)
{
    if (werase(w) == ERR) return ERR;
    w->_clear = TRUE;
    return OK;
}

int clearok(WINDOW *w, bool bf)
{
    if (!w) return ERR;
    w->_clear = bf;
    return OK;
}

int wtouchln(WINDOW *w, int y, int n, int changed)
{
    if (!w) return ERR;
    for (int i = y; i < y + n && i <= w->_maxy; i++) {
        if (i < 0) continue;
        if (changed) touch_row(w, i);
        else w->_touched[i] = 0;
    }
    return OK;
}

int wattrset(WINDOW *w, int attrs) { if (!w) return ERR; w->_attrs = (attr_t)attrs & A_ATTRIBUTES; return OK; }
int wattron(WINDOW *w, int attrs)  { if (!w) return ERR; w->_attrs |= (attr_t)attrs & A_ATTRIBUTES; return OK; }
int wattroff(WINDOW *w, int attrs) { if (!w) return ERR; w->_attrs &= ~((attr_t)attrs & A_ATTRIBUTES); return OK; }

/* ---------------- updating the real screen ---------------- */

int wnoutrefresh(WINDOW *w)
{
    if (!w) return ERR;
    if (w == curscr) {                 /* wrefresh(curscr) = redraw everything */
        force_full = 1;
        return OK;
    }
    if (w->_clear || curscr->_clear) {     /* clearok(win) or clearok(curscr) */
        force_full = 1;
        w->_clear = FALSE;
        curscr->_clear = FALSE;
    }
    for (int y = 0; y <= w->_maxy; y++) {
        if (!w->_touched[y]) continue;
        int sy = w->_begy + y;
        if (sy >= 0 && sy < LINES) {
            for (int x = 0; x <= w->_maxx; x++) {
                int sx = w->_begx + x;
                if (sx >= 0 && sx < COLS)
                    newscr->_y[sy][sx] = w->_y[y][x];
            }
        }
        w->_touched[y] = 0;
    }
    want_y = w->_begy + w->_cury;
    want_x = w->_begx + w->_curx;
    want_leave = w->_leaveok;
    return OK;
}

int doupdate(void)
{
    if (ended) {                       /* refresh after endwin(): start again */
        be_init();
        ended = 0;
        force_full = 1;
    }
    if (!shown) {
        shown = malloc((size_t)LINES * COLS * sizeof *shown);
        force_full = 1;
    }
    if (force_full) {
        be_attr(0);
        phys_attr = 0;
        phys_col = -1;
        be_clear();
        for (int y = 0; y < LINES; y++)
            for (int x = 0; x < COLS; x++) {
                curscr->_y[y][x] = BLANK;
                shown[y * COLS + x] = ' ';
            }
        phys_y = phys_x = 0;
        force_full = 0;
    }
    for (int y = 0; y < LINES; y++) {
        chtype *want = newscr->_y[y];
        for (int x = 0; x < COLS; x++) {
            /* the back end may draw a character differently depending on
               its neighbours (e.g. the Beeb's joined-up room walls) */
            int a = (want[x] & A_STANDOUT) ? 1 : 0;
            int g = be_glyph(newscr->_y, LINES, COLS, y, x);
            int col = a ? -1 : be_cell_colour(newscr->_y, LINES, COLS, y, x, g);  /* -1 = no colour */
            unsigned short v = (unsigned short)(g | (a << 8) | ((col + 1) << 9));
            curscr->_y[y][x] = want[x];
            if (shown[y * COLS + x] == v) continue;
            if (phys_y != y || phys_x != x)
                be_move(y, x);
            if (a != phys_attr) {
                be_attr(a);
                phys_attr = a;
                phys_col = -1;
            }
            if (col >= 0 && col != phys_col) {
                be_colour(col);
                phys_col = col;
            }
            be_put(g);
            shown[y * COLS + x] = v;
            phys_y = y;
            phys_x = x + 1;
            if (phys_x >= COLS)        /* the cursor wraps differently on each machine */
                phys_y = phys_x = -1;
        }
    }
    if (!want_leave && (phys_y != want_y || phys_x != want_x)) {
        if (want_y >= 0 && want_y < LINES && want_x >= 0 && want_x < COLS) {
            be_move(want_y, want_x);
            phys_y = want_y;
            phys_x = want_x;
        }
    }
    be_flush();
    return OK;
}

int wrefresh(WINDOW *w)
{
    if (wnoutrefresh(w) == ERR) return ERR;
    return doupdate();
}

int mvcur(int oldrow, int oldcol, int newrow, int newcol)
{
    (void)oldrow; (void)oldcol;
    be_move(newrow, newcol);
    phys_y = newrow;
    phys_x = newcol;
    be_flush();
    return OK;
}

/* ---------------- keyboard ---------------- */

int wgetch(WINDOW *w)
{
    if (!w) return ERR;
    wrefresh(w);                       /* real curses refreshes before reading */
    int c = be_getkey(key_delay);
    return (c < 0) ? ERR : c;
}

int wgetnstr(WINDOW *w, char *buf, int n)
{
    int len = 0;
    for (;;) {
        int c = wgetch(w);
        if (c == ERR) continue;
        if (c == '\n' || c == '\r') break;
        if (c == 8 || c == 127) {
            if (len > 0) {
                len--;
                waddnstr(w, "\b \b", -1);
            }
            continue;
        }
        if (c == 21) {                 /* Ctrl-U: rub out the whole line */
            while (len > 0) {
                len--;
                waddnstr(w, "\b \b", -1);
            }
            continue;
        }
        if (len < n && c >= 32 && c < 127) {
            buf[len++] = (char)c;
            waddch(w, c);
        }
    }
    buf[len] = 0;
    return OK;
}

char *unctrl(chtype ch)
{
    static char buf[3];
    int c = (int)(ch & A_CHARTEXT);
    if (c < 32) {
        buf[0] = '^'; buf[1] = (char)(c + '@'); buf[2] = 0;
    } else if (c == 127) {
        buf[0] = '^'; buf[1] = '?'; buf[2] = 0;
    } else {
        buf[0] = (char)c; buf[1] = 0;
    }
    return buf;
}

/* ---------------- modes (mostly nothing to do) ---------------- */

int noecho(void)   { return OK; }
int echo(void)     { return OK; }
int cbreak(void)   { key_delay = -1; return OK; }
int nocbreak(void) { key_delay = -1; return OK; }
int raw(void)      { key_delay = -1; return OK; }
int noraw(void)    { key_delay = -1; return OK; }
int nl(void)       { return OK; }
int nonl(void)     { return OK; }
int halfdelay(int tenths) { key_delay = tenths * 10; return OK; }
int keypad(WINDOW *w, bool bf)   { if (w) w->_use_keypad = bf; return OK; }
int idlok(WINDOW *w, bool bf)    { (void)w; (void)bf; return OK; }
int leaveok(WINDOW *w, bool bf)  { if (w) w->_leaveok = bf; return OK; }
int scrollok(WINDOW *w, bool bf) { (void)w; (void)bf; return OK; }
int flushinp(void) { be_flushinp(); return OK; }
char erasechar(void) { return 127; }
char killchar(void)  { return 21; }
int baudrate(void) { return 38400; }
int beep(void)  { be_beep(); be_flush(); return OK; }
int flash(void) { return beep(); }
