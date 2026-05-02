#include "tts.h"
#include "config.h"
#include <iostream>
#include <regex>
#include <algorithm>
#include <string>

// SAPI headers — sphelper.h requires ATL (not in Build Tools), so skip it
// and use CoCreateInstance + ISpVoice directly
#ifdef _WIN32
#include <windows.h>
#include <sapi.h>
// Do NOT include sphelper.h — it requires atlbase.h from ATL
#pragma comment(lib, "sapi.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#endif

TTS::TTS() = default;

TTS::~TTS() {
    shutdown();
}

bool TTS::init(Backend            backend,
               const std::string& elevenlabs_key,
               const std::string& elevenlabs_voice)
{
    backend_  = backend;
    el_key_   = elevenlabs_key;
    el_voice_ = elevenlabs_voice;
    el_model_ = CFG.get("ELEVENLABS_MODEL", "eleven_turbo_v2_5");
    rate_     = CFG.get_int("TTS_RATE",   150);
    volume_   = CFG.get_int("TTS_VOLUME", 100);

#ifdef _WIN32
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) {
        std::cerr << "[TTS] CoInitializeEx failed: " << hr << "\n";
        return false;
    }

    ISpVoice* voice = nullptr;
    hr = CoCreateInstance(
        CLSID_SpVoice, nullptr, CLSCTX_ALL,
        IID_ISpVoice, reinterpret_cast<void**>(&voice));

    if (FAILED(hr)) {
        std::cerr << "[TTS] SAPI init failed (hr=" << std::hex << hr << ")\n";
        std::cerr << "      Make sure a TTS voice is installed in Windows Settings\n";
        std::cerr << "      Settings > Time & Language > Speech > Manage voices\n";
        return false;
    }

    sapi_voice_ = voice;

    // Set rate (-10 to +10 scale)
    int sapi_rate = std::clamp(static_cast<int>((rate_ - 150) / 20), -10, 10);
    voice->SetRate(sapi_rate);
    voice->SetVolume(static_cast<USHORT>(volume_));

    // Try to select a better voice using ISpVoice token enumeration
    // (without sphelper.h — use IEnumSpObjectTokens directly via ISpVoice)
    {
        ISpObjectToken* current_token = nullptr;
        if (SUCCEEDED(voice->GetVoice(&current_token)) && current_token) {
            // Just use whatever voice is currently set — it will be the system default
            // (usually Zira on Windows 10/11 English)
            WCHAR* name_buf = nullptr;
            current_token->GetStringValue(nullptr, &name_buf);
            if (name_buf) {
                std::wstring wn(name_buf);
                // Proper wide-to-narrow conversion (avoids C4244 warning)
                int slen = WideCharToMultiByte(CP_UTF8, 0, wn.c_str(), -1, nullptr, 0, nullptr, nullptr);
                std::string sn(slen, 0);
                WideCharToMultiByte(CP_UTF8, 0, wn.c_str(), -1, sn.data(), slen, nullptr, nullptr);
                if (!sn.empty() && sn.back() == '\0') sn.pop_back();
                std::cout << "[TTS] SAPI ready (voice: " << sn << ")\n";
                CoTaskMemFree(name_buf);
            } else {
                std::cout << "[TTS] SAPI ready\n";
            }
            current_token->Release();
        } else {
            std::cout << "[TTS] SAPI ready\n";
        }
    }
#endif

    if (backend == Backend::ELEVENLABS && !el_key_.empty())
        std::cout << "[TTS] ElevenLabs configured as primary\n";

    ready_ = true;
    return true;
}

void TTS::shutdown() {
#ifdef _WIN32
    if (sapi_voice_) {
        static_cast<ISpVoice*>(sapi_voice_)->Release();
        sapi_voice_ = nullptr;
        CoUninitialize();
    }
#endif
    ready_ = false;
}

void TTS::speak(const std::string& text) {
    if (!ready_) return;
    std::string clean = clean_for_speech(text);
    if (clean.empty()) return;
    std::cout << "[JARVIS] " << clean << "\n";

    if (backend_ == Backend::ELEVENLABS && !el_key_.empty()) {
        try {
            speak_elevenlabs(clean);
            return;
        } catch (const std::exception& e) {
            std::cerr << "[TTS] ElevenLabs: " << e.what() << " — using SAPI\n";
        }
    }
    speak_sapi(clean);
}

void TTS::set_rate(int wpm) {
    rate_ = wpm;
#ifdef _WIN32
    if (sapi_voice_) {
        int r = std::clamp(static_cast<int>((wpm - 150) / 20), -10, 10);
        static_cast<ISpVoice*>(sapi_voice_)->SetRate(r);
    }
#endif
}

void TTS::set_volume(int percent) {
    volume_ = std::clamp(percent, 0, 100);
#ifdef _WIN32
    if (sapi_voice_)
        static_cast<ISpVoice*>(sapi_voice_)->SetVolume(static_cast<USHORT>(volume_));
#endif
}

void TTS::speak_sapi(const std::string& text) {
#ifdef _WIN32
    if (!sapi_voice_) return;
    // Convert UTF-8 to wide string
    int wlen = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    std::wstring wtext(wlen, 0);
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, wtext.data(), wlen);
    // SPF_DEFAULT = synchronous (blocks until done)
    static_cast<ISpVoice*>(sapi_voice_)->Speak(wtext.c_str(), SPF_DEFAULT, nullptr);
#endif
}

void TTS::speak_elevenlabs(const std::string& /*text*/) {
    throw std::runtime_error("ElevenLabs not yet implemented — falling back to SAPI");
}

std::string TTS::clean_for_speech(const std::string& text) const {
    std::string s = text;
    // Remove [ACTION:tag] patterns
    s = std::regex_replace(s,
        std::regex("\\[[A-Z_]+(?::[^\\]]*)?\\]", std::regex_constants::icase), "");
    // Remove URLs
    s = std::regex_replace(s, std::regex("https?://\\S+"), "");
    s = std::regex_replace(s, std::regex("<[^>]+>"), "");
    // Remove markdown
    s = std::regex_replace(s, std::regex("\\*{1,3}([^*\\n]+)\\*{1,3}"), "$1");
    // Collapse whitespace
    s = std::regex_replace(s, std::regex("\\s+"), " ");
    while (!s.empty() && s.front() == ' ') s.erase(s.begin());
    while (!s.empty() && s.back()  == ' ') s.pop_back();
    return s;
}