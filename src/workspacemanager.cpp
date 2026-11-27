#include "workspacemanager.hpp"

#include <algorithm>

WorkspaceManager::WorkspaceManager() {
    workspaces_.push_back(WorkspaceConfig{
        WorkspaceId::Grid, "FourGrid", 4, 0.5, true, true, {}});
    workspaces_.push_back(WorkspaceConfig{
        WorkspaceId::Split, "Half", 4, 0.45, true, true, {}});
    workspaces_.push_back(WorkspaceConfig{
        WorkspaceId::Storage, "Storage", 4, 0.5, true, true, {}});

    createWindows();
}

WorkspaceManager::~WorkspaceManager() {
    destroyWindows();
}

void WorkspaceManager::createBottomTerminal(int rows, int cols) {
    destroyBottomTerminal();
    if (!show_terminal_ || rows < 6 || cols < 10) {
        return;
    }

    int h = std::clamp(term_height_, 4, std::max(4, rows / 2));
    int y = rows - h;
    term_win_ = newwin(h, cols, y, 0);

    int inner_h = std::max(1, h - 2); // box keret miatt
    int inner_w = std::max(1, cols - 2);

    if (!term_.isRunning()) {
        term_.start(inner_h, inner_w);
    } else {
        term_.resize(inner_h, inner_w);
    }
}

void WorkspaceManager::destroyBottomTerminal() {
    if (term_win_ != nullptr) {
        delwin(term_win_);
        term_win_ = nullptr;
    }
}

void WorkspaceManager::createWindows() {
    int rows = 0;
    int cols = 0;
    getmaxyx(stdscr, rows, cols);

    int reserved_bottom = 0;
    if (show_terminal_ && rows >= 8) {
        reserved_bottom = std::clamp(term_height_, 4, std::max(4, rows / 2));
    }

    int avail_h = std::max(5, rows - reserved_bottom);

    for (auto& ws : workspaces_) {
        ws.windows.clear();
        int top_h = std::clamp(ws.top_bar_height, 3, std::max(3, avail_h - 2));
        int body_h = std::max(2, avail_h - top_h);

        ws.windows.push_back(newwin(top_h, cols, 0, 0));

        if (ws.id == WorkspaceId::Grid) {
            int half_h = body_h / 2;
            int bot_h = body_h - half_h;
            int left_w = cols / 2;
            int right_w = cols - left_w;

            ws.windows.push_back(newwin(half_h, left_w, top_h, 0));
            ws.windows.push_back(newwin(half_h, right_w, top_h, left_w));
            ws.windows.push_back(newwin(bot_h, left_w, top_h + half_h, 0));
            ws.windows.push_back(newwin(bot_h, right_w, top_h + half_h, left_w));
        } else if (ws.id == WorkspaceId::Split) {
            int left_w = std::clamp(static_cast<int>(cols * ws.split_ratio), 10, std::max(10, cols - 10));
            int right_w = std::max(1, cols - left_w);

            ws.windows.push_back(newwin(body_h, left_w, top_h, 0));
            ws.windows.push_back(newwin(body_h, right_w, top_h, left_w));
        } else if (ws.id == WorkspaceId::Storage) {
            int upper_h = std::max(3, (body_h * 2) / 3);
            int lower_h = std::max(2, body_h - upper_h);

            ws.windows.push_back(newwin(upper_h, cols, top_h, 0));
            ws.windows.push_back(newwin(lower_h, cols, top_h + upper_h, 0));
        }

        ws.dirty = true;
    }

    createBottomTerminal(rows, cols);
}

void WorkspaceManager::destroyWindows() {
    destroyBottomTerminal();
    for (auto& ws : workspaces_) {
        for (WINDOW* win : ws.windows) {
            if (win != nullptr) {
                delwin(win);
            }
        }
        ws.windows.clear();
    }
}

void WorkspaceManager::clearAndBox(WINDOW* win, bool border) {
    if (win == nullptr) {
        return;
    }
    werase(win);
    if (border) {
        box(win, 0, 0);
    }
}

void WorkspaceManager::nextWorkspace() {
    if (workspaces_.empty()) {
        return;
    }
    active_index_ = (active_index_ + 1) % workspaces_.size();
    workspaces_[active_index_].dirty = true;
}

void WorkspaceManager::prevWorkspace() {
    if (workspaces_.empty()) {
        return;
    }
    active_index_ = (active_index_ + workspaces_.size() - 1) % workspaces_.size();
    workspaces_[active_index_].dirty = true;
}

void WorkspaceManager::toggleTerminalVisible() {
    show_terminal_ = !show_terminal_;
    if (!show_terminal_) {
        term_focus_ = false;
    }
    destroyWindows();
    createWindows();
}

void WorkspaceManager::toggleTerminalFocus() {
    if (!show_terminal_) {
        return;
    }
    term_focus_ = !term_focus_;
    if (!workspaces_.empty()) {
        workspaces_[active_index_].dirty = true;
    }
}

void WorkspaceManager::sendToTerminal(int ch) {
    if (!show_terminal_ || !term_.isRunning()) {
        return;
    }
    if (ch == KEY_ENTER || ch == '\n' || ch == '\r') {
        char nl = '\n';
        term_.sendInput(&nl, 1);
    } else if (ch == KEY_BACKSPACE || ch == 127) {
        char bs = 127;
        term_.sendInput(&bs, 1);
    } else if (ch >= 0 && ch <= 255) {
        char c = static_cast<char>(ch);
        term_.sendInput(&c, 1);
    }
}

void WorkspaceManager::pollTerminal() {
    if (!show_terminal_) {
        return;
    }
    if (term_.pollOutput() && term_win_ != nullptr) {
        term_.renderInto(term_win_, true);
    }
}

void WorkspaceManager::handleResize() {
    destroyWindows();
    createWindows();
}

void WorkspaceManager::drawTopBar(WINDOW* win, const WorkspaceConfig& ws) {
    mvwprintw(win, 1, 2, "NasProject | Oldal %zu/%zu: %s | Term: %s | Fokus: %s",
              active_index_ + 1,
              workspaces_.size(),
              ws.name.c_str(),
              show_terminal_ ? "LATSZIK" : "REJTVE",
              isTerminalFocused() ? "TERMINAL" : "OLDAL");
    mvwprintw(win, 2, 2, "TAB/n/p: oldal | F3: term ki/be | F2: term fokus | q: kilepes");

    int top_bar_w = getmaxx(win);
    mvwprintw(win, 2, top_bar_w / 2, "Verzio: beta");
}

void WorkspaceManager::drawGridWorkspace(WorkspaceConfig& ws) {
    if (ws.windows.size() < 5) {
        return;
    }
    for (WINDOW* win : ws.windows) {
        clearAndBox(win, ws.show_borders);
    }

    drawTopBar(ws.windows[0], ws);

    mvwprintw(ws.windows[1], 1, 2, "Ablak 1 (bal felso)");
    mvwprintw(ws.windows[2], 1, 2, "Ablak 2 (jobb felso)");
    mvwprintw(ws.windows[3], 1, 2, "Ablak 3 (bal also)");
    mvwprintw(ws.windows[4], 1, 2, "Ablak 4 (jobb also)");

    for (WINDOW* win : ws.windows) {
        wrefresh(win);
    }
    ws.dirty = false;
}

void WorkspaceManager::drawSplitWorkspace(WorkspaceConfig& ws) {
    if (ws.windows.size() < 3) {
        return;
    }
    for (WINDOW* win : ws.windows) {
        clearAndBox(win, ws.show_borders);
    }

    drawTopBar(ws.windows[0], ws);

    mvwprintw(ws.windows[1], 1, 2, "Bal panel");
    mvwprintw(ws.windows[2], 1, 2, "Jobb panel");

    for (WINDOW* win : ws.windows) {
        wrefresh(win);
    }
    ws.dirty = false;
}

void WorkspaceManager::drawStorageWorkspace(WorkspaceConfig& ws) {
    if (ws.windows.size() < 3) {
        return;
    }
    for (WINDOW* win : ws.windows) {
        clearAndBox(win, ws.show_borders);
    }

    drawTopBar(ws.windows[0], ws);

    mvwprintw(ws.windows[1], 1, 2, "Felso tarhely ablak");
    mvwprintw(ws.windows[2], 1, 2, "Also tarhely ablak");

    for (WINDOW* win : ws.windows) {
        wrefresh(win);
    }
    ws.dirty = false;
}

void WorkspaceManager::draw() {
    if (!workspaces_.empty()) {
        WorkspaceConfig& current = workspaces_[active_index_];
        if (current.dirty) {
            switch (current.id) {
                case WorkspaceId::Grid:
                    drawGridWorkspace(current);
                    break;
                case WorkspaceId::Split:
                    drawSplitWorkspace(current);
                    break;
                case WorkspaceId::Storage:
                    drawStorageWorkspace(current);
                    break;
            }
        }
    }

    if (show_terminal_ && term_win_ != nullptr) {
        term_.renderInto(term_win_, true);
    }
}