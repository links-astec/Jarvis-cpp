#pragma once
#include <functional>
#include <string>

class Assistant;
class Window;

/**
 * Tray — Windows system tray icon with right-click menu.
 *
 * Right-click options:
 *   - Show / Hide Dashboard
 *   - Mute / Unmute
 *   - Clear Memory
 *   - Quit JARVIS
 *
 * Uses Shell_NotifyIcon (Win32 API).
 */
class Tray {
public:
    Tray(Assistant& assistant, Window& window);
    ~Tray();

    bool create(const std::string& tooltip = "JARVIS — Voice Assistant");
    void destroy();

    // Update icon to reflect current state
    void set_state(const std::string& state); // "waiting", "listening", etc.

private:
    struct Impl;
    Impl*      impl_     = nullptr;
    Assistant& assistant_;
    Window&    window_;
};
