/* backend_beeb.c - beebcurses back end for the BBC Micro via the PiTubeDirect
 * Native ARM co-processor. Everything is sent as VDU codes, batched with OS_WriteN.
 *
 * Screen: MODE 0 (80 x 32 text, 2 colours). Unlike MODE 3 it has no gaps
 * between text rows, so Rogue's walls join up. Rogue uses the top 24 rows.
 */
#include <string.h>
#include <stdlib.h>
#include "backend.h"
#include "beeb_os.h"

static char obuf[1024];
static int olen = 0;
static int saved_kbd = -1;     /* keyboard status (Caps Lock etc.) before we started */
static int saved_fx225 = -1, saved_fx226 = -1;   /* function key settings before we started */

/* Function keys f0-f9 (and SHIFT+f0-f9) can each type a string of keys.
 * The program fills this in: [0..9] = f0-f9, [10..19] = SHIFT+f0-f9. */
const char *beeb_fkeys[20];

#define FKEY_BASE        0xC0          /* *FX 225: f0-f9 give codes &C0-&C9 */
#define SHIFT_FKEY_BASE  0xD0          /* *FX 226: SHIFT+f0-f9 give &D0-&D9 */

static char fqueue[32];                /* keys still to deliver from a function key */
static int fq_head = 0, fq_tail = 0;

/* Set by the program before initscr(): 1 = draw on the Raspberry Pi's HDMI
 * screen in colour (PiTubeDirect Pi VDU driver, needs vdu=1 in cmdline.txt),
 * 0 = the BBC Micro's own screen. */
int beeb_pi_screen = 0;

/* Colours on the Pi screen (MODE 12: 80 x 32 text, 16 colours), set up with
 * VDU 19 as the IBM PC's 16 text colours. */
enum { C_BLACK, C_BLUE, C_GREEN, C_CYAN, C_RED, C_MAGENTA, C_BROWN, C_GREY,
       C_DARKGREY, C_LBLUE, C_LGREEN, C_LCYAN, C_LRED, C_LMAGENTA, C_YELLOW, C_WHITE };
static const unsigned char pc_palette[16][3] = {
    {0,0,0}, {0,0,170}, {0,170,0}, {0,170,170}, {170,0,0}, {170,0,170}, {170,85,0}, {170,170,170},
    {85,85,85}, {85,85,255}, {85,255,85}, {85,255,255}, {255,85,85}, {255,85,255}, {255,255,85}, {255,255,255}
};

void be_flush(void)
{
    if (olen > 0) {
        os_writen(obuf, olen);
        olen = 0;
    }
}

void be_put(int c)
{
    if (olen >= (int)sizeof obuf)
        be_flush();
    obuf[olen++] = (char)c;
}

void be_move(int y, int x)
{
    be_put(31);
    be_put(x);
    be_put(y);
}

void be_attr(int standout)
{
    if (beeb_pi_screen) {
        if (standout) {
            be_put(17); be_put(C_BLACK);       /* black on light grey */
            be_put(17); be_put(128 + C_GREY);
        } else {
            be_put(17); be_put(C_GREY);
            be_put(17); be_put(128 + C_BLACK);
        }
        return;
    }
    if (standout) {
        be_put(17); be_put(0);         /* text colour 0 (black)   */
        be_put(17); be_put(129);       /* background 1 (white)    */
    } else {
        be_put(17); be_put(1);         /* text colour 1 (white)   */
        be_put(17); be_put(128);       /* background 0 (black)    */
    }
}

void be_colour(int c)
{
    if (!beeb_pi_screen) return;
    be_put(17);
    be_put(c & 15);
}

void be_clear(void)
{
    be_put(12);                        /* CLS */
}

void be_beep(void)
{
    be_put(7);
}

/* Character codes for the special shapes (224-255 can always be redefined) */
#define G_TOP   224
#define G_TL    225
#define G_TR    226
#define G_BOT   227
#define G_BL    228
#define G_BR    229
#define G_FLOOR 230

/* DOS look (like the IBM PC version of Rogue): codes 231-250 */
#define D_PLAYER   231
#define D_GOLD     232
#define D_FOOD     233
#define D_POTION   234
#define D_SCROLL   235
#define D_WEAPON   236
#define D_ARMOUR   237
#define D_RING     238
#define D_WAND     239
#define D_AMULET   240
#define D_STAIRS   241
#define D_TRAP     242
#define D_PASSAGE  243
#define D_DOOR     244
#define D_HWALL    245
#define D_VWALL    246
#define D_TL       247
#define D_TR       248
#define D_BL       249
#define D_BR       250

/* Set by the program before initscr(): 0 = Unix look (letters and symbols),
 * 1 = DOS look (smiley face, item pictures, double-line walls). */
int beeb_dos_look = 0;



static const struct { int code; unsigned char rows[8]; } dos_chars[] = {
    { D_PLAYER, { 0x3C, 0x42, 0xA5, 0x81, 0xA5, 0x99, 0x42, 0x3C } },
    { D_GOLD, { 0x99, 0x5A, 0x3C, 0xE7, 0xE7, 0x3C, 0x5A, 0x99 } },
    { D_FOOD, { 0x18, 0x3C, 0x3C, 0xDB, 0xFF, 0xDB, 0x18, 0x3C } },
    { D_POTION, { 0x3C, 0x18, 0x18, 0x3C, 0x7E, 0x7E, 0x7E, 0x3C } },
    { D_SCROLL, { 0x10, 0x18, 0x14, 0x12, 0x10, 0x70, 0xF0, 0x60 } },
    { D_WEAPON, { 0x18, 0x3C, 0x7E, 0x18, 0x18, 0x18, 0x18, 0x00 } },
    { D_ARMOUR, { 0xFF, 0xFF, 0xE7, 0xC3, 0xC3, 0xE7, 0xFF, 0xFF } },
    { D_RING, { 0x00, 0x3C, 0x66, 0x42, 0x42, 0x66, 0x3C, 0x00 } },
    { D_WAND, { 0x00, 0x00, 0x7E, 0x18, 0x18, 0x18, 0x0C, 0x00 } },
    { D_AMULET, { 0x3C, 0x66, 0x66, 0x3C, 0x18, 0x7E, 0x18, 0x00 } },
    { D_STAIRS, { 0x00, 0x7E, 0x00, 0x7E, 0x00, 0x7E, 0x00, 0x00 } },
    { D_TRAP, { 0x18, 0x3C, 0x7E, 0xFF, 0x7E, 0x3C, 0x18, 0x00 } },
    { D_PASSAGE, { 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55 } },
    { D_DOOR, { 0x24, 0x24, 0xE7, 0x00, 0x00, 0xE7, 0x24, 0x24 } },
    { D_HWALL, { 0x00, 0x00, 0xFF, 0x00, 0x00, 0xFF, 0x00, 0x00 } },
    { D_VWALL, { 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24, 0x24 } },
    { D_TL, { 0x00, 0x00, 0x3F, 0x20, 0x20, 0x27, 0x24, 0x24 } },
    { D_TR, { 0x00, 0x00, 0xFC, 0x04, 0x04, 0xE4, 0x24, 0x24 } },
    { D_BL, { 0x24, 0x24, 0x27, 0x20, 0x20, 0x3F, 0x00, 0x00 } },
    { D_BR, { 0x24, 0x24, 0xE4, 0x04, 0x04, 0xFC, 0x00, 0x00 } },
};

static void define_char(int code, const unsigned char rows[8])
{
    be_put(23);
    be_put(code);
    for (int i = 0; i < 8; i++)
        be_put(rows[i]);
}

extern int beeb_file_progress;          /* in beebrt/syscalls.c */

/* at exit: send the screen back to the BBC Micro (the arm>* prompt) */
static void pi_screen_off(void)
{
    be_flush();
    os_cli("PIVDU 1");
}

void be_init(void)
{
    if (beeb_pi_screen) {
        static int registered = 0;
        os_cli("PIVDU 2");             /* send the screen to the Pi's HDMI output */
        if (!registered) { atexit(pi_screen_off); registered = 1; }
        be_put(22); be_put(12);        /* MODE 12: 80 x 32 text, 16 colours */
        for (int i = 0; i < 16; i++) { /* VDU 19,l,16,r,g,b: the PC's colours */
            be_put(19); be_put(i); be_put(16);
            be_put(pc_palette[i][0]); be_put(pc_palette[i][1]); be_put(pc_palette[i][2]);
        }
        be_put(17); be_put(C_GREY);
        be_put(17); be_put(128 + C_BLACK);
        be_put(12);                    /* clear to black */
    } else {
        be_put(22); be_put(0);         /* MODE 0 */
    }

    /* Redefine '|' as a solid vertical bar (the Beeb's own is broken in the middle) */
    static const unsigned char bar[8] = { 24, 24, 24, 24, 24, 24, 24, 24 };
    define_char('|', bar);

    /* Room wall and floor shapes, chosen by be_glyph() below. Rogue itself
       still sees '-' and '.', so its messages keep the normal characters. */
    static const unsigned char top[8]   = { 0, 0, 0, 0, 0, 0, 0, 0xFF };    /* top wall: line at bottom of cell   */
    static const unsigned char tl[8]    = { 0, 0, 0, 0, 0, 0, 0, 0x1F };    /* top-left corner                    */
    static const unsigned char tr[8]    = { 0, 0, 0, 0, 0, 0, 0, 0xF8 };    /* top-right corner                   */
    static const unsigned char bot[8]   = { 0xFF, 0, 0, 0, 0, 0, 0, 0 };    /* bottom wall: line at top of cell   */
    static const unsigned char bl[8]    = { 0x1F, 0, 0, 0, 0, 0, 0, 0 };    /* bottom-left corner                 */
    static const unsigned char br[8]    = { 0xF8, 0, 0, 0, 0, 0, 0, 0 };    /* bottom-right corner                */
    static const unsigned char floor_[8]= { 0, 0, 0, 0x18, 0x18, 0, 0, 0 }; /* floor dot in the middle of the cell */
    define_char(G_TOP, top);
    define_char(G_TL, tl);
    define_char(G_TR, tr);
    define_char(G_BOT, bot);
    define_char(G_BL, bl);
    define_char(G_BR, br);
    define_char(G_FLOOR, floor_);
    if (beeb_dos_look)
        for (unsigned i = 0; i < sizeof dos_chars / sizeof dos_chars[0]; i++)
            define_char(dos_chars[i].code, dos_chars[i].rows);

    be_flush();
    os_byte(4, 1, 0, 0, 0);            /* *FX 4,1: cursor keys give codes 136-139 */
    os_byte(229, 1, 0, 0, 0);          /* *FX 229,1: ESCAPE key gives code 27, no Escape event */

    /* Function keys give codes we can recognise, instead of *KEY strings */
    int o225 = 0, o226 = 0;
    os_byte(225, FKEY_BASE, 0, &o225, 0);
    os_byte(226, SHIFT_FKEY_BASE, 0, &o226, 0);
    if (saved_fx225 < 0) { saved_fx225 = o225 & 0xFF; saved_fx226 = o226 & 0xFF; }

    /* Caps Lock off: the Beeb starts with it on, but Rogue needs lower case
       (q and Q, h and H mean different things). *FX 202,48 then *FX 118 */
    int old = 0;
    os_byte(202, 0, 255, &old, 0);     /* read the keyboard status byte */
    if (saved_kbd < 0) saved_kbd = old & 0xFF;
    os_byte(202, 48, 0, 0, 0);
    os_byte(118, 0, 0, 0, 0);          /* update the keyboard lights */
}

void be_end(void)
{
    be_attr(0);
    be_flush();
    os_byte(4, 0, 0, 0, 0);            /* cursor keys back to editing */
    os_byte(229, 0, 0, 0, 0);          /* ESCAPE back to normal */
    if (saved_fx225 >= 0) {            /* function keys back to *KEY strings */
        os_byte(225, saved_fx225, 0, 0, 0);
        os_byte(226, saved_fx226, 0, 0, 0);
        saved_fx225 = saved_fx226 = -1;
    }
    if (saved_kbd >= 0) {              /* put Caps Lock back as it was */
        os_byte(202, saved_kbd, 0, 0, 0);
        os_byte(118, 0, 0, 0, 0);
        saved_kbd = -1;
    }
}

/* Is a key held down right now? (INKEY with a negative key number) */
static int key_down(int negative_key)
{
    int x = 0, y = 0;
    os_byte(129, negative_key & 0xFF, 0xFF, &x, &y);
    return (x & 0xFF) == 0xFF;
}

/* Is SHIFT LOCK or CAPS LOCK switched on? (keyboard status byte, OSBYTE 202:
 * bit 4 is 0 when CAPS LOCK is on, bit 5 is 0 when SHIFT LOCK is on) */
int beeb_lock_on(void)
{
    int x = 0;
    os_byte(202, 0, 255, &x, 0);
    return (x & 0x30) != 0x30;
}

/* Cursor keys become Rogue's movement keys:
 *   cursor                         = h j k l      (step)
 *   SHIFT+cursor                   = H J K L      (run, following passages)
 *   CTRL+cursor, or SHIFT LOCK on  = ^H ^J ^K ^L  (run, stopping beside doorways etc.)
 * SHIFT LOCK (or CAPS LOCK) only changes the cursor keys: letters are put back
 * to the case they would have without the lock, so commands still work. */
static int map_key(int c)
{
    int m;
    /* function keys: deliver their string one key at a time */
    int fk = -1;
    if (c >= FKEY_BASE && c <= FKEY_BASE + 9)             fk = c - FKEY_BASE;
    if (c >= SHIFT_FKEY_BASE && c <= SHIFT_FKEY_BASE + 9) fk = c - SHIFT_FKEY_BASE + 10;
    if (fk >= 0) {
        const char *str = beeb_fkeys[fk];
        if (!str || !*str) return ' ';               /* unused key: does nothing */
        for (const char *p = str + 1; *p; p++) {
            int next = (fq_tail + 1) % (int)sizeof fqueue;
            if (next == fq_head) break;
            fqueue[fq_tail] = *p;
            fq_tail = next;
        }
        return (unsigned char)str[0];
    }
    int locked = beeb_lock_on();
    switch (c) {
    case 136: m = 'h'; break;          /* cursor left  */
    case 137: m = 'l'; break;          /* cursor right */
    case 138: m = 'j'; break;          /* cursor down  */
    case 139: m = 'k'; break;          /* cursor up    */
    default:
        if (locked) {                  /* undo the lock's effect on letters */
            if (c >= 'a' && c <= 'z') return c - 'a' + 'A';
            if (c >= 'A' && c <= 'Z') return c - 'A' + 'a';
            /* SHIFT LOCK also shifts the number and symbol keys (1 gives !).
               Unless SHIFT itself is held, put them back to the plain key. */
            if (!key_down(-1)) {
                static const char shifted[] = "!\"#$%&'()=~|+*<>?{}";
                static const char plain[]   = "123456789-^\\;:,./[]";
                const char *p = strchr(shifted, c);
                if (p && c) return plain[p - shifted];
            }
        }
        return c;
    }
    if (key_down(-2))                  /* CTRL: run, stopping at anything interesting */
        return m & 0x1F;
    if (key_down(-1))                  /* SHIFT: run */
        return m - 'a' + 'A';
    if (locked)                        /* SHIFT LOCK: run, stopping at doorways etc. */
        return m & 0x1F;
    return m;
}

int be_getkey(int timeout_cs)
{
    beeb_file_progress = 0;            /* loading has finished once the game wants a key */
    be_flush();
    if (fq_head != fq_tail) {          /* rest of a function key's string */
        int c = (unsigned char)fqueue[fq_head];
        fq_head = (fq_head + 1) % (int)sizeof fqueue;
        return c;
    }
    if (timeout_cs < 0)
        return map_key(os_readc());
    int x = 0, y = 0;
    if (timeout_cs > 32767) timeout_cs = 32767;
    os_byte(129, timeout_cs & 0xFF, (timeout_cs >> 8) & 0xFF, &x, &y);   /* INKEY */
    if ((y & 0xFF) != 0)
        return -1;                     /* timed out */
    return map_key(x & 0xFF);
}

void be_flushinp(void)
{
    fq_head = fq_tail = 0;
    os_byte(15, 1, 0, 0, 0);           /* *FX 15,1: flush the keyboard buffer */
}

/*
 * be_glyph: decide how to draw position (y,x) of the screen.
 * Rogue draws every horizontal wall with '-'. Here we look along the wall to
 * its ends (the corners): if a '|' is below the corner it is a top wall, if a
 * '|' is above it is a bottom wall. Top walls are drawn at the bottom of their
 * character cell and bottom walls at the top, so rooms look snug and the
 * corners join the side walls. Floor dots ('.' next to floor or a wall) are
 * drawn in the middle of the cell. The message line (row 0) and status line
 * (bottom row) are left alone, as is anything that doesn't look like a room.
 */
static int ch_at(unsigned long **scr, int lines, int cols, int y, int x)
{
    if (y < 0 || y >= lines || x < 0 || x >= cols) return ' ';
    return (int)(scr[y][x] & 0xFF);
}

/* Is there ordinary text (two lower-case letters together) near (y,x) on this
 * row? The dungeon never contains lower case, so this tells help and inventory
 * text apart from the map. */
static int text_nearby(unsigned long **scr, int lines, int cols, int y, int x)
{
    for (int i = x - 8; i <= x + 8; i++) {
        int a = ch_at(scr, lines, cols, y, i), b = ch_at(scr, lines, cols, y, i + 1);
        if (a >= 'a' && a <= 'z' && b >= 'a' && b <= 'z')
            return 1;
    }
    return 0;
}

int be_glyph(unsigned long **scr, int lines, int cols, int y, int x)
{
    int c = ch_at(scr, lines, cols, y, x);
    if (y == 0 || y >= lines - 1)
        return c;

    if (c == '-') {
        int xs = x, xe = x;
        while (xs > 0 && (ch_at(scr, lines, cols, y, xs - 1) == '-' || ch_at(scr, lines, cols, y, xs - 1) == '+'))
            xs--;
        while (xe < cols - 1 && (ch_at(scr, lines, cols, y, xe + 1) == '-' || ch_at(scr, lines, cols, y, xe + 1) == '+'))
            xe++;
        int b1 = ch_at(scr, lines, cols, y + 1, xs), b2 = ch_at(scr, lines, cols, y + 1, xe);
        int a1 = ch_at(scr, lines, cols, y - 1, xs), a2 = ch_at(scr, lines, cols, y - 1, xe);
        int below = b1 == '|' || b2 == '|' || b1 == '+' || b2 == '+';   /* side wall or door */
        int above = a1 == '|' || a2 == '|' || a1 == '+' || a2 == '+';
        if (below && !above) {
            if (beeb_dos_look) return (x == xs) ? D_TL : (x == xe) ? D_TR : D_HWALL;
            return (x == xs) ? G_TL : (x == xe) ? G_TR : G_TOP;
        }
        if (above && !below) {
            if (beeb_dos_look) return (x == xs) ? D_BL : (x == xe) ? D_BR : D_HWALL;
            return (x == xs) ? G_BL : (x == xe) ? G_BR : G_BOT;
        }
        return c;
    }

    if (c == '.') {
        int l = ch_at(scr, lines, cols, y, x - 1);
        int r = ch_at(scr, lines, cols, y, x + 1);
        if (l == '.' || r == '.' || l == '|' || r == '|')
            return G_FLOOR;
        return c;
    }

    if (!beeb_dos_look || text_nearby(scr, lines, cols, y, x))
        return c;

    switch (c) {                       /* DOS look: pictures on the map */
    case '|': return D_VWALL;
    case '@': return D_PLAYER;
    case '*': return D_GOLD;
    case ':': return D_FOOD;
    case '!': return D_POTION;
    case '?': return D_SCROLL;
    case ')': return D_WEAPON;
    case ']': return D_ARMOUR;
    case '=': return D_RING;
    case '/': return D_WAND;
    case ',': return D_AMULET;
    case '%': return D_STAIRS;
    case '^': return D_TRAP;
    case '#': return D_PASSAGE;
    case '+': return D_DOOR;
    }
    return c;
}

/*
 * be_cell_colour: on the Pi screen, colour each thing on the map like the
 * IBM PC version of Rogue. Text (help, inventory) stays grey; the message
 * line is white and the status line yellow.
 */
int be_cell_colour(unsigned long **scr, int lines, int cols, int y, int x, int g)
{
    if (!beeb_pi_screen)
        return -1;
    int c = ch_at(scr, lines, cols, y, x);
    if (y == 0) return C_WHITE;
    if (y >= lines - 1) return C_YELLOW;
    if (c == ' ' || text_nearby(scr, lines, cols, y, x))
        return C_GREY;
    if (g == G_FLOOR) return C_GREEN;
    if ((g >= G_TOP && g <= G_BR) || g == D_HWALL || g == D_VWALL ||
        (g >= D_TL && g <= D_BR) || c == '|')
        return C_BROWN;
    switch (c) {
    case '+': return C_BROWN;          /* door */
    case '#': return C_GREY;           /* passage */
    case '@': return C_YELLOW;         /* you */
    case '*': return C_YELLOW;         /* gold */
    case ':': return C_LRED;           /* food */
    case '!': return C_LMAGENTA;       /* potion */
    case '?': return C_WHITE;          /* scroll */
    case ')': return C_LCYAN;          /* weapon */
    case ']': return C_CYAN;           /* armour */
    case '=': return C_LBLUE;          /* ring */
    case '/': return C_MAGENTA;        /* wand */
    case ',': return C_YELLOW;         /* amulet */
    case '%': return C_LGREEN;         /* stairs */
    case '^': return C_LRED;           /* trap */
    }
    if (c >= 'A' && c <= 'Z') return C_WHITE;   /* monsters */
    return C_GREY;
}
