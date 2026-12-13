# FocusFlow Hyprland

A lightweight C++ daemon that sends the active window from Hyprland to the FocusFlow desktop app over D-Bus.

## Installation

1. Build the binary with CMake:
```
   cmake -B build
   cmake --build build -j
```

*(To build without `systemd`, pass `-DUSE_SYSTEMD=OFF` to use `libdbus-1` instead.)*

2. Install the binary (or place it somewhere in your `$PATH`):
```
# install -Dm755 build/focusflow_hyprland /usr/local/bin/focusflow_hyprland

```


3. Add it to your `~/.config/hypr/hyprland.lua`:
```
hl.on("hyprland.start", function()
    hl.exec_cmd("focusflow_hyprland")
end)

```


*(Optional: set `FOCUSFLOW_DELAY_MS=500` before the command to customize the debounce delay in milliseconds.)*

## Dependencies

* **focusflow** – required desktop app that hosts the daemon, tray icon, and configuration UI.
* **CMake** (≥ 3.20) and a C++20 compiler (`g++` or `clang++`).
* **libsystemd** (`sd-bus`) or **dbus-1** (`libdbus-1`) for D-Bus communication.
