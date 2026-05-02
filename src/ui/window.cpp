/**
 * window.cpp — Win32 dashboard window implementation.
 *
 * TODO: Implement full Win32 window with:
 *   - WS_OVERLAPPEDWINDOW for taskbar presence
 *   - Custom painted status indicator (animated ring)
 *   - Scrollable conversation log (listbox or richedit)
 *   - Text input field (EDIT control) + Send button
 *   - WM_TASKBARCREATED handler for tray icon restoration
 *
 * Win32 resources:
 *   https://learn.microsoft.com/en-us/windows/win32/learnwin32/
 */

#include "ui/window.h"
#include "assistant.h"
#include <windows.h>
#include <commctrl.h>
#include <string>
#include <iostream>

struct Window::Impl {
    HWND  hwnd      = nullptr;
    HWND  log_ctrl  = nullptr;
    HWND  input_ctrl= nullptr;
    HWND  send_btn  = nullptr;
    HICON icon      = nullptr;
    bool  visible   = true;
};

Window::Window(Assistant& assistant) : assistant_(assistant) {
    impl_ = new Impl;
}

Window::~Window() {
    quit();
    delete impl_;
}

bool Window::create(const std::string& title, int width, int height) {
    // TODO: Full Win32 window creation
    // For now this is a stub — compile and link successfully
    std::cout << "[Window] Dashboard stub (Win32 UI not yet implemented)\n";
    std::cout << "[Window] Running in headless mode — use terminal for interaction\n";
    return true;
}

void Window::show() {
    if (impl_->hwnd) ShowWindow(impl_->hwnd, SW_SHOW);
    impl_->visible = true;
}

void Window::hide() {
    if (impl_->hwnd) ShowWindow(impl_->hwnd, SW_HIDE);
    impl_->visible = false;
}

bool Window::is_visible() const { return impl_->visible; }

void Window::set_status(const std::string& /*state*/, const std::string& message) {
    // TODO: Update status label in Win32 window
    std::cout << "[Status] " << message << "\n";
}

void Window::add_message(const std::string& speaker, const std::string& text) {
    // TODO: Append to listbox/richedit
    std::cout << "[" << speaker << "] " << text << "\n";
}

int Window::run() {
    if (!impl_->hwnd) {
        // Headless: just pump messages until quit
        MSG msg;
        while (GetMessage(&msg, nullptr, 0, 0)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        return static_cast<int>(msg.wParam);
    }

    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return static_cast<int>(msg.wParam);
}

void Window::quit() {
    PostQuitMessage(0);
}
