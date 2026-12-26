#ifndef FEED_H
#define FEED_H

#include <vector>

#include "database.h"
#include "models.h"

/// A post together with the score it was ranked by.
struct RankedPost {
    Post post;
    double score = 0.0;
};

/// Total order used by the feed: higher score first; on equal scores the newer
/// post first; on equal timestamps the higher id first. Deterministic for any input.
bool ranksAbove(const RankedPost& a, const RankedPost& b);

/// Selects the top `k` posts by score at time `now`, best first.
///
/// Uses a bounded min-heap of size k (the weakest kept post on top): each post is
/// scored once and either discarded or swapped in, so the cost is O(n log k) time
/// and O(k) extra space instead of heapifying or sorting all n posts.
/// Returns an empty vector when k <= 0.
std::vector<RankedPost> rankTopK(const std::vector<Post>& posts, int k, long long now);

/// Builds ranked feeds from the database.
class FeedManager {
public:
    explicit FeedManager(Database& database);

    /// Returns up to `limit` posts ranked at time `now`, best first.
    std::vector<RankedPost> getFeed(int limit, long long now);

private:
    Database& db;
};

#endif
