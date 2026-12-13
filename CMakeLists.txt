cmake_minimum_required(VERSION 3.20)
project(focusflow_hyprland LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(USE_SYSTEMD "Use libsystemd (sd-bus) for D-Bus calls" ON)

find_package(PkgConfig REQUIRED)

set(HAVE_SYSTEMD FALSE)
if(USE_SYSTEMD)
    pkg_check_modules(SYSTEMD QUIET libsystemd)
    if(SYSTEMD_FOUND)
        set(HAVE_SYSTEMD TRUE)
    else()
        message(STATUS "USE_SYSTEMD=ON, but libsystemd was not found; falling back to dbus-1")
    endif()
endif()

add_executable(focusflow_hyprland
    src/main.cpp
)

target_compile_options(focusflow_hyprland PRIVATE -Wall -Wextra)

if(HAVE_SYSTEMD)
    target_sources(focusflow_hyprland PRIVATE src/dbus_sdbus.cpp)
    target_compile_definitions(focusflow_hyprland PRIVATE FOCUSFLOW_USE_SYSTEMD=1)
    target_include_directories(focusflow_hyprland PRIVATE ${SYSTEMD_INCLUDE_DIRS})
    target_link_libraries(focusflow_hyprland PRIVATE ${SYSTEMD_LIBRARIES})
    message(STATUS "FocusFlow Hyprland D-Bus backend: sd-bus (libsystemd)")
else()
    pkg_check_modules(DBUS1 REQUIRED IMPORTED_TARGET dbus-1)
    target_sources(focusflow_hyprland PRIVATE src/dbus_libdbus.cpp)
    target_link_libraries(focusflow_hyprland PRIVATE PkgConfig::DBUS1)
    message(STATUS "FocusFlow Hyprland D-Bus backend: libdbus-1")
endif()
