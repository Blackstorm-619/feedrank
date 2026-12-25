#include <iostream>
#include <stdexcept>

#include "api.h"
#include "config.h"
#include "database.h"
#include "feed.h"

int main() {
    Config config;
    try {
        config = Config::fromEnv();
    } catch (const std::invalid_argument& e) {
        std::cerr << "Configuration error: " << e.what() << std::endl;
        return 2;
    }

    std::cout << "FeedRank starting\n"
              << "  port        = " << config.port << "\n"
              << "  db_path     = " << config.db_path << "\n"
              << "  cors_origin = " << config.cors_origin << "\n"
              << "  dev_mode    = " << (config.dev_mode ? "on" : "off") << std::endl;

    try {
        Database db(config.db_path);
        if (!db.initialize()) {
            std::cerr << "Failed to initialize database schema" << std::endl;
            return 1;
        }

        FeedManager feed_manager(db);
        FeedRankAPI api(db, feed_manager, config);
        api.run();
    } catch (const std::exception& e) {
        std::cerr << "Fatal: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
