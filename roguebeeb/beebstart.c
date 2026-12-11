/* beebstart.c - start-up screen for Rogue on the BBC Micro.
 * Choose Save mode or Hardcore, offer to restore a saved game, ask the
 * player's name, then start Rogue's own main().
 *
 * Save mode: saved game kept after loading (file ROGSAVE) - you can reload after dying.
 * Hardcore:  original Rogue rules (file ROGHARD) - loading a save deletes it.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "beeb_os.h"

extern int main(int argc, char **argv, char **envp);
extern char **environ;
extern int md_keep_saves;
extern int md_invincible;
extern int beeb_file_progress;
extern int beeb_dos_look;
extern int beeb_pi_screen;

char beeb_savename[8] = "ROGSAVE";

/* Function keys (see the printed key strip). [0..9] = f0-f9, [10..19] = SHIFT+f0-f9 */
extern const char *beeb_fkeys[20];
static const char *const rogue_fkeys[20] = {
    "i",     /* f0  inventory          */
    "10s",   /* f1  search 10 times    */
    "20.",   /* f2  rest 20 turns      */
    "e",     /* f3  eat                */
    "q",     /* f4  quaff a potion     */
    "r",     /* f5  read a scroll      */
    "w",     /* f6  wield a weapon     */
    "t",     /* f7  throw              */
    ">",     /* f8  go down the stairs */
    "S",     /* f9  save the game      */
    "?",     /* SHIFT f0  help                  */
    "s",     /* SHIFT f1  search once           */
    ".",     /* SHIFT f2  rest once             */
    "W",     /* SHIFT f3  wear armour           */
    "P",     /* SHIFT f4  put on a ring         */
    "p",     /* SHIFT f5  zap a wand            */
    "d",     /* SHIFT f6  drop                  */
    ",",     /* SHIFT f7  pick up               */
    "#",     /* SHIFT f8  identify a symbol     */
    "\x10", /* SHIFT f9  repeat last message (CTRL+P) */
};

static void say(const char *s)
{
    while (*s) {
        if (*s == '\n') os_writec('\r');
        os_writec((unsigned char)*s++);
    }
}

static int file_exists(const char *name)
{
    int h = os_find(OPEN_IN, name);
    if (h == 0) return 0;
    os_close(h);
    return 1;
}

static int ask_key(const char *allowed)
{
    for (;;) {
        int c = toupper(os_readc());
        if (strchr(allowed, c)) {
            os_writec(c);
            say("\n");
            return c;
        }
    }
}

static void read_name(char *buf, int max)
{
    int len = 0;
    for (;;) {
        int c = os_readc();
        if (c == 13) break;
        if ((c == 127 || c == 8) && len > 0) {
            len--;
            say("\b \b");
        } else if (c >= 32 && c < 127 && c != ',' && len < max - 1) {
            buf[len++] = (char)c;
            os_writec(c);
        }
    }
    buf[len] = 0;
    say("\n");
}

void beeb_start(void)
{
    static char *argv[3] = { "rogue", 0, 0 };
    int argc = 1;

    for (int i = 0; i < 20; i++)
        beeb_fkeys[i] = rogue_fkeys[i];

    os_byte(229, 1, 0, 0, 0);              /* Escape key = plain key while we ask */
    vdu(22); vdu(0);                       /* MODE 0 */

    /* every line must stay under 80 characters, or MODE 0 wraps it */
    say("\n\n");
    say("    ROGUE: Exploring the Dungeons of Doom   (Rogue 5.4.4)\n");
    say("    by Michael Toy, Ken Arnold and Glenn Wichman\n\n");
    say("    BBC Micro version for the PiTubeDirect Native ARM co-processor\n\n\n");
    say("    S  Save mode  - saved games are kept, so you can reload after dying\n");
    say("    H  Hardcore   - original rules: one life, a save is deleted when loaded\n");
    say("    I  Invincible - cheat: a ring of invincibility, saves kept, no Top Ten\n\n");
    say("    Which? ");

    int mode = ask_key("SHI");
    if (mode == 'H') {
        md_keep_saves = 0;
        strcpy(beeb_savename, "ROGHARD");
    } else if (mode == 'I') {
        md_keep_saves = 1;
        md_invincible = 1;
        strcpy(beeb_savename, "ROGCHT");
    } else {
        md_keep_saves = 1;
        strcpy(beeb_savename, "ROGSAVE");
    }

    say("\n    U  Unix look - letters and symbols, as on the original\n");
    say("    D  DOS look  - smiley face, item pictures and double-line walls\n\n");
    say("    Which? ");
    beeb_dos_look = (ask_key("UD") == 'D');

    say("\n    B  BBC Micro screen\n");
    say("    P  Raspberry Pi HDMI screen, in colour (needs vdu=1 in cmdline.txt)\n\n");
    say("    Which? ");
    beeb_pi_screen = (ask_key("BP") == 'P');

    if (file_exists(beeb_savename)) {
        say("\n    There is a saved game. R = restore it, N = new game? ");
        if (ask_key("RN") == 'R') {
            argv[1] = beeb_savename;
            argc = 2;
            say("\n    Loading the saved game - please wait\n");
            beeb_file_progress = 1;     /* a dot for every 1K read */
        }
    }

    if (argc == 1) {
        static char opts[64];
        char name[20];
        say("\n    What is your name? (Return for Rodney) ");
        read_name(name, sizeof name);
        if (name[0])
            snprintf(opts, sizeof opts, "passgo,name=%s", name);
        else
            snprintf(opts, sizeof opts, "passgo");
        setenv("ROGUEOPTS", opts, 1);
    }

    say("\n");
    exit(main(argc, argv, environ));
}
