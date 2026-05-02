#pragma once
#include <string>

/**
 * TTS — Text to Speech.
 *
 * Primary:  Windows SAPI (Speech API) — built-in, zero dependencies, offline
 * Fallback: ElevenLabs REST API — higher quality, needs API key + internet
 *
 * SAPI voices available on Windows 10/11:
 *   - Microsoft David (male, US English)
 *   - Microsoft Zira  (female, US English)
 *   - Microsoft Mark  (male, US English)
 * Additional voices installable via Windows Settings → Time & Language → Speech
 */
class TTS {
public:
    enum class Backend { SAPI, ELEVENLABS };

    TTS();
    ~TTS();

    /**
     * @param backend         Which TTS engine to use
     * @param elevenlabs_key  API key (only needed for ELEVENLABS backend)
     * @param elevenlabs_voice Voice ID (leave empty to auto-detect)
     */
    bool init(Backend            backend        = Backend::SAPI,
              const std::string& elevenlabs_key   = "",
              const std::string& elevenlabs_voice = "");

    void shutdown();

    /**
     * Speak text synchronously (blocks until audio finishes).
     * Strips action tags, URLs, and markdown before speaking.
     */
    void speak(const std::string& text);

    void set_rate(int wpm);       // Words per minute (SAPI), default 150
    void set_volume(int percent); // 0-100, default 100

    bool is_ready() const { return ready_; }

private:
    void        speak_sapi(const std::string& text);
    void        speak_elevenlabs(const std::string& text);
    std::string clean_for_speech(const std::string& text) const;

    Backend     backend_ = Backend::SAPI;
    bool        ready_   = false;
    int         rate_    = 150;
    int         volume_  = 100;

    // ElevenLabs config
    std::string el_key_;
    std::string el_voice_;
    std::string el_model_ = "eleven_turbo_v2_5";

    // SAPI COM interface (void* to avoid COM headers in all translation units)
    void* sapi_voice_ = nullptr;
};
