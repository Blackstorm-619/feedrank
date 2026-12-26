#include "api.h"

#include <climits>
#include <cstdint>
#include <functional>
#include <iostream>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <unordered_set>

#include "seed.h"
#include "validation.h"

using json = nlohmann::json;

namespace {

// ===========================================================================
// Errors and responses
// ===========================================================================

/// Thrown by handlers to return a structured error response.
struct ApiError : std::runtime_error {
    int status;
    std::string code;

    ApiError(int status, std::string code, const std::string& message)
        : std::runtime_error(message), status(status), code(std::move(code)) {}
};

[[noreturn]] void badRequest(const std::string& message) { throw ApiError(400, "bad_request", message); }
[[noreturn]] void invalid(const std::string& message) { throw ApiError(400, "validation_error", message); }
[[noreturn]] void notFound(const std::string& message) { throw ApiError(404, "not_found", message); }

crow::response jsonResponse(int status, const json& body) {
    crow::response res(status, body.dump());
    res.set_header("Content-Type", "application/json");
    return res;
}

crow::response errorResponse(int status, const std::string& code, const std::string& message) {
    return jsonResponse(status, json{{"error", {{"code", code}, {"message", message}}}});
}

/// Converts a non-Ok database status into an ApiError.
void throwIfFailed(DbStatus status, const std::string& message) {
    switch (status) {
        case DbStatus::Ok: return;
        case DbStatus::NotFound: throw ApiError(404, "not_found", message);
        case DbStatus::Conflict: throw ApiError(409, "conflict", message);
        case DbStatus::Forbidden: throw ApiError(403, "forbidden", message);
    }
}

template <typename T>
const T& unwrap(const DbResult<T>& result) {
    throwIfFailed(result.status, result.message);
    return result.value;
}

/// Runs a handler body and maps exceptions to error responses.
crow::response safely(const std::function<crow::response()>& body) {
    try {
        return body();
    } catch (const ApiError& e) {
        return errorResponse(e.status, e.code, e.what());
    } catch (const std::exception& e) {
        std::cerr << "Unhandled error: " << e.what() << std::endl;
        return errorResponse(500, "internal", "internal server error");
    }
}

// ===========================================================================
// Request parsing
// ===========================================================================

json requireBody(const crow::request& req) {
    json body = json::parse(req.body, nullptr, /*allow_exceptions=*/false);
    if (body.is_discarded() || !body.is_object()) badRequest("request body must be a JSON object");
    return body;
}

int requireId(const json& body, const char* key) {
    auto it = body.find(key);
    if (it == body.end()) invalid(std::string("'") + key + "' is required");
    if (!it->is_number_integer() || it->get<long long>() <= 0 || it->get<long long>() > INT_MAX) {
        invalid(std::string("'") + key + "' must be a positive integer");
    }
    return it->get<int>();
}

std::string requireString(const json& body, const char* key) {
    auto it = body.find(key);
    if (it == body.end()) invalid(std::string("'") + key + "' is required");
    if (!it->is_string()) invalid(std::string("'") + key + "' must be a string");
    return it->get<std::string>();
}

std::string requireText(const json& body, const char* key, std::size_t max_chars) {
    std::string text = validation::trim(requireString(body, key));
    if (auto err = validation::checkText(text, key, max_chars)) invalid(*err);
    return text;
}

/// Optional ?viewer_id= query param (whose "liked_by_me" flags to compute).
std::optional<int> viewerId(const crow::request& req) {
    const char* raw = req.url_params.get("viewer_id");
    if (raw == nullptr || *raw == '\0') return std::nullopt;
    auto id = validation::parsePositiveInt(raw);
    if (!id) invalid("'viewer_id' must be a positive integer");
    return id;
}

// ===========================================================================
// Serialization
// ===========================================================================

json userJson(const User& user) {
    return json{{"id", user.id}, {"username", user.username}, {"created_at", user.created_at}};
}

/// Serializes a post. `score` must come from the same `now` snapshot as the rest of the request.
json postJson(const Post& post, bool liked_by_me, double score) {
    return json{
        {"id", post.id},
        {"user_id", post.user_id},
        {"username", post.username},
        {"content", post.content},
        {"created_at", post.created_at},
        {"likes_count", post.likes_count},
        {"comments_count", post.comments_count},
        {"score", score},
        {"liked_by_me", liked_by_me},
    };
}

json commentJson(const Comment& comment) {
    return json{
        {"id", comment.id},
        {"post_id", comment.post_id},
        {"user_id", comment.user_id},
        {"username", comment.username},
        {"text", comment.text},
        {"created_at", comment.created_at},
    };
}

}  // namespace

// ===========================================================================
// Setup
// ===========================================================================

FeedRankAPI::FeedRankAPI(Database& database, FeedManager& feed_mgr, const Config& cfg)
    : db(database), feed_manager(feed_mgr), config(cfg) {
    setupCors();
    setupRoutes();
}

void FeedRankAPI::setupCors() {
    // Crow answers OPTIONS preflights itself; this middleware adds the headers.
    auto& cors = app.get_middleware<crow::CORSHandler>();
    cors.global()
        .origin(config.cors_origin)
        .methods("GET"_method, "POST"_method, "DELETE"_method, "OPTIONS"_method)
        .headers("Content-Type")
        .max_age(600);
}

void FeedRankAPI::setupRoutes() {
    // ============ HEALTH ============

    CROW_ROUTE(app, "/health")([this]() {
        return safely([&]() -> crow::response {
            if (!db.ping()) return jsonResponse(503, json{{"status", "degraded"}, {"db", "unreachable"}});
            return jsonResponse(200, json{{"status", "ok"}, {"db", "ok"}, {"dev_mode", config.dev_mode}});
        });
    });

    // ============ USERS ============

    CROW_ROUTE(app, "/users").methods("GET"_method)([this]() {
        return safely([&]() -> crow::response {
            json users = json::array();
            for (const auto& user : db.listUsers()) users.push_back(userJson(user));
            return jsonResponse(200, users);
        });
    });

    CROW_ROUTE(app, "/users").methods("POST"_method)([this](const crow::request& req) {
        return safely([&]() -> crow::response {
            json body = requireBody(req);
            std::string username = validation::trim(requireString(body, "username"));
            if (auto err = validation::checkUsername(username)) invalid(*err);

            int id = unwrap(db.createUser(username));
            auto user = db.getUser(id);
            if (!user) throw std::runtime_error("created user vanished");
            return jsonResponse(201, userJson(*user));
        });
    });

    CROW_ROUTE(app, "/users/<int>")([this](int user_id) {
        return safely([&]() -> crow::response {
            auto user = db.getUser(user_id);
            if (!user) notFound("user not found");
            return jsonResponse(200, userJson(*user));
        });
    });

    CROW_ROUTE(app, "/users/<int>/posts")([this](const crow::request& req, int user_id) {
        return safely([&]() -> crow::response {
            auto viewer = viewerId(req);
            if (!db.getUser(user_id)) notFound("user not found");

            const long long now = unixNow();
            auto liked = viewer ? db.likedPostIds(*viewer) : std::unordered_set<int>{};
            json posts = json::array();
            for (const auto& post : db.getUserPosts(user_id)) {
                posts.push_back(postJson(post, liked.count(post.id) > 0, post.getScore(now)));
            }
            return jsonResponse(200, posts);
        });
    });

    // ============ FEED ============

    CROW_ROUTE(app, "/feed")([this](const crow::request& req) {
        return safely([&]() -> crow::response {
            auto limit = validation::parseFeedLimit(req.url_params.get("limit"));
            if (!limit) invalid("'limit' must be an integer");
            auto viewer = viewerId(req);

            // One timestamp for the whole request: every score in the heap build
            // and in the response is computed against the same instant.
            const long long now = unixNow();
            auto liked = viewer ? db.likedPostIds(*viewer) : std::unordered_set<int>{};
            json feed = json::array();
            int rank = 1;
            for (const auto& ranked : feed_manager.getFeed(*limit, now)) {
                json item = postJson(ranked.post, liked.count(ranked.post.id) > 0, ranked.score);
                item["rank"] = rank++;
                feed.push_back(std::move(item));
            }
            return jsonResponse(200, feed);
        });
    });

    // ============ POSTS ============

    CROW_ROUTE(app, "/posts").methods("POST"_method)([this](const crow::request& req) {
        return safely([&]() -> crow::response {
            json body = requireBody(req);
            int user_id = requireId(body, "user_id");
            std::string content = requireText(body, "content", validation::kPostMax);

            int id = unwrap(db.createPost(user_id, content));
            auto post = db.getPost(id);
            if (!post) throw std::runtime_error("created post vanished");
            return jsonResponse(201, postJson(*post, false, post->getScore(unixNow())));
        });
    });

    CROW_ROUTE(app, "/posts/<int>").methods("GET"_method)([this](const crow::request& req, int post_id) {
        return safely([&]() -> crow::response {
            auto viewer = viewerId(req);
            auto post = db.getPost(post_id);
            if (!post) notFound("post not found");

            json comments = json::array();
            for (const auto& comment : db.getComments(post_id)) comments.push_back(commentJson(comment));

            bool liked = viewer && db.isPostLikedByUser(post_id, *viewer);
            json body = postJson(*post, liked, post->getScore(unixNow()));
            body["comments"] = std::move(comments);
            return jsonResponse(200, body);
        });
    });

    CROW_ROUTE(app, "/posts/<int>").methods("DELETE"_method)([this](const crow::request& req, int post_id) {
        return safely([&]() -> crow::response {
            json body = requireBody(req);
            int user_id = requireId(body, "user_id");

            DbStatus status = db.deletePost(post_id, user_id);
            if (status == DbStatus::NotFound) notFound("post not found");
            throwIfFailed(status, "only the author can delete this post");
            return jsonResponse(200, json{{"id", post_id}, {"deleted", true}});
        });
    });

    // ============ LIKES ============

    CROW_ROUTE(app, "/posts/<int>/like").methods("POST"_method)([this](const crow::request& req, int post_id) {
        return safely([&]() -> crow::response {
            int user_id = requireId(requireBody(req), "user_id");
            int likes = unwrap(db.likePost(post_id, user_id));
            return jsonResponse(200, json{{"post_id", post_id}, {"liked", true}, {"likes_count", likes}});
        });
    });

    CROW_ROUTE(app, "/posts/<int>/unlike").methods("POST"_method)([this](const crow::request& req, int post_id) {
        return safely([&]() -> crow::response {
            int user_id = requireId(requireBody(req), "user_id");
            int likes = unwrap(db.unlikePost(post_id, user_id));
            return jsonResponse(200, json{{"post_id", post_id}, {"liked", false}, {"likes_count", likes}});
        });
    });

    // ============ COMMENTS ============

    CROW_ROUTE(app, "/posts/<int>/comments").methods("GET"_method)([this](int post_id) {
        return safely([&]() -> crow::response {
            if (!db.getPost(post_id)) notFound("post not found");
            json comments = json::array();
            for (const auto& comment : db.getComments(post_id)) comments.push_back(commentJson(comment));
            return jsonResponse(200, comments);
        });
    });

    CROW_ROUTE(app, "/posts/<int>/comments").methods("POST"_method)([this](const crow::request& req, int post_id) {
        return safely([&]() -> crow::response {
            json body = requireBody(req);
            int user_id = requireId(body, "user_id");
            std::string text = requireText(body, "text", validation::kCommentMax);

            Comment comment = unwrap(db.addComment(post_id, user_id, text));
            auto post = db.getPost(post_id);
            json out = commentJson(comment);
            out["post_comments_count"] = post ? post->comments_count : 0;
            return jsonResponse(201, out);
        });
    });

    // ============ DEV ============

    if (config.dev_mode) {
        // Wipes and reloads demo data. Only registered when FEEDRANK_DEV=1.
        CROW_ROUTE(app, "/dev/seed").methods("POST"_method)([this]() {
            return safely([&]() -> crow::response {
                SeedSummary s = seedDemoData(db);
                return jsonResponse(200, json{{"users", s.users},
                                              {"posts", s.posts},
                                              {"likes", s.likes},
                                              {"comments", s.comments}});
            });
        });
    }

    // ============ FALLBACK ============

    CROW_CATCHALL_ROUTE(app)([]() { return errorResponse(404, "not_found", "route not found"); });
}

void FeedRankAPI::run() {
    std::cout << "Listening on http://0.0.0.0:" << config.port << std::endl;
    // Crow's own per-request INFO logs are replaced by RequestLogger.
    app.loglevel(crow::LogLevel::Warning);
    app.port(static_cast<std::uint16_t>(config.port)).multithreaded().run();
}
