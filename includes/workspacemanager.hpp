#pragma once

#include <cstddef>
#include <ncurses.h>
#include <string>
#include <vector>

enum class WorkspaceId {
    Grid = 0,
    Split = 1,
    Storage = 2
};

struct SystemStats {
    double load1 = 0.0;
    double load5 = 0.0;
    double load15 = 0.0;
    long uptime_sec = 0;
    long mem_total_kb = 0;
    long mem_avail_kb = 0;
    long swap_total_kb = 0;
    long swap_free_kb = 0;
    std::string mount_path = "/";
    double disk_total_gb = 0.0;
    double disk_free_gb = 0.0;
    double disk_used_pct = 0.0;
};

struct WorkspaceConfig {
    WorkspaceId id = WorkspaceId::Grid;
    std::string name;
    int top_bar_height = 4;
    double split_ratio = 0.45;
    bool show_borders = true;
    bool dirty = true;
    std::vector<WINDOW*> windows;
    int terminalH = 8;
};

class WorkspaceManager {
public:
    WorkspaceManager();
    ~WorkspaceManager();

    WorkspaceManager(const WorkspaceManager&) = delete;
    WorkspaceManager& operator=(const WorkspaceManager&) = delete;

    void nextWorkspace();
    void prevWorkspace();
    void refreshStats();
    void handleResize();
    void draw();

private:
    std::vector<WorkspaceConfig> workspaces_;
    std::size_t active_index_ = 0;
    SystemStats stats_;

    void createWindows();
    void destroyWindows();
    void clearAndBox(WINDOW* win, bool border);
    void drawTopBar(WINDOW* win, const WorkspaceConfig& ws);
    void drawGridWorkspace(WorkspaceConfig& ws);
    void drawSplitWorkspace(WorkspaceConfig& ws);
    void drawStorageWorkspace(WorkspaceConfig& ws);
};