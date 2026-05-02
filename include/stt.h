#pragma once
#include <string>
#include <vector>
#include "audio.h"

struct whisper_context;
struct whisper_full_params;

/**
 * STT — Speech-to-Text via whisper.cpp.
 *
 * Runs entirely locally. No network, no API key.
 * Model files: https://huggingface.co/ggerganov/whisper.cpp
 *   Recommended: ggml-small.en.bin (~460MB, best accuracy/speed tradeoff)
 *   Fast option:  ggml-base.en.bin  (~140MB)
 */
class STT {
public:
    STT();
    ~STT();

    /**
     * @param model_path  Path to ggml .bin model file
     * @param language    ISO language code (default "en")
     * @param n_threads   CPU threads for inference
     */
    bool init(const std::string& model_path,
              const std::string& language = "en",
              int                n_threads = 4);

    void shutdown();

    /**
     * Transcribe pre-recorded audio (mono float32 at 16kHz).
     * Returns empty string if no speech detected.
     */
    std::string transcribe(const std::vector<float>& audio);

    /**
     * Record from mic then transcribe — convenience wrapper.
     */
    std::string listen(Audio& audio,
                       float  max_seconds       = 15.0f,
                       float  silence_threshold = 0.008f,
                       float  min_speech_sec    = 0.5f);

    bool is_loaded() const { return ctx_ != nullptr; }

private:
    // Filter out common Whisper hallucinations
    bool is_hallucination(const std::string& text) const;

    whisper_context* ctx_       = nullptr;
    std::string      language_;
    int              n_threads_ = 4;
};
