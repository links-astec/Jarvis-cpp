#include "actions.h"
#include "tts.h"
#include "config.h"

#include <iostream>
#include <regex>
#include <vector>
#include <fstream>
#include <filesystem>
#include <chrono>
#include <thread>
#include <ctime>
#include <cmath>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <powrprof.h>   // SetSuspendState
#include <winsock2.h>   // gethostname
#include <iphlpapi.h>
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "PowrProf.lib")
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "winmm.lib")
#endif

namespace fs = std::filesystem;

Actions::Actions() = default;

// ── Helpers ───────────────────────────────────────────────────────────────────

std::vector<std::string> Actions::find_tags(
    const std::string& tag, const std::string& text) const
{
    std::vector<std::string> results;
    std::string pattern = "\\[" + tag + ":([^\\]]+)\\]";
    std::regex  re(pattern, std::regex_constants::icase);
    std::sregex_iterator it(text.begin(), text.end(), re);
    std::sregex_iterator end;
    for (; it != end; ++it)
        results.push_back((*it)[1].str());
    return results;
}

static bool has_tag(const std::string& tag, const std::string& text) {
    std::string pattern = "\\[" + tag + "\\]";
    std::regex  re(pattern, std::regex_constants::icase);
    return std::regex_search(text, re);
}

void Actions::open_browser_url(const std::string& url) {
#ifdef _WIN32
    ShellExecuteA(nullptr, "open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#endif
}

bool Actions::confirm(const std::string& label, const std::string& details) {
    if (confirm_cb_) return confirm_cb_(label, details);
    return false;
}

std::string Actions::strip_tags(const std::string& text) const {
    std::string s = text;
    s = std::regex_replace(s,
        std::regex("\\[[A-Z_]+(?::[^\\]]*)?\\]", std::regex_constants::icase), "");
    s = std::regex_replace(s, std::regex("https?://\\S+"), "");
    s = std::regex_replace(s, std::regex("\\s+"), " ");
    while (!s.empty() && s.front() == ' ') s.erase(s.begin());
    while (!s.empty() && s.back()  == ' ') s.pop_back();
    return s;
}

// ── Main dispatcher ───────────────────────────────────────────────────────────

std::string Actions::parse_and_execute(const std::string& response) {

    // Safe actions
    for (auto& v : find_tags("OPEN",        response)) open_app(v);
    for (auto& v : find_tags("CLOSE_APP",   response)) close_app(v);
    for (auto& v : find_tags("SEARCH",      response)) web_search(v);
    for (auto& v : find_tags("URL",         response)) open_browser_url(v);
    for (auto& v : find_tags("YOUTUBE",     response)) youtube_search(v);
    for (auto& v : find_tags("MAPS",        response)) open_maps(v);
    for (auto& v : find_tags("WEATHER",     response)) open_weather(v);
    for (auto& v : find_tags("VOLUME",      response)) control_volume(v);
    for (auto& v : find_tags("TYPE",        response)) type_text(v);
    for (auto& v : find_tags("HOTKEY",      response)) press_hotkey(v);
    for (auto& v : find_tags("SCREENSHOT",  response)) take_screenshot(v);
    for (auto& v : find_tags("OPEN_FOLDER", response)) open_folder(v);
    for (auto& v : find_tags("OPEN_FILE",   response)) open_file(v);
    for (auto& v : find_tags("CREATE_FILE", response)) create_file(v);
    for (auto& v : find_tags("CREATE_FOLDER",response)) create_folder(v);
    for (auto& v : find_tags("RENAME",      response)) rename_item(v);
    for (auto& v : find_tags("COPY_FILE",   response)) copy_file(v);
    for (auto& v : find_tags("MOVE_FILE",   response)) move_file(v);
    for (auto& v : find_tags("TIMER",       response)) set_timer(v);
    for (auto& v : find_tags("SETTINGS",    response)) open_settings(v);
    for (auto& v : find_tags("BRIGHTNESS",  response)) set_brightness(v);
    for (auto& v : find_tags("NOTIFY",      response)) show_notification(v);

    for (auto& v : find_tags("LIST_DIR",    response)) {
        auto r = list_directory(v);
        if (tts_) tts_->speak(r);
    }
    for (auto& v : find_tags("CALC",        response)) {
        auto r = calculate(v);
        if (tts_) tts_->speak(r);
    }
    for (auto& v : find_tags("DISK_USAGE",  response)) {
        auto r = get_disk_usage(v);
        if (tts_) tts_->speak(r);
    }
    for (auto& v : find_tags("FOLDER_SIZE", response)) {
        auto r = get_folder_size(v);
        if (tts_) tts_->speak(r);
    }

    if (has_tag("SYSINFO",  response)) { if (tts_) tts_->speak(get_sysinfo()); }
    if (has_tag("BATTERY",  response)) { if (tts_) tts_->speak(get_battery()); }
    if (has_tag("TIME",     response)) { if (tts_) tts_->speak(get_time()); }
    if (has_tag("DATE",     response)) { if (tts_) tts_->speak(get_date()); }
    if (has_tag("IP_INFO",  response)) { if (tts_) tts_->speak(get_ip()); }
    if (has_tag("PING",     response)) { if (tts_) tts_->speak(ping_test()); }
    if (has_tag("SLEEP",    response)) sleep_pc();
    if (has_tag("LOCK",     response)) lock_pc();
    if (has_tag("WIFI_ON",  response)) wifi_toggle("on");
    if (has_tag("WIFI_OFF", response)) wifi_toggle("off");

    // Dangerous — require confirmation
    for (auto& v : find_tags("DELETE", response))
        if (confirm("Delete: " + v, "Permanently delete: " + v))
            delete_path(v);

    if (has_tag("SHUTDOWN", response))
        if (confirm("Shut Down PC", "PC will power off in 10 seconds."))
            shutdown_pc();

    if (has_tag("RESTART", response))
        if (confirm("Restart PC", "PC will restart in 10 seconds."))
            restart_pc();

    for (auto& v : find_tags("KILLPROC", response))
        if (confirm("Kill Process: " + v, "Force terminate " + v + "?"))
            kill_process(v);

    // Fallback: open any bare URL the LLM wrote in plain text
    {
        std::regex url_re("https?://[^ <>\"']+");
        std::sregex_iterator it(response.begin(), response.end(), url_re);
        if (it != std::sregex_iterator())
            open_browser_url(it->str());
    }

    return strip_tags(response);
}

// ── Safe action implementations ───────────────────────────────────────────────

void Actions::open_app(const std::string& name) {
#ifdef _WIN32
    ShellExecuteA(nullptr, "open", name.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#endif
}

void Actions::close_app(const std::string& name) {
#ifdef _WIN32
    std::string cmd = "taskkill /F /IM " + name;
    system(cmd.c_str());
#endif
}

void Actions::web_search(const std::string& query) {
    std::string url = "https://www.google.com/search?q=";
    for (char c : query) url += (c == ' ') ? '+' : c;
    open_browser_url(url);
}

void Actions::youtube_search(const std::string& query) {
    std::string url = "https://www.youtube.com/results?search_query=";
    for (char c : query) url += (c == ' ') ? '+' : c;
    open_browser_url(url);
}

void Actions::open_maps(const std::string& loc) {
    std::string url = "https://www.google.com/maps/search/";
    for (char c : loc) url += (c == ' ') ? '+' : c;
    open_browser_url(url);
}

void Actions::open_weather(const std::string& city) {
    open_browser_url("https://wttr.in/" + city);
}

void Actions::control_volume(const std::string& cmd) {
#ifdef _WIN32
    HWND hwnd = GetForegroundWindow();
    if (!hwnd) hwnd = GetDesktopWindow();
    if (cmd == "up")
        SendMessageA(hwnd, WM_APPCOMMAND, 0, MAKELPARAM(0, APPCOMMAND_VOLUME_UP));
    else if (cmd == "down")
        SendMessageA(hwnd, WM_APPCOMMAND, 0, MAKELPARAM(0, APPCOMMAND_VOLUME_DOWN));
    else if (cmd == "mute")
        SendMessageA(hwnd, WM_APPCOMMAND, 0, MAKELPARAM(0, APPCOMMAND_VOLUME_MUTE));
#endif
}

void Actions::media_control(const std::string& cmd) {
#ifdef _WIN32
    HWND hwnd = GetForegroundWindow();
    if (!hwnd) hwnd = GetDesktopWindow();
    if (cmd == "play" || cmd == "pause")
        SendMessageA(hwnd, WM_APPCOMMAND, 0, MAKELPARAM(0, APPCOMMAND_MEDIA_PLAY_PAUSE));
    else if (cmd == "next")
        SendMessageA(hwnd, WM_APPCOMMAND, 0, MAKELPARAM(0, APPCOMMAND_MEDIA_NEXTTRACK));
    else if (cmd == "previous")
        SendMessageA(hwnd, WM_APPCOMMAND, 0, MAKELPARAM(0, APPCOMMAND_MEDIA_PREVIOUSTRACK));
    else if (cmd == "stop")
        SendMessageA(hwnd, WM_APPCOMMAND, 0, MAKELPARAM(0, APPCOMMAND_MEDIA_STOP));
#endif
}

void Actions::type_text(const std::string& text) {
#ifdef _WIN32
    Sleep(400);
    for (char c : text) {
        INPUT inp{};
        inp.type       = INPUT_KEYBOARD;
        inp.ki.wVk     = 0;
        inp.ki.wScan   = static_cast<WORD>(c);
        inp.ki.dwFlags = KEYEVENTF_UNICODE;
        SendInput(1, &inp, sizeof(INPUT));
        inp.ki.dwFlags |= KEYEVENTF_KEYUP;
        SendInput(1, &inp, sizeof(INPUT));
    }
#endif
}

void Actions::press_hotkey(const std::string& /*combo*/) {
    // TODO: parse "ctrl+c" style and send via SendInput
}

void Actions::mouse_click(const std::string& /*target*/) {
    // TODO: SendInput mouse events
}

void Actions::take_screenshot(const std::string& /*path*/) {
#ifdef _WIN32
    INPUT inp{};
    inp.type   = INPUT_KEYBOARD;
    inp.ki.wVk = VK_SNAPSHOT;
    SendInput(1, &inp, sizeof(INPUT));
    inp.ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(1, &inp, sizeof(INPUT));
#endif
}

void Actions::open_folder(const std::string& path) {
#ifdef _WIN32
    ShellExecuteA(nullptr, "explore", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#endif
}

void Actions::open_file(const std::string& path) {
#ifdef _WIN32
    ShellExecuteA(nullptr, "open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#endif
}

void Actions::create_file(const std::string& path) {
    std::ofstream f(path);
    std::cout << "[Actions] Created file: " << path << "\n";
}

void Actions::create_folder(const std::string& path) {
    fs::create_directories(path);
}

void Actions::rename_item(const std::string& args) {
    auto sep = args.find('|');
    if (sep == std::string::npos) return;
    fs::rename(args.substr(0, sep), args.substr(sep + 1));
}

void Actions::copy_file(const std::string& args) {
    auto sep = args.find('|');
    if (sep == std::string::npos) return;
    fs::copy(args.substr(0, sep), args.substr(sep + 1),
             fs::copy_options::overwrite_existing);
}

void Actions::move_file(const std::string& args) {
    auto sep = args.find('|');
    if (sep == std::string::npos) return;
    fs::rename(args.substr(0, sep), args.substr(sep + 1));
}

void Actions::set_timer(const std::string& args) {
    auto sep = args.find('|');
    int secs = 0;
    std::string label = "Timer";
    try {
        secs  = std::stoi(args.substr(0, sep != std::string::npos ? sep : args.size()));
        if (sep != std::string::npos) label = args.substr(sep + 1);
    } catch (...) { return; }

    std::thread([=]() {
        std::this_thread::sleep_for(std::chrono::seconds(secs));
        if (tts_) tts_->speak(label + " is done!");
        show_notification("JARVIS Timer|" + label + " finished!");
    }).detach();

    if (tts_) tts_->speak("Timer set for " + std::to_string(secs) + " seconds.");
}

void Actions::open_settings(const std::string& page) {
#ifdef _WIN32
    std::string uri = "ms-settings:" + page;
    ShellExecuteA(nullptr, "open", uri.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#endif
}

void Actions::set_brightness(const std::string& level) {
    std::string cmd = "powershell -WindowStyle Hidden -Command "
                      "\"(Get-WmiObject -Namespace root/WMI "
                      "-Class WmiMonitorBrightnessMethods)"
                      ".WmiSetBrightness(1," + level + ")\"";
    system(cmd.c_str());
}

void Actions::wifi_toggle(const std::string& state) {
    std::string action = (state == "on") ? "enable" : "disable";
    std::string cmd    = "netsh interface set interface \"Wi-Fi\" " + action;
    system(cmd.c_str());
}

void Actions::sleep_pc() {
#ifdef _WIN32
    SetSuspendState(FALSE, FALSE, FALSE);
#endif
}

void Actions::lock_pc() {
#ifdef _WIN32
    LockWorkStation();
#endif
}

void Actions::show_notification(const std::string& args) {
    auto sep   = args.find('|');
    std::string title = (sep != std::string::npos) ? args.substr(0, sep)   : "JARVIS";
    std::string msg   = (sep != std::string::npos) ? args.substr(sep + 1)  : args;

    // PowerShell balloon notification
    std::string ps =
        "powershell -WindowStyle Hidden -Command \""
        "[void][System.Reflection.Assembly]::LoadWithPartialName('System.Windows.Forms');"
        "$n=New-Object System.Windows.Forms.NotifyIcon;"
        "$n.Icon=[System.Drawing.SystemIcons]::Information;"
        "$n.Visible=$true;"
        "$n.ShowBalloonTip(5000,'" + title + "','" + msg + "',"
        "[System.Windows.Forms.ToolTipIcon]::None);"
        "Start-Sleep 6;$n.Dispose()\"";
    system(ps.c_str());
}

// ── Queries (return spoken string) ───────────────────────────────────────────

std::string Actions::list_directory(const std::string& path) {
    try {
        int files = 0, dirs = 0;
        for (auto& e : fs::directory_iterator(path)) {
            if (e.is_directory()) ++dirs; else ++files;
        }
        return path + " has " + std::to_string(dirs) +
               " folders and " + std::to_string(files) + " files.";
    } catch (...) { return "Could not read directory."; }
}

std::string Actions::read_file(const std::string& path) {
    std::ifstream f(path);
    if (!f) return "Could not read file.";
    std::string content((std::istreambuf_iterator<char>(f)),
                         std::istreambuf_iterator<char>());
    return content.substr(0, 500);
}

std::string Actions::find_file(const std::string& args) {
    auto sep  = args.find('|');
    std::string name = args.substr(0, sep != std::string::npos ? sep : args.size());
    std::string root = (sep != std::string::npos) ? args.substr(sep + 1) : ".";
    try {
        for (auto& e : fs::recursive_directory_iterator(root))
            if (e.path().filename().string().find(name) != std::string::npos)
                return "Found: " + e.path().string();
    } catch (...) {}
    return "File not found: " + name;
}

std::string Actions::get_sysinfo() {
#ifdef _WIN32
    MEMORYSTATUSEX mem{};
    mem.dwLength = sizeof(mem);
    GlobalMemoryStatusEx(&mem);
    unsigned long long total_gb = mem.ullTotalPhys  / (1024ULL * 1024 * 1024);
    unsigned long long used_gb  = (mem.ullTotalPhys - mem.ullAvailPhys) / (1024ULL * 1024 * 1024);
    return "RAM: " + std::to_string(used_gb) + " of " +
           std::to_string(total_gb) + " GB used.";
#else
    return "System info not available.";
#endif
}

std::string Actions::get_battery() {
#ifdef _WIN32
    SYSTEM_POWER_STATUS pwr{};
    GetSystemPowerStatus(&pwr);
    if (pwr.BatteryFlag == 128) return "No battery — desktop PC.";
    std::string status = (pwr.ACLineStatus == 1) ? "charging" : "on battery";
    return "Battery at " + std::to_string(pwr.BatteryLifePercent) + "%, " + status + ".";
#else
    return "Battery info not available.";
#endif
}

std::string Actions::get_ip() {
#ifdef _WIN32
    // Init winsock
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    char hostname[256];
    gethostname(hostname, sizeof(hostname));
    WSACleanup();
    return "Hostname: " + std::string(hostname) + ".";
#else
    return "IP info not available.";
#endif
}

std::string Actions::get_disk_usage(const std::string& drive) {
#ifdef _WIN32
    ULARGE_INTEGER free_bytes, total_bytes, total_free;
    std::string d = drive.empty() ? "C:\\" : drive + "\\";
    if (GetDiskFreeSpaceExA(d.c_str(), &free_bytes, &total_bytes, &total_free)) {
        unsigned long long total_gb = total_bytes.QuadPart / (1024ULL * 1024 * 1024);
        unsigned long long free_gb  = free_bytes.QuadPart  / (1024ULL * 1024 * 1024);
        return drive + ": " + std::to_string(free_gb) + " GB free of " +
               std::to_string(total_gb) + " GB total.";
    }
    return "Could not get disk usage.";
#else
    return "Disk usage not available.";
#endif
}

std::string Actions::get_time() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    struct tm tms;
#ifdef _WIN32
    localtime_s(&tms, &t);
#else
    localtime_r(&t, &tms);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%I:%M %p", &tms);
    return std::string("It is ") + buf + ".";
}

std::string Actions::get_date() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    struct tm tms;
#ifdef _WIN32
    localtime_s(&tms, &t);
#else
    localtime_r(&t, &tms);
#endif
    char buf[64];
    std::strftime(buf, sizeof(buf), "%A, %B %d, %Y", &tms);
    return std::string("Today is ") + buf + ".";
}

std::string Actions::calculate(const std::string& /*expr*/) {
    return "Calculator not yet implemented in C++ version.";
}

std::string Actions::convert_units(const std::string& /*args*/) {
    return "Unit conversion not yet implemented.";
}

std::string Actions::ping_test() {
    int ret = system("ping -n 3 8.8.8.8 > nul 2>&1");
    return (ret == 0) ? "Ping successful. Internet is active."
                      : "Ping failed. Check your connection.";
}

std::string Actions::get_folder_size(const std::string& path) {
    uintmax_t size = 0;
    try {
        for (auto& e : fs::recursive_directory_iterator(path))
            if (e.is_regular_file()) size += e.file_size();
    } catch (...) {}
    double mb = static_cast<double>(size) / (1024.0 * 1024.0);
    char buf[32];
    snprintf(buf, sizeof(buf), "%.1f", mb);
    return path + " is " + buf + " MB.";
}

std::string Actions::clipboard_read() {
#ifdef _WIN32
    if (!OpenClipboard(nullptr)) return "Could not read clipboard.";
    HANDLE h = GetClipboardData(CF_TEXT);
    std::string text = "(empty)";
    if (h) {
        char* data = static_cast<char*>(GlobalLock(h));
        if (data) text = data;
        GlobalUnlock(h);
    }
    CloseClipboard();
    return text;
#else
    return "Clipboard not available.";
#endif
}

// ── Dangerous actions ─────────────────────────────────────────────────────────

void Actions::delete_path(const std::string& path) {
    fs::remove_all(path);
    std::cout << "[Actions] Deleted: " << path << "\n";
}

void Actions::shutdown_pc() {
#ifdef _WIN32
    system("shutdown /s /t 10");
#endif
}

void Actions::restart_pc() {
#ifdef _WIN32
    system("shutdown /r /t 10");
#endif
}

void Actions::kill_process(const std::string& name) {
#ifdef _WIN32
    std::string cmd = "taskkill /F /IM " + name;
    system(cmd.c_str());
#endif
}

void Actions::empty_trash() {
#ifdef _WIN32
    system("powershell -Command \"Clear-RecycleBin -Force\"");
#endif
}

void Actions::logoff() {
#ifdef _WIN32
    ExitWindowsEx(EWX_LOGOFF, 0);
#endif
}