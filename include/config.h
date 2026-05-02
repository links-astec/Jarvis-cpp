#pragma once
#include <string>
#include <unordered_map>

/**
 * Config — loads key=value pairs from a .env file.
 * Singleton — call Config::instance().load() once at startup.
 */
class Config {
public:
    static Config& instance();

    void load(const std::string& path = ".env");

    std::string get(const std::string& key,
                    const std::string& default_val = "") const;

    int   get_int  (const std::string& key, int   default_val = 0)     const;
    float get_float(const std::string& key, float default_val = 0.0f)  const;
    bool  get_bool (const std::string& key, bool  default_val = false) const;

private:
    Config() = default;
    std::unordered_map<std::string, std::string> values_;
};

#define CFG Config::instance()
