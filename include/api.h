#ifndef API_H
#define API_H

#include <crow_all.h>

#include "config.h"
#include "database.h"
#include "feed.h"

/// HTTP layer: maps REST routes onto Database and FeedManager.
class FeedRankAPI {
public:
    FeedRankAPI(Database& database, FeedManager& feed_mgr, const Config& config);

    /// Starts the (blocking, multithreaded) HTTP server on config.port.
    void run();

private:
    using App = crow::App<crow::CORSHandler>;

    void setupCors();
    void setupRoutes();

    App app;
    Database& db;
    FeedManager& feed_manager;
    Config config;
};

#endif
