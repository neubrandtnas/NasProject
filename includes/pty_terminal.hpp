#pragma once

#include <ncurses.h>
#include <fcntl.h>
#include <pty.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

class PtyTerminal {
public:
    PtyTerminal() = default;
    ~PtyTerminal() { stop(); }

    PtyTerminal(const PtyTerminal&) = delete;
    PtyTerminal& operator=(const PtyTerminal&) = delete;

    bool isRunning() const {
        return master_fd_ >= 0;
    }

    bool start(int rows, int cols) {
        stop();

        struct winsize ws {};
        ws.ws_row = static_cast<unsigned short>(std::max(1, rows));
        ws.ws_col = static_cast<unsigned short>(std::max(1, cols));

        int slave_fd = -1;
        if (openpty(&master_fd_, &slave_fd, nullptr, nullptr, &ws) != 0) {
            return false;
        }

        pid_ = fork();
        if (pid_ < 0) {
            close(slave_fd);
            close(master_fd_);
            master_fd_ = -1;
            return false;
        }

        if (pid_ == 0) {
            setsid();
            ioctl(slave_fd, TIOCSCTTY, 0);
            dup2(slave_fd, STDIN_FILENO);
            dup2(slave_fd, STDOUT_FILENO);
            dup2(slave_fd, STDERR_FILENO);

            if (slave_fd > STDERR_FILENO) {
                close(slave_fd);
            }
            if (master_fd_ >= 0) {
                close(master_fd_);
            }

            setenv("TERM", "xterm-256color", 1);
            const char* shell = std::getenv("SHELL");
            if (!shell || *shell == '\0') {
                shell = "/bin/sh";
            }
            char* const args[] = {const_cast<char*>(shell), nullptr};
            execvp(shell, args);
            _exit(127);
        }

        close(slave_fd);

        int flags = fcntl(master_fd_, F_GETFL, 0);
        if (flags >= 0) {
            fcntl(master_fd_, F_SETFL, flags | O_NONBLOCK);
        }
        return true;
    }

    void stop() {
        if (master_fd_ >= 0) {
            close(master_fd_);
            master_fd_ = -1;
        }
        if (pid_ > 0) {
            int status = 0;
            waitpid(pid_, &status, WNOHANG);
            pid_ = -1;
        }
    }

    void resize(int rows, int cols) {
        if (master_fd_ < 0) {
            return;
        }
        struct winsize ws {};
        ws.ws_row = static_cast<unsigned short>(std::max(1, rows));
        ws.ws_col = static_cast<unsigned short>(std::max(1, cols));
        ioctl(master_fd_, TIOCSWINSZ, &ws);
    }

    bool pollOutput() {
        if (master_fd_ < 0) {
            return false;
        }
        char buf[1024];
        bool changed = false;

        while (true) {
            ssize_t n = read(master_fd_, buf, sizeof(buf));
            if (n > 0) {
                buffer_.append(buf, static_cast<std::size_t>(n));
                if (buffer_.size() > 16384) {
                    buffer_.erase(0, buffer_.size() - 16384);
                }
                changed = true;
            } else {
                break;
            }
        }
        return changed;
    }

    void sendInput(const char* data, std::size_t len) {
        if (master_fd_ >= 0 && data != nullptr && len > 0) {
            write(master_fd_, data, len);
        }
    }

    void renderInto(WINDOW* win, bool bordered) {
        if (win == nullptr) {
            return;
        }
        werase(win);
        if (bordered) {
            box(win, 0, 0);
        }

        int h = getmaxy(win);
        int w = getmaxx(win);
        int pad = bordered ? 1 : 0;
        int inner_h = std::max(1, h - 2 * pad);
        int inner_w = std::max(1, w - 2 * pad);

        std::vector<std::string> lines;
        lines.emplace_back();
        for (char c : buffer_) {
            if (c == '\r') {
                lines.back().clear();
            } else if (c == '\n') {
                lines.emplace_back();
            } else if (c == '\b' || c == 127) {
                if (!lines.back().empty()) {
                    lines.back().pop_back();
                }
            } else if (static_cast<unsigned char>(c) >= 32 || c == '\t') {
                lines.back().push_back(c);
            }
        }

        int start_line = std::max(0, static_cast<int>(lines.size()) - inner_h);
        for (int i = 0; i < inner_h && (start_line + i) < static_cast<int>(lines.size()); ++i) {
            const std::string& s = lines[static_cast<std::size_t>(start_line + i)];
            int print_len = std::min(inner_w, static_cast<int>(s.size()));
            mvwaddnstr(win, pad + i, pad, s.c_str(), print_len);
        }

        wrefresh(win);
    }

private:
    int master_fd_ = -1;
    pid_t pid_ = -1;
    std::string buffer_;
};