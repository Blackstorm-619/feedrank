// Unit tests for the FeedRank core (database + feed ranking).
// Each test uses an isolated in-memory SQLite database.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "config.h"
#include "database.h"
#include "feed.h"
#include "models.h"
#include "seed.h"
#include "validation.h"

namespace {

/// Fixed reference time for pure scoring/ranking tests (no wall clock involved).
constexpr long long kNow = 1'700'000'000;
constexpr long long kHour = 3600;

Post makePost(int likes, int comments, long long age_seconds, int id = 1) {
    Post p{};
    p.id = id;
    p.user_id = 1;
    p.likes_count = likes;
    p.comments_count = comments;
    p.created_at = kNow - age_seconds;
    return p;
}

std::vector<int> ids(const std::vector<RankedPost>& ranked) {
    std::vector<int> out;
    for (const auto& r : ranked) out.push_back(r.post.id);
    return out;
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
    CHECK(makePost(0, 1, 0).getScore(kNow) > makePost(1, 0, 0).getScore(kNow));
}

TEST_CASE("score: older posts decay") {
    CHECK(makePost(5, 0, 0).getScore(kNow) > makePost(5, 0, 24 * kHour).getScore(kNow));
}

TEST_CASE("score: exact values against a fixed clock") {
    // age 0 -> factor 1: score = 2*likes + 3*comments
    CHECK(makePost(2, 1, 0).getScore(kNow) == doctest::Approx(7.0));
    // age 1h -> factor 2
    CHECK(makePost(2, 1, kHour).getScore(kNow) == doctest::Approx(3.5));
    // age 4h -> factor 3
    CHECK(makePost(3, 0, 4 * kHour).getScore(kNow) == doctest::Approx(2.0));
}

TEST_CASE("score: future timestamps are clamped, never NaN") {
    Post p = makePost(2, 1, -600);  // 10 minutes in the future
    double s = p.getScore(kNow);
    CHECK_FALSE(std::isnan(s));
    CHECK(s == doctest::Approx(7.0));
}

TEST_CASE("score: pure function of (post, now)") {
    Post p = makePost(4, 2, 5 * kHour);
    CHECK(p.getScore(kNow) == p.getScore(kNow));
    CHECK(p.getScore(kNow + kHour) < p.getScore(kNow));
}

// ---------------------------------------------------------------------------
// Ranking: bounded min-heap top-k
// ---------------------------------------------------------------------------

TEST_CASE("rank: posts come back best score first") {
    std::vector<Post> posts = {
        makePost(1, 0, 0, 1),           // 2.0
        makePost(0, 3, 0, 2),           // 9.0
        makePost(2, 1, kHour, 3),       // 3.5
        makePost(0, 0, 0, 4),           // 0.0
        makePost(10, 0, 4 * kHour, 5),  // 20/3 = 6.67
    };
    auto top = rankTopK(posts, 10, kNow);
    CHECK(ids(top) == std::vector<int>{2, 5, 3, 1, 4});
    for (std::size_t i = 1; i < top.size(); ++i) CHECK(top[i - 1].score >= top[i].score);
}

TEST_CASE("rank: returned score is the score used for ranking") {
    std::vector<Post> posts = {makePost(2, 1, kHour, 1), makePost(1, 0, 0, 2)};
    for (const auto& r : rankTopK(posts, 2, kNow)) CHECK(r.score == r.post.getScore(kNow));
}

TEST_CASE("rank: equal scores put the newer post first") {
    // All zero engagement -> all scores 0; only age differs.
    std::vector<Post> posts = {
        makePost(0, 0, 3 * kHour, 1),
        makePost(0, 0, 1 * kHour, 2),
        makePost(0, 0, 2 * kHour, 3),
    };
    CHECK(ids(rankTopK(posts, 3, kNow)) == std::vector<int>{2, 3, 1});
}

TEST_CASE("rank: equal score and timestamp fall back to higher id first") {
    std::vector<Post> posts = {makePost(1, 1, 0, 7), makePost(1, 1, 0, 9), makePost(1, 1, 0, 8)};
    CHECK(ids(rankTopK(posts, 3, kNow)) == std::vector<int>{9, 8, 7});
}

TEST_CASE("rank: tie-break also decides who survives the cut") {
    // Three posts tie on score 0; with k = 2 the oldest must be evicted.
    std::vector<Post> posts = {
        makePost(0, 0, 1 * kHour, 1),
        makePost(0, 0, 5 * kHour, 2),
        makePost(0, 0, 3 * kHour, 3),
    };
    CHECK(ids(rankTopK(posts, 2, kNow)) == std::vector<int>{1, 3});
}

TEST_CASE("rank: limit handling") {
    std::vector<Post> posts;
    for (int i = 1; i <= 5; ++i) posts.push_back(makePost(i, 0, 0, i));  // id 5 scores highest

    CHECK(rankTopK(posts, 0, kNow).empty());
    CHECK(rankTopK(posts, -3, kNow).empty());
    CHECK(rankTopK({}, 5, kNow).empty());
    CHECK(ids(rankTopK(posts, 1, kNow)) == std::vector<int>{5});
    CHECK(ids(rankTopK(posts, 3, kNow)) == std::vector<int>{5, 4, 3});
    CHECK(rankTopK(posts, 5, kNow).size() == 5);
    CHECK(rankTopK(posts, 50, kNow).size() == 5);  // k > n returns everything
}

TEST_CASE("rank: input order does not matter") {
    std::vector<Post> posts;
    for (int i = 1; i <= 6; ++i) posts.push_back(makePost(i % 3, i % 2, i * kHour, i));
    auto expected = ids(rankTopK(posts, 4, kNow));
    std::reverse(posts.begin(), posts.end());
    CHECK(ids(rankTopK(posts, 4, kNow)) == expected);
    std::rotate(posts.begin(), posts.begin() + 2, posts.end());
    CHECK(ids(rankTopK(posts, 4, kNow)) == expected);
}

TEST_CASE("rank: matches a full sort prefix on random inputs") {
    std::mt19937 rng(12345);
    std::uniform_int_distribution<int> engagement(0, 6);  // small range -> many ties
    std::uniform_int_distribution<int> age_hours(0, 72);
    std::uniform_int_distribution<int> size(0, 60);

    for (int trial = 0; trial < 300; ++trial) {
        std::vector<Post> posts;
        const int n = size(rng);
        for (int i = 0; i < n; ++i) {
            posts.push_back(makePost(engagement(rng), engagement(rng), age_hours(rng) * kHour, i + 1));
        }

        std::vector<RankedPost> sorted;
        for (const auto& p : posts) sorted.push_back({p, p.getScore(kNow)});
        std::sort(sorted.begin(), sorted.end(), ranksAbove);

        for (int k : {1, 3, 10, n, n + 5}) {
            auto expected = std::vector<RankedPost>(sorted.begin(), sorted.begin() + std::min(k, n));
            CAPTURE(trial);
            CAPTURE(k);
            REQUIRE(ids(rankTopK(posts, k, kNow)) == ids(expected));
        }
    }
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
    auto top = feed.getFeed(10, unixNow());
    REQUIRE(top.size() == 2);
    CHECK(top[0].post.id == popular);
    CHECK(top[0].post.likes_count == 1);
    CHECK(top[0].post.comments_count == 1);
    CHECK(top[0].score > top[1].score);

    CHECK(feed.getFeed(1, unixNow()).size() == 1);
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

// ---------------------------------------------------------------------------
// Validation
// ---------------------------------------------------------------------------

TEST_CASE("validation: trim and code point counting") {
    CHECK(validation::trim("  hi \n\t") == "hi");
    CHECK(validation::trim("   ").empty());
    CHECK(validation::codepointCount("abc") == 3);
    CHECK(validation::codepointCount("h\xC3\xA9llo") == 5);         // é is 2 bytes
    CHECK(validation::codepointCount("\xF0\x9F\x9A\x80") == 1);     // rocket emoji is 4 bytes
}

TEST_CASE("validation: usernames") {
    CHECK_FALSE(validation::checkUsername("maya_01").has_value());
    CHECK(validation::checkUsername("ab").has_value());
    CHECK(validation::checkUsername(std::string(33, 'a')).has_value());
    CHECK(validation::checkUsername("bad name").has_value());
    CHECK(validation::checkUsername("semi;colon").has_value());
}

TEST_CASE("validation: text length is measured in characters, not bytes") {
    CHECK(validation::checkText("", "content", 10).has_value());
    CHECK_FALSE(validation::checkText("hello", "content", 10).has_value());
    std::string ten_emoji;
    for (int i = 0; i < 10; ++i) ten_emoji += "\xF0\x9F\x9A\x80";
    CHECK_FALSE(validation::checkText(ten_emoji, "content", 10).has_value());
    CHECK(validation::checkText(ten_emoji + "!", "content", 10).has_value());
}

TEST_CASE("validation: positive ints and feed limit") {
    CHECK(validation::parsePositiveInt("42").value() == 42);
    CHECK_FALSE(validation::parsePositiveInt("0").has_value());
    CHECK_FALSE(validation::parsePositiveInt("-3").has_value());
    CHECK_FALSE(validation::parsePositiveInt("+3").has_value());
    CHECK_FALSE(validation::parsePositiveInt("3x").has_value());
    CHECK_FALSE(validation::parsePositiveInt("").has_value());

    CHECK(validation::parseFeedLimit(nullptr).value() == validation::kFeedDefaultLimit);
    CHECK(validation::parseFeedLimit("").value() == validation::kFeedDefaultLimit);
    CHECK(validation::parseFeedLimit("5").value() == 5);
    CHECK(validation::parseFeedLimit("0").value() == 1);
    CHECK(validation::parseFeedLimit("-7").value() == 1);
    CHECK(validation::parseFeedLimit("100000").value() == validation::kFeedMaxLimit);
    CHECK(validation::parseFeedLimit("99999999999999999999").value() == validation::kFeedMaxLimit);
    CHECK_FALSE(validation::parseFeedLimit("ten").has_value());
    CHECK_FALSE(validation::parseFeedLimit("5abc").has_value());
}

// ---------------------------------------------------------------------------
// Listing, liked ids, seeding
// ---------------------------------------------------------------------------

TEST_CASE("users: listUsers returns everyone in id order") {
    Fixture f;
    auto users = f.db.listUsers();
    REQUIRE(users.size() == 2);
    CHECK(users[0].username == "alice");
    CHECK(users[1].username == "bob");
}

TEST_CASE("likes: likedPostIds returns exactly the user's likes") {
    Fixture f;
    const int p1 = f.post(f.alice);
    const int p2 = f.post(f.alice);
    f.post(f.alice);
    REQUIRE(f.db.likePost(p1, f.bob).ok());
    REQUIRE(f.db.likePost(p2, f.bob).ok());

    auto liked = f.db.likedPostIds(f.bob);
    CHECK(liked.size() == 2);
    CHECK(liked.count(p1) == 1);
    CHECK(liked.count(p2) == 1);
    CHECK(f.db.likedPostIds(f.alice).empty());
}

TEST_CASE("posts: explicit created_at is stored") {
    Fixture f;
    auto r = f.db.createPost(f.alice, "old", 1000);
    REQUIRE(r.ok());
    CHECK(f.db.getPost(r.value).value().created_at == 1000);
}

TEST_CASE("seed: wipes existing data and loads a ranked, varied dataset") {
    Fixture f;
    f.post(f.alice, "will be wiped");

    SeedSummary s = seedDemoData(f.db);
    CHECK(s.users == 6);
    CHECK(s.posts == 8);
    CHECK(s.likes > 0);
    CHECK(s.comments > 0);

    auto users = f.db.listUsers();
    REQUIRE(users.size() == 6);
    CHECK(users[0].id == 1);  // id sequences were reset
    CHECK(f.db.getAllPosts().size() == 8);

    // Scores must spread out so the demo feed is not a flat tie.
    FeedManager feed(f.db);
    auto top = feed.getFeed(8, unixNow());
    REQUIRE(top.size() == 8);
    CHECK(top.front().score > top.back().score);
    for (std::size_t i = 1; i < top.size(); ++i) CHECK(top[i - 1].score >= top[i].score);

    // Seeding twice is safe and yields the same shape.
    SeedSummary again = seedDemoData(f.db);
    CHECK(again.posts == s.posts);
    CHECK(again.likes == s.likes);
}
