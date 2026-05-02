#pragma once
#include <string>
#include <atomic>
#include <thread>
#include <functional>
#include "audio.h"
#include "wake_word.h"
#include "stt.h"
#include "brain.h"
#include "tts.h"
#include "actions.h"

/**
 * Assistant — top-level orchestrator.
 *
 * Pipeline:
 *   WakeWord (always-on) → STT (record + transcribe) → Brain (LLM)
 *   → Actions (execute tags) → TTS (speak response)
 *
 * Also handles text input from the dashboard UI via process_text().
 */
class Assistant {
public:
    // (state, message) — e.g. ("listening", "Listening...")
    using StatusCallback = std::function<void(const std::string& state,
                                              const std::string& message)>;

    // (speaker, text) — called after each exchange for UI log
    using MessageCallback = std::function<void(const std::string& speaker,
                                               const std::string& text)>;

    Assistant();
    ~Assistant();

    bool init();

    // Main voice loop — call from a background thread
    void run();
    void stop();

    // Called from UI text box — runs on caller's thread
    std::string process_text(const std::string& input);

    void reset_memory();

    void set_muted(bool m)  { muted_ = m; }
    bool is_muted()   const { return muted_; }
    bool is_busy()    const { return busy_; }
    bool is_running() const { return running_; }

    void set_status_callback (StatusCallback  cb) { status_cb_  = cb; }
    void set_message_callback(MessageCallback cb) { message_cb_ = cb; }

    // Direct access for UI (confirm dialog needs TTS + STT)
    TTS&     tts()     { return tts_; }
    STT&     stt()     { return stt_; }
    Actions& actions() { return actions_; }

private:
    std::string respond(const std::string& input);
    bool        handle_builtin(const std::string& input);
    void        update_status(const std::string& state, const std::string& msg);
    void        log_message(const std::string& speaker, const std::string& text);

    Audio     audio_;
    WakeWord  wake_word_;
    STT       stt_;
    Brain     brain_;
    TTS       tts_;
    Actions   actions_;

    std::atomic<bool> running_{false};
    std::atomic<bool> muted_  {false};
    std::atomic<bool> busy_   {false};

    StatusCallback  status_cb_;
    MessageCallback message_cb_;
};
