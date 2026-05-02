#include "assistant.h"
#include "config.h"
#include <iostream>
#include <algorithm>
#include <thread>
#include <chrono>

Assistant::Assistant() : wake_word_(audio_) {}

Assistant::~Assistant() { stop(); }

bool Assistant::init() {
    // Audio
    if (!audio_.init()) return false;

    // Wake word
    std::string ww_model = CFG.get("WAKE_WORD_MODEL", "");
    if (!wake_word_.init(ww_model)) return false;

    // STT
    std::string stt_model = CFG.get("WHISPER_MODEL_PATH", "models/ggml-small.en.bin");
    if (!stt_.init(stt_model, CFG.get("STT_LANGUAGE", "en"),
                   CFG.get_int("STT_THREADS", 4))) return false;

    // Brain (LLM)
    std::string llm_model = CFG.get("LLM_MODEL_PATH", "models/llama3.gguf");
    if (!brain_.init(llm_model,
                     CFG.get_int("LLM_CTX",       2048),
                     CFG.get_int("LLM_THREADS",   4),
                     CFG.get_int("LLM_GPU_LAYERS",0))) return false;

    // TTS
    std::string el_key   = CFG.get("ELEVENLABS_API_KEY");
    std::string el_voice = CFG.get("ELEVENLABS_VOICE_ID");
    TTS::Backend be = el_key.empty() ? TTS::Backend::SAPI : TTS::Backend::ELEVENLABS;
    if (!tts_.init(be, el_key, el_voice)) return false;

    // Actions
    actions_.set_tts(&tts_);
    actions_.set_confirm_callback([this](const std::string& label,
                                          const std::string& details) -> bool {
        // Default: ask via TTS and wait for yes/no
        tts_.speak("Sensitive action: " + label + ". Say yes to confirm.");
        std::string resp = stt_.listen(audio_, 10.0f);
        std::transform(resp.begin(), resp.end(), resp.begin(), ::tolower);
        return resp.find("yes") != std::string::npos;
    });

    tts_.speak("Hello! JARVIS online. How can I help?");
    std::cout << "[Assistant] Initialized\n";
    return true;
}

void Assistant::run() {
    running_ = true;
    update_status("waiting", "Waiting for wake word...");

    wake_word_.start([this]() {
        if (muted_ || busy_) return;
        busy_ = true;
        try {
            update_status("listening", "Listening...");
            std::string input = stt_.listen(audio_);
            if (input.empty() || input.size() < 2) { busy_ = false; return; }
            if (!handle_builtin(input))
                respond(input);
        } catch (const std::exception& e) {
            std::cerr << "[Assistant] Error: " << e.what() << "\n";
        }
        busy_ = false;
        update_status("waiting", "Waiting for wake word...");
    });

    while (running_)
        std::this_thread::sleep_for(std::chrono::milliseconds(100));

    wake_word_.stop();
    std::cout << "[Assistant] Stopped\n";
}

void Assistant::stop() {
    running_ = false;
    wake_word_.stop();
}

std::string Assistant::process_text(const std::string& input) {
    if (busy_) return "I am still processing your last request.";
    busy_ = true;
    std::string result;
    try {
        if (!handle_builtin(input))
            result = respond(input);
    } catch (const std::exception& e) {
        result = "Error: ";
        result += e.what();
    }
    busy_ = false;
    update_status("waiting", "Waiting for wake word...");
    return result;
}

std::string Assistant::respond(const std::string& input) {
    log_message("You", input);
    update_status("thinking", "Thinking...");
    std::string response = brain_.think(input);
    update_status("acting", "Running actions...");
    std::string reply = actions_.parse_and_execute(response);
    if (reply.empty()) reply = "Done.";
    update_status("speaking", "Speaking...");
    tts_.speak(reply);
    log_message("JARVIS", reply);
    return reply;
}

bool Assistant::handle_builtin(const std::string& input) {
    std::string lower = input;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);

    if (lower.find("clear memory") != std::string::npos ||
        lower.find("forget everything") != std::string::npos) {
        brain_.reset_memory();
        tts_.speak("Memory cleared!");
        return true;
    }
    if (lower.find("mute yourself") != std::string::npos) {
        muted_ = true; tts_.speak("Muted."); return true;
    }
    if (lower.find("unmute") != std::string::npos) {
        muted_ = false; tts_.speak("Back!"); return true;
    }
    if (lower.find("goodbye") != std::string::npos ||
        lower.find("shut down jarvis") != std::string::npos) {
        tts_.speak("Goodbye!"); running_ = false; return true;
    }
    return false;
}

void Assistant::reset_memory() { brain_.reset_memory(); }

void Assistant::update_status(const std::string& state, const std::string& msg) {
    std::cout << "[" << state << "] " << msg << "\n";
    if (status_cb_) status_cb_(state, msg);
}

void Assistant::log_message(const std::string& speaker, const std::string& text) {
    if (message_cb_) message_cb_(speaker, text);
}
