/**
 * tray.cpp — Windows system tray icon implementation.
 *
 * TODO: Implement using Shell_NotifyIcon with:
 *   - Custom icon loaded from resource
 *   - WM_TRAYICON message handler
 *   - Right-click context menu (TrackPopupMenu)
 *   - Tooltip showing current state
 */

#include "ui/tray.h"
#include "assistant.h"
#include "ui/window.h"
#include <windows.h>
#include <shellapi.h>
#include <iostream>

struct Tray::Impl {
    NOTIFYICONDATAA nid{};
    bool created = false;
};

Tray::Tray(Assistant& assistant, Window& window)
    : assistant_(assistant), window_(window)
{
    impl_ = new Impl;
}

Tray::~Tray() {
    destroy();
    delete impl_;
}

bool Tray::create(const std::string& tooltip) {
    // TODO: Full Shell_NotifyIcon implementation
    std::cout << "[Tray] System tray stub (not yet implemented)\n";
    return true;
}

void Tray::destroy() {
    if (impl_->created) {
        Shell_NotifyIconA(NIM_DELETE, &impl_->nid);
        impl_->created = false;
    }
}

void Tray::set_state(const std::string& /*state*/) {
    // TODO: Change icon based on state
}
