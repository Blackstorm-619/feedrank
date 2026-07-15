#ifndef FEED_H
#define FEED_H

#include <queue>
#include <vector>
#include "models.h"
#include "database.h"

class FeedManager {
private:
    Database& db;
    
    // Max heap comparator (C++ priority_queue is a max heap by default with <)
    struct ComparePost {
        bool operator()(const Post& a, const Post& b) const {
            // Max heap: larger score comes first
            return a.getScore() < b.getScore();
        }
    };
    
public:
    FeedManager(Database& database);
    
    // Get ranked feed for user
    std::vector<Post> getFeed(int limit = 10);
    
    // Get feed after a post update (like/comment)
    std::vector<Post> getUpdatedFeed(int limit = 10);
};

#endif
