/* cursestest.c - a tiny Rogue-like room to test beebcurses on the PC and the Beeb.
 * Move the @ with h j k l (or the cursor keys on the Beeb). i = inventory window,
 * q = quit.
 */
#include <string.h>
#include "curses.h"

static void draw_room(int top, int left, int h, int w)
{
    for (int x = left; x < left + w; x++) {
        mvaddch(top, x, '-');
        mvaddch(top + h - 1, x, '-');
    }
    for (int y = top + 1; y < top + h - 1; y++) {
        mvaddch(y, left, '|');
        mvaddch(y, left + w - 1, '|');
        for (int x = left + 1; x < left + w - 1; x++)
            mvaddch(y, x, '.');
    }
    mvaddch(top + 2, left + 5, '*');
    mvaddch(top + 4, left + 20, '!');
    mvaddch(top + 6, left + 30, '%');
    mvaddch(top + h - 1, left + 12, '+');
}

static void status(int moves)
{
    move(23, 0);
    clrtoeol();
    standout();
    printw("Level: 1  Gold: 0  Hp: 12(12)  Moves: %d", moves);
    standend();
}

int main(void)
{
    initscr();
    noecho();
    raw();

    int top = 5, left = 15, h = 10, w = 40;
    draw_room(top, left, h, w);
    mvaddstr(0, 0, "beebcurses test - move with hjkl, i = inventory, q = quit");

    WINDOW *hw = newwin(LINES, COLS, 0, 0);
    int py = top + 3, px = left + 10, moves = 0;
    chtype under = mvinch(py, px);

    for (;;) {
        mvaddch(py, px, '@');
        status(moves);
        move(py, px);
        refresh();

        int c = getch();
        if (c == 'q') break;
        if (c == 'i') {
            werase(hw);
            mvwaddstr(hw, 0, 0, "You are carrying:");
            mvwaddstr(hw, 2, 2, "a) some food");
            mvwaddstr(hw, 3, 2, "b) +1 ring mail [protection 4]");
            mvwaddstr(hw, 4, 2, "c) a +1,+1 mace in hand");
            mvwaddstr(hw, 6, 0, "--Press any key to continue--");
            wrefresh(hw);
            wgetch(hw);
            clearok(curscr, TRUE);
            touchwin(stdscr);
            continue;
        }
        int ny = py, nx = px;
        if (c == 'h') nx--;
        if (c == 'l') nx++;
        if (c == 'k') ny--;
        if (c == 'j') ny++;
        if (ny == py && nx == px) continue;     /* not a movement key */
        chtype there = mvinch(ny, nx) & A_CHARTEXT;
        if (there == '-' || there == '|' || there == ' ') {
            mvaddstr(0, 0, "Ouch, a wall!");
            clrtoeol();
            continue;
        }
        mvaddch(py, px, under);
        py = ny; px = nx;
        under = mvinch(py, px);
        moves++;
        move(0, 0);
        clrtoeol();
    }

    endwin();
    printf("beebcurses test finished after %d moves.\n", moves);
    return 0;
}
