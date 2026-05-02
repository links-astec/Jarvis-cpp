#include "assistant.h"
#include "config.h"
#include <iostream>
#include <thread>
#include <csignal>

// Global for signal handler
static Assistant* g_assistant = nullptr;

void signal_handler(int) {
    std::cout << "\nShutting down JARVIS...\n";
    if (g_assistant) g_assistant->stop();
}

int main(int argc, char* argv[]) {
    // Load config
    std::string env_path = ".env";
    if (argc > 1) env_path = argv[1];
    CFG.load(env_path);

    std::cout << "Starting JARVIS...\n";
    std::cout << "==============================\n";

    // Handle Ctrl+C gracefully
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    Assistant assistant;
    g_assistant = &assistant;

    if (!assistant.init()) {
        std::cerr << "JARVIS initialization failed.\n";
        return 1;
    }

    // Run voice loop on main thread
    // (On Windows with GUI, run on background thread instead)
    assistant.run();

    std::cout << "JARVIS stopped.\n";
    return 0;
}
