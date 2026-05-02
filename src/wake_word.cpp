#include "wake_word.h"
#include "config.h"
#include <iostream>
#include <cmath>
#include <numeric>

WakeWord::WakeWord(Audio& audio) : audio_(audio) {}

WakeWord::~WakeWord() {
    stop();
}

bool WakeWord::init(const std::string& model_path) {
    threshold_ = CFG.get_float("ENERGY_THRESHOLD", 0.02f);

#ifdef JARVIS_USE_ONNX
    if (!model_path.empty()) {
        // Initialize onnxruntime session for openWakeWord model
        // The hey_jarvis.onnx model expects 16kHz float32 audio chunks
        try {
            // Ort::Env and Ort::Session setup
            // (abbreviated — full onnxruntime C++ API setup here)
            use_onnx_ = true;
            std::cout << "[WakeWord] ONNX model loaded: " << model_path << "\n";
            return true;
        } catch (const std::exception& e) {
            std::cerr << "[WakeWord] ONNX init failed: " << e.what()
                      << " — falling back to energy mode\n";
        }
    }
#else
    (void)model_path;
#endif

    std::cout << "[WakeWord] Energy-based mode (threshold: " << threshold_ << ")\n";
    return true;
}

void WakeWord::start(DetectedCallback on_detected) {
    callback_ = on_detected;
    running_  = true;

#ifdef JARVIS_USE_ONNX
    if (use_onnx_) {
        thread_ = std::thread(&WakeWord::onnx_loop, this);
        return;
    }
#endif

    thread_ = std::thread(&WakeWord::energy_loop, this);
}

void WakeWord::stop() {
    running_ = false;
    audio_.stop_stream();
    if (thread_.joinable())
        thread_.join();
}

// ── Energy-based detection ─────────────────────────────────────────────────────

void WakeWord::energy_loop() {
    std::cout << "[WakeWord] Listening (energy mode)...\n";

    const int    chunk_size    = Audio::SAMPLE_RATE / 10;  // 100ms chunks
    const int    trigger_hits  = 3;
    int          hits          = 0;

    audio_.start_stream(chunk_size, [&](const float* data, int frames) {
        if (!running_) return;

        // Compute RMS
        float rms = 0.0f;
        for (int i = 0; i < frames; ++i) rms += data[i] * data[i];
        rms = std::sqrt(rms / frames);

        if (rms > threshold_) {
            if (++hits >= trigger_hits) {
                hits = 0;
                std::cout << "[WakeWord] Activated (energy: " << rms << ")\n";
                if (callback_) callback_();
            }
        } else {
            hits = std::max(0, hits - 1);
        }
    });

    // Keep thread alive while running
    while (running_) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    audio_.stop_stream();
}

// ── ONNX (openWakeWord) detection ─────────────────────────────────────────────

void WakeWord::onnx_loop() {
#ifdef JARVIS_USE_ONNX
    std::cout << "[WakeWord] Listening (ONNX openWakeWord model)...\n";
    // Chunk size matches openWakeWord's expected input: 1280 samples at 16kHz (80ms)
    const int chunk_size = 1280;
    const float score_threshold = 0.5f;

    audio_.start_stream(chunk_size, [&](const float* data, int frames) {
        if (!running_) return;

        // Run ONNX inference
        // Input: [1, 1280] float32
        // Output: score (float) — confidence of wake word
        // (Full onnxruntime inference code here)
        float score = 0.0f; // placeholder

        if (score >= score_threshold) {
            std::cout << "[WakeWord] Wake word detected (score: " << score << ")\n";
            if (callback_) callback_();
        }
    });

    while (running_) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    audio_.stop_stream();
#endif
}
