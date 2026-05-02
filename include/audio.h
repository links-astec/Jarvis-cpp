#pragma once
#include <vector>
#include <functional>
#include <string>

/**
 * Audio — PortAudio wrapper.
 * Handles microphone capture and audio file playback.
 */
class Audio {
public:
    using StreamCallback = std::function<void(const float* samples, int count)>;

    static constexpr int SAMPLE_RATE = 16000;
    static constexpr int CHANNELS    = 1;

    Audio();
    ~Audio();

    bool init();
    void shutdown();

    /**
     * Record from microphone until silence is detected.
     * Returns mono float32 PCM at 16kHz.
     *
     * @param max_seconds        Hard cap on recording time
     * @param silence_threshold  RMS energy below which is considered silence
     * @param min_speech_sec     Minimum speech before silence triggers stop
     */
    std::vector<float> capture(float max_seconds       = 15.0f,
                               float silence_threshold = 0.008f,
                               float min_speech_sec    = 0.5f);

    /**
     * Start a continuous background stream feeding chunks to callback.
     * Used by WakeWord detector.
     */
    bool start_stream(int frames_per_buffer, StreamCallback cb);
    void stop_stream();

    /**
     * Play an audio file (MP3 or WAV) synchronously.
     */
    bool play_file(const std::string& path);

private:
    struct Impl;
    Impl* impl_ = nullptr;
    bool  initialized_ = false;
};
