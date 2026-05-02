#include "audio.h"
#include <portaudio.h>
#include <iostream>
#include <cmath>
#include <cstring>
#include <thread>
#include <chrono>

// ── Internal state ─────────────────────────────────────────────────────────────
struct Audio::Impl {
    PaStream* capture_stream = nullptr;
    PaStream* playback_stream = nullptr;

    // Streaming (wake word)
    PaStream*        stream_handle = nullptr;
    StreamCallback   stream_cb;

    static int stream_callback(const void* input, void* /*output*/,
                               unsigned long frames,
                               const PaStreamCallbackTimeInfo* /*ti*/,
                               PaStreamCallbackFlags /*flags*/,
                               void* user_data)
    {
        auto* impl = static_cast<Impl*>(user_data);
        if (impl->stream_cb && input) {
            impl->stream_cb(static_cast<const float*>(input),
                            static_cast<int>(frames));
        }
        return paContinue;
    }
};

Audio::Audio() : impl_(new Impl) {}

Audio::~Audio() {
    shutdown();
    delete impl_;
}

bool Audio::init() {
    PaError err = Pa_Initialize();
    if (err != paNoError) {
        std::cerr << "[Audio] PortAudio init failed: " << Pa_GetErrorText(err) << "\n";
        return false;
    }
    initialized_ = true;
    std::cout << "[Audio] PortAudio initialized. Default input: "
              << Pa_GetDeviceInfo(Pa_GetDefaultInputDevice())->name << "\n";
    return true;
}

void Audio::shutdown() {
    stop_stream();
    if (initialized_) {
        Pa_Terminate();
        initialized_ = false;
    }
}

// ── Capture (blocking) ─────────────────────────────────────────────────────────

std::vector<float> Audio::capture(float max_seconds,
                                  float silence_threshold,
                                  float min_speech_sec)
{
    const int chunk_ms   = 100;
    const int chunk_size = SAMPLE_RATE * chunk_ms / 1000;
    const int max_chunks = static_cast<int>(max_seconds * 1000 / chunk_ms);
    const int min_speech_chunks = static_cast<int>(min_speech_sec * 1000 / chunk_ms);
    const int silence_chunks_needed = 18; // ~1.8 seconds of silence

    PaStreamParameters params{};
    params.device                    = Pa_GetDefaultInputDevice();
    params.channelCount              = CHANNELS;
    params.sampleFormat              = paFloat32;
    params.suggestedLatency          =
        Pa_GetDeviceInfo(params.device)->defaultLowInputLatency;

    PaStream* stream = nullptr;
    PaError err = Pa_OpenStream(&stream, &params, nullptr,
                                SAMPLE_RATE, chunk_size, paClipOff, nullptr, nullptr);
    if (err != paNoError) {
        std::cerr << "[Audio] capture open failed: " << Pa_GetErrorText(err) << "\n";
        return {};
    }

    Pa_StartStream(stream);

    std::vector<float> all_audio;
    all_audio.reserve(SAMPLE_RATE * static_cast<int>(max_seconds));

    std::vector<float> chunk(chunk_size);
    int  silent_count  = 0;
    int  speech_chunks = 0;
    bool has_speech    = false;

    for (int i = 0; i < max_chunks; ++i) {
        Pa_ReadStream(stream, chunk.data(), chunk_size);
        all_audio.insert(all_audio.end(), chunk.begin(), chunk.end());

        // RMS energy
        float rms = 0.0f;
        for (float s : chunk) rms += s * s;
        rms = std::sqrt(rms / chunk_size);

        if (rms > silence_threshold) {
            has_speech = true;
            ++speech_chunks;
            silent_count = 0;
        } else if (has_speech) {
            ++silent_count;
        }

        if (has_speech && speech_chunks >= min_speech_chunks
            && silent_count >= silence_chunks_needed) {
            break;
        }
    }

    Pa_StopStream(stream);
    Pa_CloseStream(stream);

    return all_audio;
}

// ── Streaming (wake word) ──────────────────────────────────────────────────────

bool Audio::start_stream(int frames_per_buffer, StreamCallback cb) {
    impl_->stream_cb = cb;

    PaStreamParameters params{};
    params.device                    = Pa_GetDefaultInputDevice();
    params.channelCount              = CHANNELS;
    params.sampleFormat              = paFloat32;
    params.suggestedLatency          =
        Pa_GetDeviceInfo(params.device)->defaultLowInputLatency;

    PaError err = Pa_OpenStream(&impl_->stream_handle,
                                &params, nullptr,
                                SAMPLE_RATE, frames_per_buffer,
                                paClipOff,
                                Impl::stream_callback, impl_);
    if (err != paNoError) {
        std::cerr << "[Audio] stream open failed: " << Pa_GetErrorText(err) << "\n";
        return false;
    }

    Pa_StartStream(impl_->stream_handle);
    return true;
}

void Audio::stop_stream() {
    if (impl_->stream_handle) {
        Pa_StopStream(impl_->stream_handle);
        Pa_CloseStream(impl_->stream_handle);
        impl_->stream_handle = nullptr;
    }
}

// ── Playback ───────────────────────────────────────────────────────────────────

bool Audio::play_file(const std::string& path) {
    // On Windows, use PlaySound for WAV or MCI for MP3
    // Simple approach: shell out to Windows Media Player or use MCI
#ifdef _WIN32
    std::string cmd = "powershell -WindowStyle Hidden -Command "
                      "\"(New-Object Media.SoundPlayer '" + path + "').PlaySync()\"";
    // For MP3, use wmplayer silently
    if (path.find(".mp3") != std::string::npos) {
        cmd = "powershell -WindowStyle Hidden -Command \""
              "$player = New-Object System.Windows.Media.MediaPlayer;"
              "$player.Open([uri]'" + path + "');"
              "$player.Play();"
              "Start-Sleep -s 60\"";
    }
    system(cmd.c_str());
    return true;
#else
    std::cerr << "[Audio] play_file not implemented on this platform\n";
    return false;
#endif
}
