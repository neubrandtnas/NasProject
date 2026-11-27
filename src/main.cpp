#include "workspacemanager.hpp"

#include <ncurses.h>

int main() {
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);
    timeout(1000); // 1 masodperces frissitesi lehetoseg a getch() mellett

    refresh();
    WorkspaceManager wm;
    wm.draw();

    int ch = 0;
    while ((ch = getch()) != 'q') {
        if (ch == KEY_F(3)) {
            wm.toggleTerminalVisible();
            continue;
        }
        if (ch == KEY_F(2)) {
            wm.toggleTerminalFocus();
            continue;
        }
        if (wm.isTerminalFocused()) {
            wm.sendToTerminal(ch);
            continue;
        }
        switch (ch) {
            case '\t':
            case 'n':
            case KEY_RIGHT:
                wm.nextWorkspace();
                break;
            case 'p':
            case KEY_LEFT:
                wm.prevWorkspace();
                break;
            
            case 'r':
            case ERR: // timeout: frissiti a meresi adatokat
                break;
            case KEY_RESIZE:
                wm.handleResize();
                break;
            default:
                break;
        }
        wm.draw();
    }

    endwin();
    return 0;
}