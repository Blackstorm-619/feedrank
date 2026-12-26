#ifndef API_H
#define API_H

#include <crow_all.h>

#include "config.h"
#include "database.h"
#include "feed.h"
#include "request_logger.h"

/// HTTP layer: maps REST routes onto Database and FeedManager.
///
/// All errors use one shape: {"error": {"code": "<slug>", "message": "<text>"}}
/// with codes bad_request, validation_error, not_found, conflict, forbidden, internal.
class FeedRankAPI {
public:
    FeedRankAPI(Database& database, FeedManager& feed_mgr, const Config& config);

    /// Starts the (blocking, multithreaded) HTTP server on config.port.
    void run();

private:
    using App = crow::App<RequestLogger, crow::CORSHandler>;

    void setupCors();
    void setupRoutes();

    App app;
    Database& db;
    FeedManager& feed_manager;
    Config config;
};

#endif
