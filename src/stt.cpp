#include "stt.h"
#include "config.h"
#include <whisper.h>
#include <iostream>
#include <algorithm>
#include <set>

STT::STT() = default;

STT::~STT() {
    shutdown();
}

bool STT::init(const std::string& model_path,
               const std::string& language,
               int                n_threads)
{
    language_  = language;
    n_threads_ = n_threads;

    std::cout << "[STT] Loading Whisper model: " << model_path << "\n";

    whisper_context_params cparams = whisper_context_default_params();
    cparams.use_gpu = CFG.get_bool("WHISPER_GPU", false);

    ctx_ = whisper_init_from_file_with_params(model_path.c_str(), cparams);
    if (!ctx_) {
        std::cerr << "[STT] Failed to load model: " << model_path << "\n";
        std::cerr << "      Download from: https://huggingface.co/ggerganov/whisper.cpp\n";
        return false;
    }

    std::cout << "[STT] Whisper ready\n";
    return true;
}

void STT::shutdown() {
    if (ctx_) {
        whisper_free(ctx_);
        ctx_ = nullptr;
    }
}

std::string STT::transcribe(const std::vector<float>& audio) {
    if (!ctx_ || audio.empty()) return "";

    whisper_full_params params = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
    params.language             = language_.c_str();
    params.n_threads            = n_threads_;
    params.print_progress       = false;
    params.print_realtime       = false;
    params.print_special        = false;
    params.print_timestamps     = false;
    params.no_context           = true;    // avoid hallucination loops
    params.single_segment       = false;
    params.token_timestamps     = false;
    params.no_speech_thold      = 0.6f;   // stricter silence filtering
    params.logprob_thold        = -1.0f;
    params.suppress_blank       = true;

    if (whisper_full(ctx_, params, audio.data(), static_cast<int>(audio.size())) != 0) {
        std::cerr << "[STT] Transcription failed\n";
        return "";
    }

    // Collect all segments
    std::string result;
    const int n_segments = whisper_full_n_segments(ctx_);
    for (int i = 0; i < n_segments; ++i) {
        const char* text = whisper_full_get_segment_text(ctx_, i);
        if (text) result += text;
    }

    // Trim whitespace
    while (!result.empty() && std::isspace(static_cast<unsigned char>(result.front())))
        result.erase(result.begin());
    while (!result.empty() && std::isspace(static_cast<unsigned char>(result.back())))
        result.pop_back();

    if (is_hallucination(result)) return "";

    if (!result.empty())
        std::cout << "[STT] You: " << result << "\n";

    return result;
}

std::string STT::listen(Audio& audio,
                         float  max_seconds,
                         float  silence_threshold,
                         float  min_speech_sec)
{
    std::cout << "[STT] Recording...\n";
    auto pcm = audio.capture(max_seconds, silence_threshold, min_speech_sec);

    if (pcm.size() < static_cast<size_t>(Audio::SAMPLE_RATE) * 0.3f) {
        return "";  // too short
    }

    return transcribe(pcm);
}

bool STT::is_hallucination(const std::string& text) const {
    // Whisper commonly hallucinates these phrases on silence
    static const std::set<std::string> known = {
        "thank you", "thanks for watching", "you", ".", "",
        "bye", "goodbye", "subscribe", "please", "okay", "ok",
        "thank you for watching", "thanks", "see you next time",
        "like and subscribe", "bye bye"
    };

    std::string lower = text;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);

    // Strip punctuation for comparison
    std::string stripped;
    for (char c : lower)
        if (std::isalpha(c) || c == ' ') stripped += c;

    // Trim
    while (!stripped.empty() && stripped.front() == ' ') stripped.erase(stripped.begin());
    while (!stripped.empty() && stripped.back()  == ' ') stripped.pop_back();

    return known.count(stripped) > 0;
}