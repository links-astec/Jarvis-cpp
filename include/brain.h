#pragma once
#include <string>
#include <vector>
#include <functional>

struct llama_model;
struct llama_context;

/**
 * Brain — local LLM inference via llama.cpp.
 *
 * Maintains conversation history for natural multi-turn dialogue.
 * Model files: https://huggingface.co/models?search=gguf
 *   Recommended: Llama-3.2-3B-Instruct.Q4_K_M.gguf (~2GB)
 *   Larger:      Llama-3.1-8B-Instruct.Q4_K_M.gguf (~5GB)
 */
class Brain {
public:
    using TokenCallback = std::function<void(const std::string& token)>;

    Brain();
    ~Brain();

    /**
     * @param model_path  Path to .gguf model file
     * @param n_ctx       Context window size (tokens)
     * @param n_threads   CPU threads for inference
     * @param n_gpu_layers  Layers to offload to GPU (0 = CPU only)
     */
    bool init(const std::string& model_path,
              int n_ctx       = 2048,
              int n_threads   = 4,
              int n_gpu_layers = 0);

    void shutdown();

    /**
     * Generate a response to user input.
     * @param on_token  Optional streaming callback for real-time output
     */
    std::string think(const std::string& user_input,
                      TokenCallback      on_token = nullptr);

    void reset_memory();
    void set_system_prompt(const std::string& prompt);

    bool is_loaded() const { return model_ != nullptr; }

private:
    struct Message {
        std::string role;    // "system" | "user" | "assistant"
        std::string content;
    };

    std::string build_prompt() const;
    std::string apply_chat_template(const std::vector<Message>& msgs) const;

    llama_model*   model_   = nullptr;
    llama_context* ctx_     = nullptr;

    std::string           system_prompt_;
    std::vector<Message>  history_;
    int                   max_history_ = 20;
    int                   n_threads_   = 4;
};
