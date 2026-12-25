#include "config.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <stdexcept>

namespace {

/// Returns the variable's value, or an empty string when unset.
std::string readVar(const Config::EnvLookup& lookup, const char* key) {
    const char* value = lookup(key);
    return value ? std::string(value) : std::string();
}

int parsePort(const std::string& raw) {
    int port = 0;
    const char* begin = raw.data();
    const char* end = raw.data() + raw.size();
    auto [ptr, ec] = std::from_chars(begin, end, port);
    if (ec != std::errc() || ptr != end || port < 1 || port > 65535) {
        throw std::invalid_argument("PORT must be an integer in 1..65535, got '" + raw + "'");
    }
    return port;
}

bool parseBool(const char* key, std::string raw) {
    std::transform(raw.begin(), raw.end(), raw.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (raw == "1" || raw == "true" || raw == "yes" || raw == "on") return true;
    if (raw == "0" || raw == "false" || raw == "no" || raw == "off") return false;
    throw std::invalid_argument(std::string(key) + " must be a boolean (1/0, true/false), got '" + raw + "'");
}

}  // namespace

Config Config::fromEnv(const EnvLookup& lookup) {
    Config cfg;

    if (auto port = readVar(lookup, "PORT"); !port.empty()) {
        cfg.port = parsePort(port);
    }
    if (auto db_path = readVar(lookup, "DB_PATH"); !db_path.empty()) {
        cfg.db_path = db_path;
    }
    if (auto origin = readVar(lookup, "CORS_ORIGIN"); !origin.empty()) {
        cfg.cors_origin = origin;
    }
    if (auto dev = readVar(lookup, "FEEDRANK_DEV"); !dev.empty()) {
        cfg.dev_mode = parseBool("FEEDRANK_DEV", dev);
    }

    return cfg;
}
