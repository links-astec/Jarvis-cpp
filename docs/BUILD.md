# JARVIS C++ — Complete Build Guide (Windows)

Work through each step in order. Don't skip ahead.
Total time: about 45-60 minutes on first build.

---

## Prerequisites Check

You already have:
- Visual Studio 2022 Build Tools (cl is working)
- CMake not yet installed

---

## STEP 1 — Install CMake

1. Go to https://cmake.org/download/
2. Under "Binary distributions", find the Windows row
3. Download the file ending in `windows-x86_64.msi`
4. Run the installer
5. On the "Install Options" screen select:
   "Add CMake to the system PATH for all users"
6. Finish installing

Verify — close your current command prompt, then open
Start menu and search for "x64 Native Tools Command Prompt for VS 2022"
(not the regular Developer Command Prompt — you want x64 specifically)

```
cmake --version
```

Should print something like: cmake version 3.28.1

If it still says not recognized, reboot and try again.

---

## STEP 2 — Install Git

Check first:
```
git --version
```

If not installed, download from https://git-scm.com/download/win
Use all default options.

---

## STEP 3 — Create Your Project Folder

In the x64 Native Tools Command Prompt:

```cmd
mkdir C:\projects
cd C:\projects
```

Extract your jarvis_cpp folder here. Final path:
```
C:\projects\jarvis_cpp\
```

---

## STEP 4 — Install vcpkg

```cmd
cd C:\projects
git clone https://github.com/microsoft/vcpkg.git
cd vcpkg
bootstrap-vcpkg.bat
vcpkg integrate install
```

The last command should print:
```
Applied user-wide integration for this vcpkg root.
```

If it asks for elevation, run the prompt as Administrator.

---

## STEP 5 — Install PortAudio

```cmd
cd C:\projects\vcpkg
vcpkg install portaudio:x64-windows
```

Takes 3-5 minutes. Done when you see:
```
portaudio:x64-windows is now installed.
```

---

## STEP 6 — Clone and Build whisper.cpp

```cmd
cd C:\projects
git clone https://github.com/ggerganov/whisper.cpp
cd whisper.cpp
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

The build step takes 5-10 minutes.

When done, find where whisper.lib ended up:
```cmd
dir build\src\Release\whisper.lib
```

If that path doesn't exist try:
```cmd
dir build\Release\whisper.lib
```

Write down whichever path has the file. You need it in Step 10.

---

## STEP 7 — Clone and Build llama.cpp

```cmd
cd C:\projects
git clone https://github.com/ggerganov/llama.cpp
cd llama.cpp
cmake -B build -DCMAKE_BUILD_TYPE=Release -DLLAMA_BUILD_TESTS=OFF -DLLAMA_BUILD_EXAMPLES=OFF
cmake --build build --config Release
```

Takes 5-10 minutes.

Find where llama.lib ended up:
```cmd
dir build\src\Release\llama.lib
dir build\Release\llama.lib
```

Write down the path. Also find where llama.h is:
```cmd
dir C:\projects\llama.cpp\include\llama.h
dir C:\projects\llama.cpp\llama.h
```

Write down whichever exists.

---

## STEP 8 — Download Model Files

```cmd
cd C:\projects\jarvis_cpp
mkdir models
cd models
```

### Whisper model (speech recognition, 460MB):

```cmd
curl -L -o ggml-small.en.bin "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-small.en.bin"
```

If curl fails or is slow, paste that URL in your browser and save
the file to C:\projects\jarvis_cpp\models\

### LLM model (AI brain, ~2GB):

1. Go to this URL in your browser:
   https://huggingface.co/bartowski/Llama-3.2-3B-Instruct-GGUF/tree/main

2. Find the file: Llama-3.2-3B-Instruct-Q4_K_M.gguf

3. Click the download icon on that row

4. Save to C:\projects\jarvis_cpp\models\

5. Rename it to llama3.gguf

Confirm both files are there:
```cmd
dir C:\projects\jarvis_cpp\models
```  


You should see ggml-small.en.bin and llama3.gguf.

---

## STEP 9 — Configure .env

```cmd
cd C:\projects\jarvis_cpp
copy .env.example .env
notepad .env
```

Make sure these lines are set — use forward slashes:
```
WHISPER_MODEL_PATH= 
LLM_MODEL_PATH=models/llama3.gguf
WAKE_WORD_MODEL=
```

Save and close Notepad.

---

## STEP 10 — Build JARVIS

Run this from C:\projects\jarvis_cpp in the x64 Native Tools prompt.

Replace the WHISPER_LIB and LLAMA_LIB paths with the actual paths
you found in Steps 6 and 7. Replace LLAMA_INCLUDE_DIR too.

```cmd
cd C:\projects\jarvis_cpp

cmake -B build ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_TOOLCHAIN_FILE=C:/projects/vcpkg/scripts/buildsystems/vcpkg.cmake ^
  -DWHISPER_INCLUDE_DIR=C:/projects/whisper.cpp ^
  -DWHISPER_LIB=C:/projects/whisper.cpp/build/src/Release/whisper.lib ^
  -DLLAMA_INCLUDE_DIR=C:/projects/llama.cpp/include ^
  -DLLAMA_LIB=C:/projects/llama.cpp/build/src/Release/llama.lib

cmake --build build --config Release
```

When it succeeds:
```
[100%] Linking CXX executable JARVIS.exe
[100%] Built target JARVIS
```

Executable is at:
```
C:\projects\jarvis_cpp\build\bin\Release\JARVIS.exe
```

---

## STEP 11 — Run It

```cmd
cd C:\projects\jarvis_cpp
build\bin\Release\JARVIS.exe
```

Expected output:
```
Starting JARVIS...
==============================
[Config] Loaded 12 settings from .env
[Audio] PortAudio initialized.
[WakeWord] Energy-based mode (threshold: 0.02)
[STT] Loading Whisper model: models/ggml-small.en.bin
[STT] Whisper ready
[Brain] Loading model: models/llama3.gguf
[Brain] LLM ready (2048 token context)
[TTS] SAPI ready (voice: Microsoft Zira)
[Assistant] Initialized
JARVIS: Hello! JARVIS online. How can I help?
[waiting] Waiting for wake word...
```

Speak and JARVIS will respond. Any sound above the energy threshold activates it.

---

## Common Errors and Fixes

ERROR: whisper.h not found or llama.h not found
CMake cannot find the repos. Check the paths are exactly right:
```cmd
dir C:\projects\whisper.cpp\whisper.h
dir C:\projects\llama.cpp\include\llama.h
```
Use whichever path actually has the file in your cmake command.

ERROR: cannot open input file whisper.lib
The whisper.cpp build did not complete. Run again:
```cmd
cd C:\projects\whisper.cpp
cmake --build build --config Release
```

ERROR: portaudio not found
Run these again then re-run cmake:
```cmd
cd C:\projects\vcpkg
vcpkg install portaudio:x64-windows
vcpkg integrate install
```

ERROR: not recognized as an internal or external command (cmake)
You are in the wrong prompt. Close it and open
"x64 Native Tools Command Prompt for VS 2022" from the Start menu.

JARVIS is very slow responding (30+ seconds)
This is the LLM running on CPU. Two options:
Option A - Download the smaller 1B model instead of 3B:
  https://huggingface.co/bartowski/Llama-3.2-1B-Instruct-GGUF
  Get Llama-3.2-1B-Instruct-Q4_K_M.gguf, rename to llama3.gguf
  About 3x faster, slightly less capable

Option B - Enable GPU acceleration (see section below)

---

## Optional: GPU Acceleration (NVIDIA only)

Install CUDA Toolkit from:
https://developer.nvidia.com/cuda-downloads
Choose: Windows, x86_64, 11, exe (local). Reboot after.

Rebuild whisper.cpp with CUDA:
```cmd
cd C:\projects\whisper.cpp
cmake -B build -DCMAKE_BUILD_TYPE=Release -DWHISPER_CUDA=ON
cmake --build build --config Release
```

Rebuild llama.cpp with CUDA:
```cmd
cd C:\projects\llama.cpp
cmake -B build -DCMAKE_BUILD_TYPE=Release -DGGML_CUDA=ON -DLLAMA_BUILD_TESTS=OFF
cmake --build build --config Release
```

Update your .env:
```
WHISPER_GPU=true
LLM_GPU_LAYERS=32
```

Start with LLM_GPU_LAYERS=32. If JARVIS crashes on startup, reduce to 20.
If it works fine, try increasing to 40 or 50.

---

## Optional: Real Wake Word Detection

Instead of any-sound activation, add "Hey JARVIS" detection.

1. Download onnxruntime from:
   https://github.com/microsoft/onnxruntime/releases
   Get: onnxruntime-win-x64-*.zip
   Extract to: C:\projects\jarvis_cpp\lib\onnxruntime\

2. Download the wake word model from:
   https://github.com/dscripka/openWakeWord/tree/main/openwakeword/resources/models
   Download hey_jarvis.onnx
   Save to: C:\projects\jarvis_cpp\models\hey_jarvis.onnx

3. Rebuild with ONNX enabled:
```cmd
cd C:\projects\jarvis_cpp

cmake -B build ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_TOOLCHAIN_FILE=C:/projects/vcpkg/scripts/buildsystems/vcpkg.cmake ^
  -DWHISPER_INCLUDE_DIR=C:/projects/whisper.cpp ^
  -DWHISPER_LIB=C:/projects/whisper.cpp/build/src/Release/whisper.lib ^
  -DLLAMA_INCLUDE_DIR=C:/projects/llama.cpp/include ^
  -DLLAMA_LIB=C:/projects/llama.cpp/build/src/Release/llama.lib ^
  -DJARVIS_USE_ONNX=ON

cmake --build build --config Release
```

4. Update .env:
```
WAKE_WORD_MODEL=models/hey_jarvis.onnx
```

---

## Putting It on GitHub

```cmd
cd C:\projects\jarvis_cpp
git init
git add .
git commit -m "feat: JARVIS C++ native voice assistant"
```

Create a new repo on GitHub (do not initialize with README),
then push:
```cmd
git remote add origin https://github.com/YOURUSERNAME/jarvis-cpp.git
git branch -M main
git push -u origin main
```

The .gitignore already excludes your .env file and model files.
Anyone cloning it will see the README which explains how to download models.

---

## Final Folder Layout

```
C:\projects\
├── jarvis_cpp\
│   ├── build\bin\Release\JARVIS.exe
│   ├── include\
│   ├── src\
│   ├── models\
│   │   ├── ggml-small.en.bin
│   │   └── llama3.gguf
│   ├── .env
│   └── CMakeLists.txt
├── whisper.cpp\
├── llama.cpp\
└── vcpkg\
```
