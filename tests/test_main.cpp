// Unit tests for the FeedRank core (database + feed ranking).
// Each test uses an isolated in-memory SQLite database.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <ctime>

#include <map>
#include <set>
#include <thread>
#include <vector>
#include <stdexcept>
#include <string>

#include "config.h"
#include "database.h"
#include "feed.h"
#include "models.h"

namespace {

Post makePost(int likes, int comments, long long age_seconds) {
    Post p{};
    p.id = 1;
    p.user_id = 1;
    p.likes_count = likes;
    p.comments_count = comments;
    p.created_at = static_cast<long long>(std::time(nullptr)) - age_seconds;
    return p;
}

Config::EnvLookup fakeEnv(std::map<std::string, std::string> vars) {
    return [vars = std::move(vars)](const char* key) -> const char* {
        auto it = vars.find(key);
        return it == vars.end() ? nullptr : it->second.c_str();
    };
}

}  // namespace

TEST_CASE("config: defaults when nothing is set") {
    Config cfg = Config::fromEnv(fakeEnv({}));
    CHECK(cfg.port == 8080);
    CHECK(cfg.db_path == "feedrank.db");
    CHECK(cfg.cors_origin == "http://localhost:5173");
    CHECK_FALSE(cfg.dev_mode);
}

TEST_CASE("config: reads all variables") {
    Config cfg = Config::fromEnv(fakeEnv({{"PORT", "9090"},
                                          {"DB_PATH", "/tmp/x.db"},
                                          {"CORS_ORIGIN", "*"},
                                          {"FEEDRANK_DEV", "TRUE"}}));
    CHECK(cfg.port == 9090);
    CHECK(cfg.db_path == "/tmp/x.db");
    CHECK(cfg.cors_origin == "*");
    CHECK(cfg.dev_mode);
}

TEST_CASE("config: empty values fall back to defaults") {
    Config cfg = Config::fromEnv(fakeEnv({{"PORT", ""}, {"DB_PATH", ""}}));
    CHECK(cfg.port == 8080);
    CHECK(cfg.db_path == "feedrank.db");
}

TEST_CASE("config: invalid values are rejected") {
    CHECK_THROWS_AS(Config::fromEnv(fakeEnv({{"PORT", "abc"}})), std::invalid_argument);
    CHECK_THROWS_AS(Config::fromEnv(fakeEnv({{"PORT", "80x"}})), std::invalid_argument);
    CHECK_THROWS_AS(Config::fromEnv(fakeEnv({{"PORT", "0"}})), std::invalid_argument);
    CHECK_THROWS_AS(Config::fromEnv(fakeEnv({{"PORT", "70000"}})), std::invalid_argument);
    CHECK_THROWS_AS(Config::fromEnv(fakeEnv({{"FEEDRANK_DEV", "maybe"}})), std::invalid_argument);
}

TEST_CASE("score: comments are weighted higher than likes") {
    CHECK(makePost(0, 1, 0).getScore() > makePost(1, 0, 0).getScore());
}

TEST_CASE("score: older posts decay") {
    CHECK(makePost(5, 0, 0).getScore() > makePost(5, 0, 24 * 3600).getScore());
}

TEST_CASE("score: brand-new post equals raw engagement") {
    // age 0 -> age_factor = 1, so score = 2*likes + 3*comments
    // getScore() reads the clock itself, so allow for a second ticking over.
    CHECK(makePost(2, 1, 0).getScore() == doctest::Approx(7.0).epsilon(0.05));
}

// ---------------------------------------------------------------------------
// Database fixtures
// ---------------------------------------------------------------------------

namespace {

/// Fresh in-memory database with users alice and bob.
struct Fixture {
    Database db{":memory:"};
    int alice = 0;
    int bob = 0;

    Fixture() {
        REQUIRE(db.initialize());
        alice = db.createUser("alice").value;
        bob = db.createUser("bob").value;
        REQUIRE(alice > 0);
        REQUIRE(bob > 0);
    }

    int post(int user_id, const std::string& content = "hello") {
        auto result = db.createPost(user_id, content);
        REQUIRE(result.ok());
        return result.value;
    }

    int likes(int post_id) { return db.getPost(post_id).value().likes_count; }
    int comments(int post_id) { return db.getPost(post_id).value().comments_count; }
};

}  // namespace

TEST_CASE("database + feed: engaged post ranks first and limit is respected") {
    Fixture f;
    const int quiet = f.post(f.alice, "quiet post");
    const int popular = f.post(f.bob, "popular post");
    (void)quiet;

    REQUIRE(f.db.likePost(popular, f.alice).ok());
    REQUIRE(f.db.addComment(popular, f.alice, "nice").ok());

    FeedManager feed(f.db);
    auto top = feed.getFeed(10);
    REQUIRE(top.size() == 2);
    CHECK(top[0].id == popular);
    CHECK(top[0].likes_count == 1);
    CHECK(top[0].comments_count == 1);

    CHECK(feed.getFeed(1).size() == 1);
}

TEST_CASE("users: duplicate username is a conflict; missing user is nullopt") {
    Fixture f;
    auto dup = f.db.createUser("alice");
    CHECK(dup.status == DbStatus::Conflict);
    CHECK_FALSE(f.db.getUser(9999).has_value());
    CHECK(f.db.getUser(f.alice).value().username == "alice");
}

TEST_CASE("posts: creating a post for an unknown user is NotFound") {
    Fixture f;
    CHECK(f.db.createPost(9999, "ghost").status == DbStatus::NotFound);
    CHECK(f.db.getAllPosts().empty());
}

TEST_CASE("likes: duplicate like is a conflict and does not double count") {
    Fixture f;
    const int p = f.post(f.alice);
    auto first = f.db.likePost(p, f.bob);
    REQUIRE(first.ok());
    CHECK(first.value == 1);
    CHECK(f.db.likePost(p, f.bob).status == DbStatus::Conflict);
    CHECK(f.likes(p) == 1);
    CHECK(f.db.isPostLikedByUser(p, f.bob));
}

TEST_CASE("likes: unknown post or user is NotFound") {
    Fixture f;
    const int p = f.post(f.alice);
    CHECK(f.db.likePost(9999, f.bob).status == DbStatus::NotFound);
    CHECK(f.db.likePost(p, 9999).status == DbStatus::NotFound);
    CHECK(f.likes(p) == 0);
}

TEST_CASE("likes: unliking a post you did not like leaves the count alone (regression)") {
    Fixture f;
    const int p = f.post(f.alice);
    REQUIRE(f.db.likePost(p, f.alice).ok());

    // Bob never liked it: previously this decremented likes_count anyway.
    CHECK(f.db.unlikePost(p, f.bob).status == DbStatus::Conflict);
    CHECK(f.likes(p) == 1);

    auto unliked = f.db.unlikePost(p, f.alice);
    REQUIRE(unliked.ok());
    CHECK(unliked.value == 0);
    CHECK(f.likes(p) == 0);
    CHECK(f.db.unlikePost(9999, f.alice).status == DbStatus::NotFound);
}

TEST_CASE("comments: returns the comment and keeps the count in sync") {
    Fixture f;
    const int p = f.post(f.alice);
    auto c = f.db.addComment(p, f.bob, "great");
    REQUIRE(c.ok());
    CHECK(c.value.id > 0);
    CHECK(c.value.username == "bob");
    CHECK(c.value.text == "great");
    CHECK(f.comments(p) == 1);

    CHECK(f.db.addComment(p, 9999, "ghost").status == DbStatus::NotFound);
    CHECK(f.db.addComment(9999, f.bob, "nowhere").status == DbStatus::NotFound);
    CHECK(f.comments(p) == 1);

    auto list = f.db.getComments(p);
    REQUIRE(list.size() == 1);
    CHECK(list[0].username == "bob");
}

TEST_CASE("delete: only the author can delete, and likes/comments go with the post") {
    Fixture f;
    const int p = f.post(f.alice);
    REQUIRE(f.db.likePost(p, f.bob).ok());
    REQUIRE(f.db.addComment(p, f.bob, "bye").ok());

    CHECK(f.db.deletePost(p, f.bob) == DbStatus::Forbidden);
    CHECK(f.db.getPost(p).has_value());

    CHECK(f.db.deletePost(p, f.alice) == DbStatus::Ok);
    CHECK_FALSE(f.db.getPost(p).has_value());
    CHECK(f.db.getComments(p).empty());
    CHECK_FALSE(f.db.isPostLikedByUser(p, f.bob));
    CHECK(f.db.deletePost(p, f.alice) == DbStatus::NotFound);
}

TEST_CASE("health: ping succeeds on an open database") {
    Fixture f;
    CHECK(f.db.ping());
}

TEST_CASE("concurrency: parallel writers get unique ids and exact counts") {
    Fixture f;
    const int target = f.post(f.alice, "target");

    constexpr int kThreads = 8;
    constexpr int kPerThread = 25;

    // One user per thread so every like is distinct.
    std::vector<int> users;
    for (int t = 0; t < kThreads; ++t) {
        auto u = f.db.createUser("user" + std::to_string(t));
        REQUIRE(u.ok());
        users.push_back(u.value);
    }

    std::vector<std::vector<int>> ids(kThreads);
    std::vector<std::thread> threads;
    for (int t = 0; t < kThreads; ++t) {
        threads.emplace_back([&, t] {
            for (int i = 0; i < kPerThread; ++i) {
                auto r = f.db.createPost(users[t], "p");
                if (r.ok()) ids[t].push_back(r.value);
            }
            f.db.likePost(target, users[t]);
            f.db.addComment(target, users[t], "c");
        });
    }
    for (auto& th : threads) th.join();

    std::set<int> unique;
    for (const auto& v : ids) unique.insert(v.begin(), v.end());
    CHECK(unique.size() == static_cast<size_t>(kThreads * kPerThread));
    CHECK(f.db.getAllPosts().size() == static_cast<size_t>(kThreads * kPerThread + 1));
    CHECK(f.likes(target) == kThreads);
    CHECK(f.comments(target) == kThreads);
}
