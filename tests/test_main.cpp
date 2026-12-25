// Unit tests for the FeedRank core (database + feed ranking).
// Each test uses an isolated in-memory SQLite database.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <ctime>

#include <map>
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

TEST_CASE("database + feed: engaged post ranks first and limit is respected") {
    Database db(":memory:");
    REQUIRE(db.initialize());

    const int alice = db.createUser("alice");
    const int bob = db.createUser("bob");
    REQUIRE(alice > 0);
    REQUIRE(bob > 0);

    const int quiet = db.createPost(alice, "quiet post");
    const int popular = db.createPost(bob, "popular post");
    REQUIRE(quiet > 0);
    REQUIRE(popular > 0);

    REQUIRE(db.likePost(popular, alice));
    REQUIRE(db.addComment(popular, alice, "nice") > 0);

    FeedManager feed(db);
    auto top = feed.getFeed(10);
    REQUIRE(top.size() == 2);
    CHECK(top[0].id == popular);
    CHECK(top[0].likes_count == 1);
    CHECK(top[0].comments_count == 1);

    CHECK(feed.getFeed(1).size() == 1);
}

TEST_CASE("database: duplicate username is rejected") {
    Database db(":memory:");
    REQUIRE(db.initialize());
    CHECK(db.createUser("carol") > 0);
    CHECK(db.createUser("carol") == -1);
}
