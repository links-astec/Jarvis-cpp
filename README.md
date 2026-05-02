# JARVIS — C++ Native Voice Assistant

A high-performance, fully local voice assistant for Windows built in C++17.
Native reimplementation of the Python prototype — no Python runtime, no virtual environment, single `.exe`.

## Architecture

```
┌─────────────────────────────────────────────────────┐
│                    JARVIS.exe                        │
│                                                      │
│  ┌──────────┐   ┌──────────┐   ┌──────────────────┐ │
│  │ WakeWord │──▶│   STT    │──▶│      Brain       │ │
│  │ energy / │   │whisper.cpp│  │   llama.cpp      │ │
│  │  onnx    │   │  local   │   │   local GGUF     │ │
│  └──────────┘   └──────────┘   └────────┬─────────┘ │
│                                          │           │
│  ┌──────────────────────────┐   ┌────────▼─────────┐ │
│  │        Actions           │◀──│    parse tags    │ │
│  │  Win32 / ShellExecute    │   └──────────────────┘ │
│  └──────────────────────────┘                        │
│                    │                                  │
│             ┌──────▼──────┐                          │
│             │     TTS     │                          │
│             │  SAPI / EL  │                          │
│             └─────────────┘                          │
└─────────────────────────────────────────────────────┘
```

## Stack

| Component | Library | Notes |
|-----------|---------|-------|
| STT | [whisper.cpp](https://github.com/ggerganov/whisper.cpp) | Local, no API |
| LLM | [llama.cpp](https://github.com/ggerganov/llama.cpp) | Local GGUF models |
| Wake Word | Energy-based / [openWakeWord](https://github.com/dscripka/openWakeWord) ONNX | No account needed |
| TTS | Windows SAPI (built-in) / ElevenLabs (optional) | Offline by default |
| Audio | [PortAudio](http://www.portaudio.com/) | Cross-platform mic capture |
| UI | Win32 API | Native, no dependencies |
| Build | CMake 3.20+ | MSVC or MinGW |

## Prerequisites

### 1. Clone dependencies alongside this repo

```
projects/
├── jarvis_cpp/          ← this repo
├── whisper.cpp/         ← git clone https://github.com/ggerganov/whisper.cpp
└── llama.cpp/           ← git clone https://github.com/ggerganov/llama.cpp
```

### 2. Build whisper.cpp

```cmd
cd ../whisper.cpp
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

### 3. Build llama.cpp

```cmd
cd ../llama.cpp
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

### 4. Install PortAudio

```cmd
vcpkg install portaudio:x64-windows
```
Or download from http://www.portaudio.com/

### 5. Download models

```cmd
mkdir models

# Whisper (STT) — small English model (~460MB)
curl -L https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-small.en.bin -o models/ggml-small.en.bin

# LLaMA 3 (LLM) — 3B quantized (~2GB)
# Download from: https://huggingface.co/bartowski/Llama-3.2-3B-Instruct-GGUF
# Pick: Llama-3.2-3B-Instruct-Q4_K_M.gguf → rename to models/llama3.gguf

# Wake word (optional)
# Download hey_jarvis.onnx from openWakeWord releases → models/hey_jarvis.onnx
```

## Build

```cmd
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

Executable: `build/bin/JARVIS.exe`

## Configuration

```cmd
copy .env.example .env
# Edit .env with your settings
```

## Running

```cmd
build\bin\JARVIS.exe
# or with custom .env path:
build\bin\JARVIS.exe C:\path\to\.env
```

## Voice Commands

Same command set as the Python version. Say the wake word then speak naturally.

| Say | Does |
|-----|------|
| "Search for X" | Opens Google search |
| "Open Chrome" | Launches Chrome |
| "What time is it" | Speaks current time |
| "Set a timer for 5 minutes" | Background countdown timer |
| "Volume up / down / mute" | Controls system volume |
| "Lock the screen" | Locks Windows |
| "What's my battery level" | Speaks battery status |
| "Clear memory" | Resets conversation |
| "Goodbye" | Exits JARVIS |

## Project Structure

```
jarvis_cpp/
├── CMakeLists.txt
├── .env.example
├── include/
│   ├── config.h        — .env loader
│   ├── audio.h         — PortAudio wrapper
│   ├── wake_word.h     — energy + ONNX detector
│   ├── stt.h           — whisper.cpp STT
│   ├── brain.h         — llama.cpp LLM
│   ├── tts.h           — SAPI + ElevenLabs TTS
│   ├── actions.h       — Win32 action dispatcher
│   ├── assistant.h     — pipeline orchestrator
│   └── ui/
│       ├── window.h    — Win32 dashboard window
│       └── tray.h      — system tray icon
├── src/
│   ├── main.cpp
│   ├── config.cpp
│   ├── audio.cpp
│   ├── wake_word.cpp
│   ├── stt.cpp
│   ├── brain.cpp
│   ├── tts.cpp
│   ├── actions.cpp
│   ├── assistant.cpp
│   └── ui/
│       ├── window.cpp
│       └── tray.cpp
├── models/             — model files (not committed)
└── docs/
    └── architecture.md
```

## Differences from Python Version

| Feature | Python | C++ |
|---------|--------|-----|
| Startup time | ~5-10s | <1s |
| RAM usage | ~600MB | ~200MB |
| Distribution | venv required | Single .exe |
| Wake word | openWakeWord Python | Energy / ONNX C API |
| LLM | Ollama (separate process) | llama.cpp (in-process) |
| TTS | pyttsx3 / ElevenLabs | SAPI / ElevenLabs |
| UI | Tkinter | Win32 API |
| Build | No build step | CMake + MSVC |

## Status

- [x] Config loader
- [x] PortAudio capture
- [x] whisper.cpp STT integration
- [x] llama.cpp Brain integration
- [x] Windows SAPI TTS
- [x] Actions dispatcher (30+ commands)
- [x] Assistant pipeline
- [x] Energy-based wake word
- [ ] Win32 dashboard UI (in progress)
- [ ] System tray icon (in progress)
- [ ] ONNX wake word (planned)
- [ ] ElevenLabs TTS via WinHTTP (planned)

## License

MIT
