#ifndef FEED_H
#define FEED_H

#include <vector>

#include "database.h"
#include "models.h"

/// Ranks posts by engagement score using a max-heap.
class FeedManager {
public:
    explicit FeedManager(Database& database);

    /// Returns up to `limit` posts, highest score first.
    std::vector<Post> getFeed(int limit = 10);

private:
    /// Max-heap ordering: the post with the larger score is on top.
    struct ComparePost {
        bool operator()(const Post& a, const Post& b) const {
            return a.getScore() < b.getScore();
        }
    };

    Database& db;
};

#endif
