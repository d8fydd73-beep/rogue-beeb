/* backend_pc.c - beebcurses back end for a Linux terminal (for testing on the PC).
 * Uses plain ANSI escape codes, so it behaves much like the Beeb version.
 */
#include <stdio.h>
#include <errno.h>
#include <termios.h>
#include <unistd.h>
#include <sys/select.h>
#include "backend.h"

static struct termios saved;
static int have_saved = 0;
static char obuf[8192];
static int olen = 0;

void be_flush(void)
{
    int done = 0;
    while (done < olen) {
        ssize_t n = write(1, obuf + done, olen - done);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) continue;
            break;
        }
        done += (int)n;
    }
    olen = 0;
}

void be_put(int c)
{
    if (olen >= (int)sizeof obuf)
        be_flush();
    obuf[olen++] = (char)c;
}

static void be_puts(const char *s)
{
    while (*s) be_put((unsigned char)*s++);
}

void be_move(int y, int x)
{
    char buf[32];
    snprintf(buf, sizeof buf, "\033[%d;%dH", y + 1, x + 1);
    be_puts(buf);
}

void be_attr(int standout)
{
    be_puts(standout ? "\033[7m" : "\033[0m");
}

void be_clear(void)
{
    be_puts("\033[H\033[2J");
}

void be_beep(void)
{
    be_put(7);
}

void be_init(void)
{
    if (!have_saved && tcgetattr(0, &saved) == 0)
        have_saved = 1;
    if (have_saved) {
        struct termios t = saved;
        t.c_lflag &= ~(ICANON | ECHO | ISIG | IEXTEN);
        t.c_iflag &= ~(IXON | ICRNL | INLCR);
        t.c_cc[VMIN] = 1;
        t.c_cc[VTIME] = 0;
        tcsetattr(0, TCSANOW, &t);
    }
}

void be_end(void)
{
    be_attr(0);
    be_puts("\r\n");
    be_flush();
    if (have_saved)
        tcsetattr(0, TCSANOW, &saved);
}

int be_getkey(int timeout_cs)
{
    unsigned char c;
    be_flush();
    if (timeout_cs >= 0) {
        fd_set fds;
        struct timeval tv;
        FD_ZERO(&fds);
        FD_SET(0, &fds);
        tv.tv_sec = timeout_cs / 100;
        tv.tv_usec = (timeout_cs % 100) * 10000;
        if (select(1, &fds, NULL, NULL, &tv) <= 0)
            return -1;
    }
    for (;;) {
        ssize_t n = read(0, &c, 1);
        if (n == 1) return c;
        if (n < 0 && errno == EINTR) continue;
        return -1;
    }
}

void be_flushinp(void)
{
    tcflush(0, TCIFLUSH);
}

int be_glyph(unsigned long **scr, int lines, int cols, int y, int x)
{
    (void)lines; (void)cols;
    return (int)(scr[y][x] & 0xFF);
}

int be_cell_colour(unsigned long **scr, int lines, int cols, int y, int x, int g)
{
    (void)scr; (void)lines; (void)cols; (void)y; (void)x; (void)g;
    return -1;
}

void be_colour(int c)
{
    (void)c;
}
