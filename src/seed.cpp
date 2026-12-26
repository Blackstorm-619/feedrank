#include "seed.h"

#include <ctime>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

struct SeedPost {
    int author;          ///< index into kUsers
    long long age_secs;  ///< how long ago it was posted
    int likes;           ///< liked by this many other users
    std::vector<const char*> comments;
    const char* content;
};

constexpr long long kMinute = 60;
constexpr long long kHour = 60 * kMinute;
constexpr long long kDay = 24 * kHour;

const std::vector<const char*> kUsers = {"Chirag", "Rohith", "Naruto", "Ram", "Goku", "Cheeku"};

// Engagement and ages are chosen so scores spread out (roughly 0 to 5) and
// adding one or two likes visibly changes the order.
const std::vector<SeedPost> kPosts = {
    {0, 2 * kDay, 5, {"Saved this.", "Still the best explanation.", "Sharing with my team.", "Classic.", "+1"},
     "Why a max-heap beats sorting the whole feed: you only need the top k."},
    {1, 30 * kHour, 5, {"Agreed.", "Bookmarking.", "This is the way.", "Great thread."},
     "Hot take: denormalized counters are fine if you recompute them in a transaction."},
    {2, 3 * kHour, 3, {"Nice result!", "What dataset?"},
     "Benchmarked the ranker on 100k posts. Top-10 in a few milliseconds."},
    {3, 6 * kHour, 2, {"Looks clean."},
     "Wrote my first Crow route today. Header-only C++ web frameworks are underrated."},
    {4, 45 * kMinute, 1, {"Ha, same."},
     "Coffee count: 3. Bugs fixed: 1. Bugs created: 2."},
    {5, 10 * kMinute, 2, {"Congrats!"},
     "Just shipped dark mode for the dashboard."},
    {0, 20 * kMinute, 1, {},
     "Reading about score decay curves. Square root feels like the right middle ground."},
    {1, 1 * kHour, 0, {},
     "Does anyone else name their test databases after snacks?"},
};

}  // namespace

SeedSummary seedDemoData(Database& db) {
    db.clearAll();
    SeedSummary summary;

    std::vector<int> user_ids;
    for (const char* name : kUsers) {
        auto user = db.createUser(name);
        if (!user.ok()) throw std::runtime_error("seed: could not create user " + std::string(name));
        user_ids.push_back(user.value);
        ++summary.users;
    }

    const long long now = static_cast<long long>(std::time(nullptr));
    const int n_users = static_cast<int>(user_ids.size());

    for (const auto& p : kPosts) {
        const int author = user_ids.at(p.author);
        auto post = db.createPost(author, p.content, now - p.age_secs);
        if (!post.ok()) throw std::runtime_error("seed: could not create post");
        ++summary.posts;

        // Likes come from the users after the author, wrapping around (never the author).
        for (int i = 1; i <= p.likes && i < n_users; ++i) {
            if (db.likePost(post.value, user_ids[(p.author + i) % n_users]).ok()) ++summary.likes;
        }
        // Comments rotate through the other users.
        int k = 1;
        for (const char* text : p.comments) {
            int commenter = user_ids[(p.author + k++) % n_users];
            if (db.addComment(post.value, commenter, text).ok()) ++summary.comments;
        }
    }

    return summary;
}
