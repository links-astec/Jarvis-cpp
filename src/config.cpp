#include "config.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <iostream>

Config& Config::instance() {
    static Config inst;
    return inst;
}

void Config::load(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "[Config] Could not open: " << path << "\n";
        return;
    }

    std::string line;
    while (std::getline(file, line)) {
        // Strip carriage return (Windows line endings)
        if (!line.empty() && line.back() == '\r')
            line.pop_back();

        // Skip comments and empty lines
        if (line.empty() || line[0] == '#')
            continue;

        auto eq = line.find('=');
        if (eq == std::string::npos)
            continue;

        std::string key   = line.substr(0, eq);
        std::string value = line.substr(eq + 1);

        // Trim whitespace from key
        key.erase(key.find_last_not_of(" \t") + 1);
        key.erase(0, key.find_first_not_of(" \t"));

        // Strip inline comments from value
        auto comment = value.find(" #");
        if (comment != std::string::npos)
            value = value.substr(0, comment);

        // Trim whitespace from value
        value.erase(value.find_last_not_of(" \t") + 1);
        value.erase(0, value.find_first_not_of(" \t"));

        // Strip surrounding quotes if present
        if (value.size() >= 2 &&
            ((value.front() == '"' && value.back() == '"') ||
             (value.front() == '\'' && value.back() == '\''))) {
            value = value.substr(1, value.size() - 2);
        }

        values_[key] = value;
    }

    std::cout << "[Config] Loaded " << values_.size() << " settings from " << path << "\n";
}

std::string Config::get(const std::string& key, const std::string& default_val) const {
    auto it = values_.find(key);
    return (it != values_.end()) ? it->second : default_val;
}

int Config::get_int(const std::string& key, int default_val) const {
    auto val = get(key);
    if (val.empty()) return default_val;
    try { return std::stoi(val); }
    catch (...) { return default_val; }
}

float Config::get_float(const std::string& key, float default_val) const {
    auto val = get(key);
    if (val.empty()) return default_val;
    try { return std::stof(val); }
    catch (...) { return default_val; }
}

bool Config::get_bool(const std::string& key, bool default_val) const {
    auto val = get(key);
    if (val.empty()) return default_val;
    std::transform(val.begin(), val.end(), val.begin(), ::tolower);
    return (val == "true" || val == "1" || val == "yes");
}
