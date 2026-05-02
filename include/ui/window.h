#pragma once
#include <string>
#include <functional>

class Assistant;

/**
 * Window — Win32 dashboard window.
 *
 * Shows conversation log, status indicator, and text input box.
 * Communicates with Assistant via callbacks.
 *
 * Built entirely with Win32 API — zero external UI dependencies.
 */
class Window {
public:
    explicit Window(Assistant& assistant);
    ~Window();

    bool create(const std::string& title = "JARVIS — Personal Voice Assistant",
                int width = 820, int height = 640);

    // Show/hide the window
    void show();
    void hide();
    bool is_visible() const;

    // Called from assistant thread (thread-safe via PostMessage)
    void set_status(const std::string& state, const std::string& message);
    void add_message(const std::string& speaker, const std::string& text);

    // Run message loop (blocking — call on main thread)
    int  run();
    void quit();

private:
    struct Impl;
    Impl*      impl_     = nullptr;
    Assistant& assistant_;
};
