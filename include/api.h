#ifndef API_H
#define API_H

#include <crow_all.h>
#include "database.h"
#include "feed.h"

class FeedRankAPI {
private:
    crow::SimpleApp app;
    Database& db;
    FeedManager& feed_manager;
    
public:
    FeedRankAPI(Database& database, FeedManager& feed_mgr);
    
    // Setup all routes
    void setupRoutes();
    
    // Run the server
    void run(int port = 8080);
};

#endif
