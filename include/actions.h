#pragma once
#include <string>
#include <vector>
#include <functional>

class TTS;

/**
 * Actions — parses LLM responses for [TAG:arg] patterns and executes them.
 *
 * Safe actions execute immediately.
 * Dangerous actions call confirm_callback — only proceed if it returns true.
 *
 * Tag format: [TAG:argument] or [TAG] for argument-less tags.
 */
class Actions {
public:
    // Return true to allow, false to block
    using ConfirmCallback = std::function<bool(const std::string& label,
                                               const std::string& details)>;

    Actions();

    void set_tts(TTS* tts)                       { tts_ = tts; }
    void set_confirm_callback(ConfirmCallback cb) { confirm_cb_ = cb; }

    /**
     * Parse response string, execute all found actions, return clean spoken text.
     * Strips action tags and URLs from the returned string.
     */
    std::string parse_and_execute(const std::string& response);

private:
    // ── Safe actions ──────────────────────────────────────────────────────────
    void        open_app       (const std::string& name);
    void        close_app      (const std::string& name);
    void        web_search     (const std::string& query);
    void        open_url       (const std::string& url);
    void        youtube_search (const std::string& query);
    void        open_maps      (const std::string& location);
    void        open_weather   (const std::string& city);
    void        control_volume (const std::string& cmd);
    void        media_control  (const std::string& cmd);
    void        type_text      (const std::string& text);
    void        press_hotkey   (const std::string& combo);
    void        mouse_click    (const std::string& target);
    void        take_screenshot(const std::string& path);
    void        open_folder    (const std::string& path);
    void        open_file      (const std::string& path);
    void        create_file    (const std::string& path);
    void        create_folder  (const std::string& path);
    void        rename_item    (const std::string& args);
    void        copy_file      (const std::string& args);
    void        move_file      (const std::string& args);
    void        set_timer      (const std::string& args);
    void        set_reminder   (const std::string& args);
    void        open_settings  (const std::string& page);
    void        sleep_pc       ();
    void        lock_pc        ();
    void        show_notification(const std::string& args);
    void        set_brightness (const std::string& level);
    void        wifi_toggle    (const std::string& state);

    std::string list_directory (const std::string& path);
    std::string read_file      (const std::string& path);
    std::string find_file      (const std::string& args);
    std::string get_sysinfo    ();
    std::string get_battery    ();
    std::string get_ip         ();
    std::string get_disk_usage (const std::string& drive);
    std::string get_time       ();
    std::string get_date       ();
    std::string calculate      (const std::string& expr);
    std::string convert_units  (const std::string& args);
    std::string ping_test      ();
    std::string get_folder_size(const std::string& path);
    std::string clipboard_read ();

    // ── Dangerous (gated by confirm_cb_) ─────────────────────────────────────
    void delete_path   (const std::string& path);
    void shutdown_pc   ();
    void restart_pc    ();
    void kill_process  (const std::string& name);
    void empty_trash   ();
    void logoff        ();

    // ── Helpers ───────────────────────────────────────────────────────────────
    std::vector<std::string> find_tags(const std::string& tag,
                                       const std::string& text) const;
    bool        confirm   (const std::string& label, const std::string& details);
    std::string strip_tags(const std::string& text) const;
    void        open_browser_url(const std::string& url);

    TTS*            tts_        = nullptr;
    ConfirmCallback confirm_cb_;
};
