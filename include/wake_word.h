#pragma once
#include <string>
#include <functional>
#include <atomic>
#include <thread>
#include "audio.h"

/**
 * WakeWord — listens continuously for a trigger phrase.
 *
 * Mode 1: Energy-based (default, no dependencies)
 *   Activates when sustained microphone energy exceeds a threshold.
 *   Fast and reliable for quiet environments.
 *
 * Mode 2: ONNX model (if compiled with JARVIS_USE_ONNX)
 *   Uses openWakeWord's hey_jarvis.onnx model via onnxruntime C API.
 *   More accurate, handles background noise.
 *   Download model: https://github.com/dscripka/openWakeWord
 */
class WakeWord {
public:
    using DetectedCallback = std::function<void()>;

    explicit WakeWord(Audio& audio);
    ~WakeWord();

    /**
     * @param model_path  Path to .onnx model file (empty = energy mode)
     */
    bool init(const std::string& model_path = "");

    void start(DetectedCallback on_detected);
    void stop();

    void  set_threshold(float t) { threshold_ = t; }
    float threshold()      const { return threshold_; }
    bool  is_running()     const { return running_; }

private:
    void energy_loop();
    void onnx_loop();

    Audio&            audio_;
    DetectedCallback  callback_;
    std::atomic<bool> running_{false};
    std::thread       thread_;
    float             threshold_ = 0.02f;
    bool              use_onnx_  = false;

#ifdef JARVIS_USE_ONNX
    void* onnx_env_     = nullptr;
    void* onnx_session_ = nullptr;
#endif
};
