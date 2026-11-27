#pragma once

#include "pty_terminal.hpp"

#include <cstddef>
#include <ncurses.h>
#include <string>
#include <vector>

enum class WorkspaceId {
    Grid = 0,
    Split = 1,
    Storage = 2
};

struct WorkspaceConfig {
    WorkspaceId id = WorkspaceId::Grid;
    std::string name;
    int top_bar_height = 4;
    double split_ratio = 0.45;
    bool show_borders = true;
    bool dirty = true;
    std::vector<WINDOW*> windows;
};

class WorkspaceManager {
public:
    WorkspaceManager();
    ~WorkspaceManager();

    WorkspaceManager(const WorkspaceManager&) = delete;
    WorkspaceManager& operator=(const WorkspaceManager&) = delete;

    void nextWorkspace();
    void prevWorkspace();
    void handleResize();
    void draw();

    void toggleTerminalVisible();
    bool isTerminalVisible() const { return show_terminal_; }

    void toggleTerminalFocus();
    bool isTerminalFocused() const { return term_focus_ && show_terminal_; }

    void sendToTerminal(int ch);
    void pollTerminal();

private:
    std::vector<WorkspaceConfig> workspaces_;
    std::size_t active_index_ = 0;

    WINDOW* term_win_ = nullptr;
    PtyTerminal term_;
    bool show_terminal_ = true;
    int term_height_ = 8;
    bool term_focus_ = false;

    void createWindows();
    void destroyWindows();
    void createBottomTerminal(int rows, int cols);
    void destroyBottomTerminal();
    void clearAndBox(WINDOW* win, bool border);
    void drawTopBar(WINDOW* win, const WorkspaceConfig& ws);
    void drawGridWorkspace(WorkspaceConfig& ws);
    void drawSplitWorkspace(WorkspaceConfig& ws);
    void drawStorageWorkspace(WorkspaceConfig& ws);
};