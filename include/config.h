#ifndef CONFIG_H
#define CONFIG_H

#include <cstdlib>
#include <functional>
#include <string>

/// Runtime configuration, read from environment variables at startup.
///
/// | Variable       | Default                 | Meaning                                  |
/// |----------------|-------------------------|------------------------------------------|
/// | PORT           | 8080                    | TCP port the HTTP server listens on      |
/// | DB_PATH        | feedrank.db             | SQLite database file path                |
/// | CORS_ORIGIN    | http://localhost:5173   | Allowed browser origin ("*" for any)     |
/// | FEEDRANK_DEV   | 0                       | 1/true enables dev-only routes (seeding) |
struct Config {
    int port = 8080;
    std::string db_path = "feedrank.db";
    std::string cors_origin = "http://localhost:5173";
    bool dev_mode = false;

    /// Looks up an environment variable; returns nullptr when unset.
    using EnvLookup = std::function<const char*(const char*)>;

    /// Builds a Config from the environment, falling back to defaults for unset
    /// or empty variables.
    /// @throws std::invalid_argument if a variable is set to an invalid value.
    static Config fromEnv(const EnvLookup& lookup = [](const char* key) { return std::getenv(key); });
};

#endif
