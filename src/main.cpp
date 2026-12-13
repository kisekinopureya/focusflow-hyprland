#include "dbus_client.hpp"

#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

namespace {

struct WindowState {
    std::string class_name;
    std::string title;
    std::string id;
};

std::string trim_lower(std::string_view sv) {
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front()))) {
        sv.remove_prefix(1);
    }
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.back()))) {
        sv.remove_suffix(1);
    }
    std::string out(sv);
    for (char& ch : out) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return out;
}

bool is_focusflow_window(std::string_view resource_class) {
    return trim_lower(resource_class) == "focusflow";
}

int read_delay_ms(int fallback_ms = 500) {
    const char* env = std::getenv("FOCUSFLOW_DELAY_MS");
    if (!env || *env == '\0') {
        return fallback_ms;
    }
    char* end = nullptr;
    long val = std::strtol(env, &end, 10);
    if (end == env || *end != '\0' || val < 0 || val > 60000) {
        return fallback_ms;
    }
    return static_cast<int>(val);
}

std::optional<std::string> get_socket2_path() {
    const char* runtime_dir = std::getenv("XDG_RUNTIME_DIR");
    const char* his = std::getenv("HYPRLAND_INSTANCE_SIGNATURE");
    if (!runtime_dir || *runtime_dir == '\0' || !his || *his == '\0') {
        return std::nullopt;
    }
    return std::string(runtime_dir) + "/hypr/" + his + "/.socket2.sock";
}

int connect_unix_socket(const std::string& path) {
    int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        std::perror("socket");
        return -1;
    }

    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    if (path.size() >= sizeof(addr.sun_path)) {
        std::cerr << "Socket path too long: " << path << "\n";
        ::close(fd);
        return -1;
    }
    std::strncpy(addr.sun_path, path.c_str(), sizeof(addr.sun_path) - 1);

    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        std::perror("connect");
        ::close(fd);
        return -1;
    }
    return fd;
}

void flush_pending(DbusClient& dbus,
                   const WindowState& pending,
                   std::string& last_window) {
    if (pending.class_name.empty() && pending.title.empty()) {
        if (!last_window.empty()) {
            dbus.update_active_window("", "", "");
            last_window.clear();
        }
        return;
    }

    if (pending.id == last_window) {
        return;
    }

    if (!is_focusflow_window(pending.class_name)) {
        dbus.update_active_window(pending.class_name, pending.title, pending.id);
    }

    last_window = pending.id;
}

void handle_event_line(std::string_view line,
                       bool& has_pending,
                       WindowState& pending,
                       std::chrono::steady_clock::time_point& deadline,
                       int delay_ms) {
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) {
        line.remove_suffix(1);
    }
    if (line.empty()) {
        return;
    }

    auto sep = line.find(">>");
    if (sep == std::string_view::npos) {
        return;
    }

    std::string_view event = line.substr(0, sep);
    std::string_view data  = line.substr(sep + 2);

    if (event == "activewindow") {
        auto comma = data.find(',');
        std::string cls = (comma == std::string_view::npos)
                              ? std::string(data)
                              : std::string(data.substr(0, comma));
        std::string title = (comma == std::string_view::npos)
                                ? std::string{}
                                : std::string(data.substr(comma + 1));

        std::string id = (cls.empty() && title.empty())
                             ? std::string{}
                             : (cls + "|" + title);

        pending = WindowState{std::move(cls), std::move(title), std::move(id)};
        has_pending = true;
        deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(delay_ms);
    } else if (event == "activewindowv2") {
        if (data.empty()) {
            pending = WindowState{};
            has_pending = true;
            deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(delay_ms);
        }
    }
}

}  // namespace

int main() {
    auto sock_path = get_socket2_path();
    if (!sock_path) {
        std::cerr << "Missing XDG_RUNTIME_DIR or HYPRLAND_INSTANCE_SIGNATURE\n";
        return 1;
    }

    std::unique_ptr<DbusClient> dbus;
    try {
        dbus = make_dbus_client();
    } catch (const std::exception& ex) {
        std::cerr << ex.what() << "\n";
        return 1;
    }

    int fd = connect_unix_socket(*sock_path);
    if (fd < 0) {
        return 1;
    }

    const int delay_ms = read_delay_ms(500);
    std::string buffer;
    std::string last_window;
    WindowState pending;
    bool has_pending = false;
    auto deadline = std::chrono::steady_clock::now();

    while (true) {
        int timeout_ms = -1;
        if (has_pending) {
            auto now = std::chrono::steady_clock::now();
            if (now >= deadline) {
                flush_pending(*dbus, pending, last_window);
                has_pending = false;
                continue;
            }
            auto remaining = std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count();
            timeout_ms = static_cast<int>(std::max<long long>(1, remaining));
        }

        pollfd pfd{};
        pfd.fd = fd;
        pfd.events = POLLIN;

        int prc = ::poll(&pfd, 1, timeout_ms);
        if (prc < 0) {
            if (errno == EINTR) {
                continue;
            }
            std::perror("poll");
            break;
        }

        if (prc == 0) {
            if (has_pending) {
                flush_pending(*dbus, pending, last_window);
                has_pending = false;
            }
            continue;
        }

        if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL)) {
            std::cerr << "Hyprland socket closed or errored\n";
            break;
        }

        if (pfd.revents & POLLIN) {
            char chunk[4096];
            ssize_t n = ::read(fd, chunk, sizeof(chunk));
            if (n <= 0) {
                if (n < 0 && errno == EINTR) {
                    continue;
                }
                break;
            }
            buffer.append(chunk, static_cast<size_t>(n));

            size_t pos = 0;
            while ((pos = buffer.find('\n')) != std::string::npos) {
                std::string_view line(buffer.data(), pos);
                handle_event_line(line, has_pending, pending, deadline, delay_ms);
                buffer.erase(0, pos + 1);
            }
        }
    }

    ::close(fd);
    return 0;
}
