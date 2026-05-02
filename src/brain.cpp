#include "brain.h"
#include "config.h"
#include <llama.h>
#include <iostream>
#include <sstream>
#include <algorithm>

static const std::string DEFAULT_SYSTEM_PROMPT = R"(You are JARVIS, a personal desktop assistant on Windows. Keep responses SHORT — one sentence — since they are spoken aloud via TTS.

CRITICAL: When the user asks to open, search, or find something, use the action tag. NEVER write URLs as plain text.

KEY TAGS:
[SEARCH:query]    [URL:https://...]    [YOUTUBE:query]
[OPEN:appname]    [VOLUME:up/down]     [WEATHER:city]
[TIME]            [DATE]               [SYSINFO]
[BATTERY]         [SLEEP]              [LOCK]
[TIMER:secs|lbl]  [CALC:expr]

RULES: Use tags for actions. Keep reply to one sentence. Confirm briefly then include tag.

EXAMPLES:
User: search for OpenEI → "Searching now. [SEARCH:OpenEI]"
User: what time is it  → "Checking. [TIME]"
User: open chrome      → "Opening Chrome. [OPEN:chrome.exe]"
)";

Brain::Brain() = default;
Brain::~Brain() { shutdown(); }

bool Brain::init(const std::string& model_path,
                 int n_ctx, int n_threads, int n_gpu_layers)
{
    n_threads_     = n_threads;
    system_prompt_ = DEFAULT_SYSTEM_PROMPT;

    std::cout << "[Brain] Loading: " << model_path << "\n";

    llama_backend_init();

    llama_model_params mparams = llama_model_default_params();
    mparams.n_gpu_layers = n_gpu_layers;

    // API changed: llama_model_load_from_file (newer) vs llama_load_model_from_file (older)
    // Try the newer name first via a typedef trick — use the deprecated one with suppression
    #pragma warning(push)
    #pragma warning(disable: 4996)
    model_ = llama_load_model_from_file(model_path.c_str(), mparams);
    #pragma warning(pop)

    if (!model_) {
        std::cerr << "[Brain] Failed to load model: " << model_path << "\n";
        return false;
    }

    llama_context_params cparams = llama_context_default_params();
    cparams.n_ctx     = static_cast<uint32_t>(n_ctx);
    cparams.n_threads = static_cast<uint32_t>(n_threads);

    #pragma warning(push)
    #pragma warning(disable: 4996)
    ctx_ = llama_new_context_with_model(
        static_cast<llama_model*>(model_), cparams);
    #pragma warning(pop)

    if (!ctx_) {
        std::cerr << "[Brain] Failed to create context\n";
        return false;
    }

    std::cout << "[Brain] LLM ready (" << n_ctx << " token context, "
              << n_threads << " threads)\n";
    return true;
}

void Brain::shutdown() {
    if (ctx_) {
        llama_free(static_cast<llama_context*>(ctx_));
        ctx_ = nullptr;
    }
    if (model_) {
        #pragma warning(push)
        #pragma warning(disable: 4996)
        llama_free_model(static_cast<llama_model*>(model_));
        #pragma warning(pop)
        model_ = nullptr;
    }
    llama_backend_free();
}

void Brain::set_system_prompt(const std::string& prompt) {
    system_prompt_ = prompt;
}

void Brain::reset_memory() {
    history_.clear();
    // KV cache will naturally be overwritten on next think() call
    // since we always re-encode the full prompt from scratch
    std::cout << "[Brain] Memory cleared\n";
}

std::string Brain::think(const std::string& user_input, TokenCallback on_token) {
    if (!ctx_ || !model_) return "I am not ready yet.";

    history_.push_back({"user", user_input});
    while (static_cast<int>(history_.size()) > max_history_ * 2)
        history_.erase(history_.begin());

    std::string prompt = apply_chat_template(history_);

    auto* lctx   = static_cast<llama_context*>(ctx_);
    auto* lmodel = static_cast<llama_model*>(model_);

    // Get the vocab — newer API requires llama_vocab* for token operations
    const llama_vocab* vocab = llama_model_get_vocab(lmodel);

    // Tokenize
    std::vector<llama_token> tokens(prompt.size() + 64);
    int n = llama_tokenize(
        vocab,
        prompt.c_str(),
        static_cast<int32_t>(prompt.size()),
        tokens.data(),
        static_cast<int32_t>(tokens.size()),
        /*add_special=*/true,
        /*parse_special=*/true);

    if (n < 0) {
        std::cerr << "[Brain] Tokenization failed (need " << -n << " tokens)\n";
        return "Sorry, input was too long.";
    }
    tokens.resize(n);

    // Note: we re-encode full prompt each call so KV cache is always overwritten

    llama_batch batch = llama_batch_get_one(tokens.data(), n);
    if (llama_decode(lctx, batch) != 0) {
        std::cerr << "[Brain] Decode failed\n";
        return "Sorry, I had trouble processing that.";
    }

    // Sample up to max_new_tokens
    const int max_new_tokens = 256;
    std::string response;

    // Set up a simple sampler chain
    llama_sampler* sampler = llama_sampler_chain_init(llama_sampler_chain_default_params());
    llama_sampler_chain_add(sampler, llama_sampler_init_temp(0.7f));
    llama_sampler_chain_add(sampler, llama_sampler_init_dist(42));

    for (int i = 0; i < max_new_tokens; ++i) {
        llama_token tok = llama_sampler_sample(sampler, lctx, -1);

        if (llama_vocab_is_eog(vocab, tok)) break;

        char buf[64] = {};
        int  len = llama_token_to_piece(vocab, tok, buf, sizeof(buf) - 1, 0, true);
        if (len > 0) {
            std::string piece(buf, len);
            response += piece;
            if (on_token) on_token(piece);
        }

        // Feed token back for next prediction
        llama_batch next = llama_batch_get_one(&tok, 1);
        if (llama_decode(lctx, next) != 0) break;
    }

    llama_sampler_free(sampler);

    // Trim
    while (!response.empty() && std::isspace(static_cast<unsigned char>(response.back())))
        response.pop_back();

    history_.push_back({"assistant", response});
    std::cout << "[Brain] JARVIS: " << response << "\n";
    return response;
}

std::string Brain::apply_chat_template(const std::vector<Message>& msgs) const {
    // Llama 3 instruct format
    std::ostringstream ss;
    ss << "<|begin_of_text|>";
    ss << "<|start_header_id|>system<|end_header_id|>\n\n";
    ss << system_prompt_;
    ss << "<|eot_id|>";
    for (const auto& msg : msgs) {
        ss << "<|start_header_id|>" << msg.role << "<|end_header_id|>\n\n";
        ss << msg.content;
        ss << "<|eot_id|>";
    }
    ss << "<|start_header_id|>assistant<|end_header_id|>\n\n";
    return ss.str();
}