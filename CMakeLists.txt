cmake_minimum_required(VERSION 3.20)
project(JARVIS VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# ── Windows compiler flags ────────────────────────────────────────────────────
if(WIN32)
    add_definitions(
        -DWIN32_LEAN_AND_MEAN
        -DNOMINMAX
        -D_WIN32_WINNT=0x0A00
        -D_CRT_SECURE_NO_WARNINGS
    )
    set(PLATFORM_LIBS
        winmm ole32 oleaut32 uuid comctl32
        sapi shell32 ws2_32 winhttp
        powrprof iphlpapi
    )
endif()

# ── Paths — set defaults relative to this repo, override via -D on command line
# whisper.cpp repo should be cloned at ../whisper.cpp
set(WHISPER_ROOT "${CMAKE_SOURCE_DIR}/../whisper.cpp" CACHE PATH "whisper.cpp root")
set(LLAMA_ROOT   "${CMAKE_SOURCE_DIR}/../llama.cpp"   CACHE PATH "llama.cpp root")

# ── whisper.cpp headers + lib ─────────────────────────────────────────────────
# whisper.h is directly in the repo root
set(WHISPER_INCLUDE_DIRS
    "${WHISPER_ROOT}"
    "${WHISPER_ROOT}/ggml/include"   # ggml.h lives here in newer versions
    "${WHISPER_ROOT}/include"
)

# Find whisper.lib — could be in several places depending on build
find_library(WHISPER_LIB
    NAMES whisper
    PATHS
        "${WHISPER_ROOT}/build/src/Release"
        "${WHISPER_ROOT}/build/Release"
        "${WHISPER_ROOT}/build/src"
        "${WHISPER_ROOT}/build"
    NO_DEFAULT_PATH
    REQUIRED
)
find_library(GGML_LIB
    NAMES ggml
    PATHS
        "${WHISPER_ROOT}/build/ggml/src/Release"
        "${WHISPER_ROOT}/build/src/Release"
        "${WHISPER_ROOT}/build/Release"
        "${WHISPER_ROOT}/build/ggml/src"
        "${WHISPER_ROOT}/build/src"
    NO_DEFAULT_PATH
)

message(STATUS "WHISPER_LIB = ${WHISPER_LIB}")
message(STATUS "GGML_LIB    = ${GGML_LIB}")

# ── llama.cpp headers + lib ───────────────────────────────────────────────────
set(LLAMA_INCLUDE_DIRS
    "${LLAMA_ROOT}/include"
    "${LLAMA_ROOT}"
    "${LLAMA_ROOT}/ggml/include"
    "${LLAMA_ROOT}/common"
)

find_library(LLAMA_LIB
    NAMES llama
    PATHS
        "${LLAMA_ROOT}/build/src/Release"
        "${LLAMA_ROOT}/build/Release"
        "${LLAMA_ROOT}/build/src"
        "${LLAMA_ROOT}/build"
    NO_DEFAULT_PATH
    REQUIRED
)
find_library(LLAMA_GGML_LIB
    NAMES ggml
    PATHS
        "${LLAMA_ROOT}/build/ggml/src/Release"
        "${LLAMA_ROOT}/build/src/Release"
        "${LLAMA_ROOT}/build/Release"
        "${LLAMA_ROOT}/build/ggml/src"
        "${LLAMA_ROOT}/build/src"
    NO_DEFAULT_PATH
)

message(STATUS "LLAMA_LIB      = ${LLAMA_LIB}")
message(STATUS "LLAMA_GGML_LIB = ${LLAMA_GGML_LIB}")

# ── PortAudio (via vcpkg) ─────────────────────────────────────────────────────
find_package(portaudio CONFIG QUIET)
if(NOT portaudio_FOUND)
    find_path(PORTAUDIO_INCLUDE_DIR portaudio.h)
    find_library(PORTAUDIO_LIB NAMES portaudio portaudio_x64)
endif()

# ── Source files ──────────────────────────────────────────────────────────────
set(SOURCES
    src/main.cpp
    src/config.cpp
    src/audio.cpp
    src/wake_word.cpp
    src/stt.cpp
    src/brain.cpp
    src/tts.cpp
    src/actions.cpp
    src/assistant.cpp
    src/ui/window.cpp
    src/ui/tray.cpp
)

add_executable(JARVIS ${SOURCES})

# ── Include directories ───────────────────────────────────────────────────────
target_include_directories(JARVIS PRIVATE
    include
    ${WHISPER_INCLUDE_DIRS}
    ${LLAMA_INCLUDE_DIRS}
)

if(portaudio_FOUND)
    target_link_libraries(JARVIS PRIVATE portaudio)
else()
    target_include_directories(JARVIS PRIVATE ${PORTAUDIO_INCLUDE_DIR})
endif()

# ── Link libraries ────────────────────────────────────────────────────────────
set(ALL_LIBS ${WHISPER_LIB} ${LLAMA_LIB} ${PLATFORM_LIBS})
if(GGML_LIB)
    list(APPEND ALL_LIBS ${GGML_LIB})
endif()
if(LLAMA_GGML_LIB AND NOT LLAMA_GGML_LIB STREQUAL GGML_LIB)
    list(APPEND ALL_LIBS ${LLAMA_GGML_LIB})
endif()
if(NOT portaudio_FOUND AND PORTAUDIO_LIB)
    list(APPEND ALL_LIBS ${PORTAUDIO_LIB})
endif()

target_link_libraries(JARVIS PRIVATE ${ALL_LIBS})

# ── MSVC options ──────────────────────────────────────────────────────────────
if(MSVC)
    target_compile_options(JARVIS PRIVATE /W3 /WX- /utf-8 /wd4005)
endif()

# ── Auto-copy DLLs next to JARVIS.exe after build ────────────────────────────
# Copies all runtime DLLs from whisper.cpp, llama.cpp, and vcpkg
if(WIN32)
    set(DLL_DIRS
        "${WHISPER_ROOT}/build/bin/Release"
        "${WHISPER_ROOT}/build/bin"
        "${LLAMA_ROOT}/build/bin/Release"
        "${LLAMA_ROOT}/build/bin"
    )

    # Collect all DLLs from those directories
    foreach(DLL_DIR ${DLL_DIRS})
        if(EXISTS "${DLL_DIR}")
            file(GLOB DLLS "${DLL_DIR}/*.dll")
            foreach(DLL ${DLLS})
                add_custom_command(TARGET JARVIS POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${DLL}"
                        "$<TARGET_FILE_DIR:JARVIS>"
                    COMMENT "Copying ${DLL}"
                )
            endforeach()
        endif()
    endforeach()

    # Also copy vcpkg portaudio DLL
    set(VCPKG_DLL "${CMAKE_SOURCE_DIR}/../vcpkg/installed/x64-windows/bin/portaudio.dll")
    if(EXISTS "${VCPKG_DLL}")
        add_custom_command(TARGET JARVIS POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${VCPKG_DLL}"
                "$<TARGET_FILE_DIR:JARVIS>"
            COMMENT "Copying portaudio.dll"
        )
    endif()
endif()