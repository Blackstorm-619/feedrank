#include <iostream>
#include "database.h"
#include "feed.h"
#include "api.h"

int main() {
    try {
        // Initialize database
        std::cout << "Initializing FeedRank..." << std::endl;
        Database db("feedrank.db");
        
        if (!db.initialize()) {
            std::cerr << "Failed to initialize database" << std::endl;
            return 1;
        }
        std::cout << "✓ Database initialized" << std::endl;
        
        // Create feed manager
        FeedManager feed_manager(db);
        std::cout << "✓ Feed manager created" << std::endl;
        
        // Setup and run API
        FeedRankAPI api(db, feed_manager);
        std::cout << "✓ API routes configured" << std::endl;
        std::cout << "\n🚀 Starting FeedRank Server...\n" << std::endl;
        
        api.run(8080);
        
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }
    
    return 0;
}
