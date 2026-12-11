/* keytest.c - shows exactly what Rogue receives for each key press on the Beeb.
 * Press keys to see their codes; press ESCAPE to finish.
 */
#include "curses.h"
#include "beeb_os.h"

int main(void)
{
    initscr();
    noecho();
    raw();
    mvaddstr(0, 0, "Key test: press keys to see the code Rogue receives. ESCAPE to finish.");
    int row = 2;
    for (;;) {
        refresh();
        int c = getch();
        int kbd = 0;
        os_byte(202, 0, 255, &kbd, 0);              /* keyboard status byte */
        if (row > 22) {
            for (int y = 2; y <= 22; y++) { move(y, 0); clrtoeol(); }
            row = 2;
        }
        mvprintw(row++, 0, "code %3d  char '%c'   keyboard status &%02X  (CAPS LOCK %s, SHIFT LOCK %s)",
                 c, (c >= 32 && c < 127) ? c : '?', kbd & 0xFF,
                 (kbd & 0x10) ? "off" : "on", (kbd & 0x20) ? "off" : "on");
        if (c == 27) break;
    }
    endwin();
    return 0;
}
