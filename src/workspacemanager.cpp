#include "workspacemanager.hpp"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <sys/statvfs.h>

namespace {

SystemStats readSystemStats(const std::string& mount_path) {
    SystemStats s;
    s.mount_path = mount_path;

    std::ifstream load_file("/proc/loadavg");
    if (load_file.is_open()) {
        load_file >> s.load1 >> s.load5 >> s.load15;
    }

    std::ifstream uptime_file("/proc/uptime");
    if (uptime_file.is_open()) {
        double up = 0.0;
        uptime_file >> up;
        s.uptime_sec = static_cast<long>(up);
    }

    std::ifstream mem_file("/proc/meminfo");
    if (mem_file.is_open()) {
        std::string line;
        while (std::getline(mem_file, line)) {
            std::istringstream iss(line);
            std::string key;
            long val = 0;
            iss >> key >> val;
            if (key == "MemTotal:") {
                s.mem_total_kb = val;
            } else if (key == "MemAvailable:") {
                s.mem_avail_kb = val;
            } else if (key == "SwapTotal:") {
                s.swap_total_kb = val;
            } else if (key == "SwapFree:") {
                s.swap_free_kb = val;
            }
        }
    }

    struct statvfs vfs {};
    if (statvfs(mount_path.c_str(), &vfs) == 0) {
        const double block_size = static_cast<double>(vfs.f_frsize);
        const double total_bytes = static_cast<double>(vfs.f_blocks) * block_size;
        const double free_bytes = static_cast<double>(vfs.f_bavail) * block_size;
        const double used_bytes = std::max(0.0, total_bytes - free_bytes);

        constexpr double gib = 1024.0 * 1024.0 * 1024.0;
        s.disk_total_gb = total_bytes / gib;
        s.disk_free_gb = free_bytes / gib;
        s.disk_used_pct = (total_bytes > 0.0) ? (used_bytes / total_bytes) * 100.0 : 0.0;
    }

    return s;
}

} // namespace

WorkspaceManager::WorkspaceManager() {
    workspaces_.push_back(WorkspaceConfig{
        WorkspaceId::Grid, "FourGrid", 4, 0.5, true, true, {}});
    workspaces_.push_back(WorkspaceConfig{
        WorkspaceId::Split, "Half", 4, 0.45, true, true, {}});
    workspaces_.push_back(WorkspaceConfig{
        WorkspaceId::Storage, "Storage", 4, 0.5, true, true, {}});

    stats_ = readSystemStats("/");
    createWindows();
}

WorkspaceManager::~WorkspaceManager() {
    destroyWindows();
}

void WorkspaceManager::createWindows() {
    int rows = 0;
    int cols = 0;
    getmaxyx(stdscr, rows, cols);

    for (auto& ws : workspaces_) {
        ws.windows.clear();
        int top_h = std::clamp(ws.top_bar_height, 3, std::max(3, rows - 2));
        int body_h = std::max(2, rows - top_h);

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
}

void WorkspaceManager::destroyWindows() {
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

void WorkspaceManager::refreshStats() {
    stats_ = readSystemStats("/");
    if (!workspaces_.empty()) {
        workspaces_[active_index_].dirty = true;
    }
}

void WorkspaceManager::handleResize() {
    destroyWindows();
    createWindows();
}

void WorkspaceManager::drawTopBar(WINDOW* win, const WorkspaceConfig& ws) {
    long days = stats_.uptime_sec / 86400;
    long hours = (stats_.uptime_sec % 86400) / 3600;
    long mins = (stats_.uptime_sec % 3600) / 60;

    mvwprintw(win, 1, 2, "NasProject | Oldal %zu/%zu: %s | Uptime: %ldd %ldh %ldm",
              active_index_ + 1, workspaces_.size(), ws.name.c_str(), days, hours, mins);
    mvwprintw(win, 2, 2, "TAB/n/p: lapozas | r: frissites | q: kilepes");
    int topBarW;
    topBarW = getmaxx(win);
    mvwprintw(win, 2, topBarW/2, "Verzio: beta");
}

void WorkspaceManager::drawGridWorkspace(WorkspaceConfig& ws) {
    if (ws.windows.size() < 5) {
        return;
    }
    for (WINDOW* win : ws.windows) {
        clearAndBox(win, ws.show_borders);
    }

    drawTopBar(ws.windows[0], ws);

    long mem_used_mb = (stats_.mem_total_kb - stats_.mem_avail_kb) / 1024;
    long mem_total_mb = stats_.mem_total_kb / 1024;
    mvwprintw(ws.windows[1], 1, 2, "RAM");
    mvwprintw(ws.windows[1], 2, 2, "Hasznalt: %ld / %ld MB", mem_used_mb, mem_total_mb);

    mvwprintw(ws.windows[2], 1, 2, "CPU Terheles");
    mvwprintw(ws.windows[2], 2, 2, "1m: %.2f | 5m: %.2f | 15m: %.2f",
              stats_.load1, stats_.load5, stats_.load15);

    mvwprintw(ws.windows[3], 1, 2, "Tarhely (%s)", stats_.mount_path.c_str());
    mvwprintw(ws.windows[3], 2, 2, "Szabad: %.1f / %.1f GB (%.1f%%)",
              stats_.disk_free_gb, stats_.disk_total_gb, stats_.disk_used_pct);

    long swap_used_mb = (stats_.swap_total_kb - stats_.swap_free_kb) / 1024;
    long swap_total_mb = stats_.swap_total_kb / 1024;
    mvwprintw(ws.windows[4], 1, 2, "Swap & Allapot");
    mvwprintw(ws.windows[4], 2, 2, "Swap: %ld / %ld MB", swap_used_mb, swap_total_mb);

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

    long mem_used_mb = (stats_.mem_total_kb - stats_.mem_avail_kb) / 1024;
    long mem_total_mb = stats_.mem_total_kb / 1024;
    mvwprintw(ws.windows[1], 1, 2, "Rendszer osszefoglalo");
    mvwprintw(ws.windows[1], 3, 2, "RAM: %ld / %ld MB", mem_used_mb, mem_total_mb);
    mvwprintw(ws.windows[1], 4, 2, "Load: %.2f %.2f %.2f", stats_.load1, stats_.load5, stats_.load15);
    mvwprintw(ws.windows[1], 5, 2, "Disk (%s): %.1f%% foglalt", stats_.mount_path.c_str(), stats_.disk_used_pct);

    mvwprintw(ws.windows[2], 1, 2, "NAS Szolgaltatasok / Naplo");
    mvwprintw(ws.windows[2], 3, 2, "[OK] SMB / Samba megosztas");
    mvwprintw(ws.windows[2], 4, 2, "[OK] SSH / SFTP hozzaferes");
    mvwprintw(ws.windows[2], 5, 2, "[--] SMART / RAID ellenorzes (kovetkezo lepes)");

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

    mvwprintw(ws.windows[1], 1, 2, "Kotet reszletek (%s)", stats_.mount_path.c_str());
    mvwprintw(ws.windows[1], 3, 2, "Teljes kapacitas : %.2f GB", stats_.disk_total_gb);
    mvwprintw(ws.windows[1], 4, 2, "Szabad terulet   : %.2f GB", stats_.disk_free_gb);
    mvwprintw(ws.windows[1], 5, 2, "Foglaltsag       : %.1f%%", stats_.disk_used_pct);

    mvwprintw(ws.windows[2], 1, 2, "Kovetkezo NAS modulok: /proc/net/dev halozat, /proc/mounts, SMART");

    for (WINDOW* win : ws.windows) {
        wrefresh(win);
    }
    ws.dirty = false;
}

void WorkspaceManager::draw() {
    if (workspaces_.empty()) {
        return;
    }

    WorkspaceConfig& current = workspaces_[active_index_];
    if (!current.dirty) {
        return;
    }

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