/*
    mdbeeb.c - machine-dependent code for Rogue 5.4.4 on beebcurses.
    Replaces mdport.c. Builds two ways:
      - PC test build (Linux terminal)
      - BEEB build (BBC Micro with PiTubeDirect Native ARM co-processor)

    Based on the interface of mdport.c, Copyright (C) 2005 Nicholas J. Kisseberth
    (BSD licence, see LICENSE.TXT).
*/

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <curses.h>
#include "extern.h"

#include <time.h>
#ifdef BEEB
#include "beeb_os.h"
#else
#include <unistd.h>
#endif

/* Save mode: 1 = keep the save file when a game is restored (reload after dying),
 *            0 = hardcore (original Rogue rules: the save file is deleted on restore).
 * Set by the start-up menu on the Beeb.  */
int md_keep_saves = 1;

/* Cheat mode (start-up menu option I): death is cancelled - you are healed
 * instead - and the game doesn't go on the Top Ten. */
int md_invincible = 0;

void md_init()
{
    md_onsignal_exit();
}

/* ---- signals: nothing to do on the Beeb ---- */

void md_onsignal_default()
{
#ifndef BEEB
    signal(SIGHUP, SIG_DFL);
    signal(SIGQUIT, SIG_DFL);
    signal(SIGTERM, SIG_DFL);
#endif
}

void md_onsignal_exit()
{
#ifndef BEEB
    signal(SIGHUP, SIG_DFL);
    signal(SIGQUIT, exit);
    signal(SIGTERM, exit);
#endif
}

void md_onsignal_autosave()
{
#ifndef BEEB
    signal(SIGHUP, auto_save);
    signal(SIGTERM, auto_save);
    signal(SIGINT, quit);
#endif
}

void md_ignoreallsignals() { }
void md_tstphold()   { }
void md_tstpresume() { }
void md_tstpsignal() { }

/* ---- screen ---- */

int md_hasclreol()
{
    return 1;
}

void md_putchar(int c)
{
    putchar(c);
}

void md_raw_standout() { }
void md_raw_standend() { }

/* ---- files ---- */

int md_unlink(char *file)
{
    return remove(file);
}

int md_unlink_open_file(char *file, FILE *inf)
{
    fclose(inf);
    if (md_keep_saves)
        return 0;                 /* save mode: keep the file so you can reload */
    return md_unlink(file);
}

int md_chmod(char *filename, int mode)
{
    (void)filename; (void)mode;
    return 0;
}

int md_issymlink(char *sp)
{
    (void)sp;
    return 0;
}

/* ---- the player ---- */

void md_normaluser() { }

int md_getuid()
{
    return 42;
}

int md_getpid()
{
#ifdef BEEB
    unsigned char b[8] = {0};
    os_word(1, b);                /* centisecond clock: varies with every game */
    return (b[0] | (b[1] << 8)) & 0x7fff;
#else
    return (int)getpid();
#endif
}

char *md_getusername()
{
    static char name[] = "Rodney";
    char *env = getenv("USER");
    return (env && *env) ? env : name;
}

char *md_gethomedir()
{
    return "";
}

char *md_getshell()
{
    return "";
}

int md_shellescape()
{
    return 0;                     /* no shell on the Beeb */
}

char *md_getrealname(int uid)
{
    (void)uid;
    return md_getusername();
}

extern char *xcrypt(const char *key, const char *setting);

char *md_crypt(char *key, char *salt)
{
    return xcrypt(key, salt);
}

char *md_getpass(char *prompt)
{
    static char buf[20];
    int i = 0, c;
    printf("%s", prompt);
    fflush(stdout);
    while ((c = md_readchar()) != '\n' && c != '\r' && c != 27) {
        if ((c == 8 || c == 127) && i > 0) { i--; continue; }
        if (i < (int)sizeof(buf) - 1 && c >= 32)
            buf[i++] = (char)c;
    }
    buf[i] = 0;
    return buf;
}

/* ---- keyboard ---- */

int md_erasechar() { return erasechar(); }
int md_killchar()  { return killchar(); }
int md_dsuspchar() { return 0; }
int md_setdsuspchar(int c) { (void)c; return 0; }
int md_suspchar()  { return 0; }
int md_setsuspchar(int c) { (void)c; return 0; }

/*
 * md_readchar: read a key. On the PC, the arrow and keypad keys arrive as
 * escape sequences, which are turned into Rogue's movement keys here.
 * (On the Beeb, beebcurses has already turned the cursor keys into hjkl.)
 */
int md_readchar()
{
    int ch = getch();

    if (ch == 27) {
        halfdelay(1);                       /* wait up to 0.1s for the rest */
        int c2 = getch();
        if (c2 == '[' || c2 == 'O') {
            int c3 = getch();
            switch (c3) {
            case 'A': ch = 'k'; break;      /* up    */
            case 'B': ch = 'j'; break;      /* down  */
            case 'C': ch = 'l'; break;      /* right */
            case 'D': ch = 'h'; break;      /* left  */
            case 'H': ch = 'y'; break;      /* Home  */
            case 'F': ch = 'b'; break;      /* End   */
            case 'E':
            case 'G': ch = '.'; break;      /* keypad 5 */
            case '1': case '4': case '5': case '6': case '7': case '8': {
                int c4 = getch();           /* expect '~' */
                (void)c4;
                ch = (c3 == '1' || c3 == '7') ? 'y' :
                     (c3 == '4' || c3 == '8') ? 'b' :
                     (c3 == '5') ? 'u' : 'n';
                break;
            }
            default:  ch = 27; break;
            }
        } else {
            ch = 27;                        /* plain Escape */
        }
        nocbreak();
        raw();
    }
    if (ch == ERR)
        ch = 27;
    return ch & 0x7F;
}

/* ---- odds and ends ---- */

void md_sleep(int s)
{
#ifdef BEEB
    time_t end = time(NULL) + s;
    while (time(NULL) < end)
        ;
#else
    sleep(s);
#endif
}

int md_loadav(double *avg)
{
    avg[0] = avg[1] = avg[2] = 0.0;
    return 0;
}

void md_start_checkout_timer(int time) { (void)time; }
void md_stop_checkout_timer() { }

/*
 * md_bbckey: BBC Micro game keys for moving, used for commands and directions
 * (not when typing names). Z X : / = left right up down, as in many BBC games.
 *   key on its own      = step
 *   SHIFT (Z X *)       = run
 *   SHIFT LOCK on       = run, stopping beside doorways and junctions
 *   CTRL+Z, CTRL+X      = run until something interesting (left, right)
 * Shift+/ (?) is always help (SHIFT LOCK no longer shifts symbol keys).
 * The Rogue commands these keys replace move to:  p = zap a wand,  # = identify.
 */
#ifdef BEEB
extern int beeb_lock_on(void);
#endif

int md_bbckey(int ch)
{
#ifdef BEEB
    int run = beeb_lock_on();       /* SHIFT LOCK: run, stopping beside doorways */
    switch (ch) {
    case 'z': return run ? CTRL('H') : 'h';
    case 'Z': return 'H';
    case 'x': return run ? CTRL('L') : 'l';
    case 'X': return 'L';
    case ':': return run ? CTRL('K') : 'k';
    case '*': return 'K';                   /* SHIFT+: */
    case '/': return run ? CTRL('J') : 'j';
    case '?': return '?';                   /* SHIFT+/ is always help */
    case CTRL('Z'): return CTRL('H');
    case CTRL('X'): return CTRL('L');
    case 'p': return 'z';                   /* zap a wand */
    case '#': return '/';                   /* identify a symbol */
    }
#endif
    return ch;
}

/* md_pause_cs: wait a moment (in centiseconds) so a message can be read.
 * On the Beeb this uses the OS centisecond clock; a key press cuts it short. */
void md_pause_cs(int cs)
{
#ifdef BEEB
    unsigned char b[8] = {0};
    os_word(1, b);
    unsigned int start = b[0] | (b[1] << 8) | (b[2] << 16) | ((unsigned int)b[3] << 24);
    for (;;) {
        int x = 0, y = 0;
        os_byte(129, 0, 0, &x, &y);              /* INKEY(0): has a key been pressed? */
        if ((y & 0xFF) == 0) break;              /* yes - skip the rest of the pause */
        os_word(1, b);
        unsigned int now = b[0] | (b[1] << 8) | (b[2] << 16) | ((unsigned int)b[3] << 24);
        if (now - start >= (unsigned int)cs) break;
    }
#else
    (void)cs;
#endif
}

/* md_dirkey: when Rogue asks "which direction?", a run key (SHIFT LOCK or
 * CTRL gives ^H ^J ^K ^L ...) just means that direction. */
int md_dirkey(int ch)
{
    switch (ch) {
    case CTRL('H'): return 'h';
    case CTRL('J'): return 'j';
    case CTRL('K'): return 'k';
    case CTRL('L'): return 'l';
    case CTRL('Y'): return 'y';
    case CTRL('U'): return 'u';
    case CTRL('B'): return 'b';
    case CTRL('N'): return 'n';
    }
    return ch;
}
