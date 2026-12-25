// Unit tests for the FeedRank core (database + feed ranking).
// Each test uses an isolated in-memory SQLite database.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest/doctest.h>

#include <ctime>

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

}  // namespace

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
