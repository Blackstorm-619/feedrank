#include "feed.h"

#include <algorithm>
#include <queue>

bool ranksAbove(const RankedPost& a, const RankedPost& b) {
    if (a.score != b.score) return a.score > b.score;
    if (a.post.created_at != b.post.created_at) return a.post.created_at > b.post.created_at;
    return a.post.id > b.post.id;
}

std::vector<RankedPost> rankTopK(const std::vector<Post>& posts, int k, long long now) {
    if (k <= 0 || posts.empty()) return {};
    const auto capacity = std::min(static_cast<std::size_t>(k), posts.size());

    // std::priority_queue keeps the "largest" element (per the comparator) on top.
    // Ordering by ranksAbove makes the *weakest* kept post the largest, so the heap
    // top is always the one to evict when a better candidate arrives.
    std::vector<RankedPost> storage;
    storage.reserve(capacity);
    std::priority_queue<RankedPost, std::vector<RankedPost>, decltype(&ranksAbove)> heap(&ranksAbove,
                                                                                         std::move(storage));

    for (const Post& post : posts) {
        RankedPost candidate{post, post.getScore(now)};  // scored exactly once
        if (heap.size() < capacity) {
            heap.push(std::move(candidate));
        } else if (ranksAbove(candidate, heap.top())) {
            heap.pop();
            heap.push(std::move(candidate));
        }
    }

    // Popping yields weakest first; fill from the back to get best first.
    std::vector<RankedPost> result(heap.size());
    for (auto it = result.rbegin(); it != result.rend(); ++it) {
        *it = heap.top();
        heap.pop();
    }
    return result;
}

FeedManager::FeedManager(Database& database) : db(database) {}

std::vector<RankedPost> FeedManager::getFeed(int limit, long long now) {
    return rankTopK(db.getAllPosts(), limit, now);
}
