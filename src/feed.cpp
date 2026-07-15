#include "feed.h"
#include <queue>
#include <algorithm>

FeedManager::FeedManager(Database& database) : db(database) {}

std::vector<Post> FeedManager::getFeed(int limit) {
    // Fetch all posts from database
    std::vector<Post> all_posts = db.getAllPosts();
    
    // Create a max heap using priority_queue with custom comparator
    std::priority_queue<Post, std::vector<Post>, ComparePost> pq;
    
    // Push all posts into the heap
    for (const auto& post : all_posts) {
        pq.push(post);
    }
    
    // Extract top N posts from heap
    std::vector<Post> feed;
    int count = 0;
    while (!pq.empty() && count < limit) {
        feed.push_back(pq.top());
        pq.pop();
        count++;
    }
    
    return feed;
}

std::vector<Post> FeedManager::getUpdatedFeed(int limit) {
    // Same as getFeed, but can be called after a like/comment update
    return getFeed(limit);
}
