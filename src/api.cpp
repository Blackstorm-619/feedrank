#include "api.h"

#include <cstdint>
#include <functional>
#include <iostream>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

namespace {

crow::response jsonResponse(int code, const json& body) {
    crow::response res(code, body.dump());
    res.set_header("Content-Type", "application/json");
    return res;
}

crow::response errorResponse(int code, const std::string& message) {
    return jsonResponse(code, json{{"error", message}});
}

int httpStatus(DbStatus status) {
    switch (status) {
        case DbStatus::Ok: return 200;
        case DbStatus::NotFound: return 404;
        case DbStatus::Conflict: return 409;
        case DbStatus::Forbidden: return 403;
    }
    return 500;
}

/// Parses the request body as JSON; returns nullopt if it is not a JSON object.
std::optional<json> parseBody(const crow::request& req) {
    json body = json::parse(req.body, nullptr, /*allow_exceptions=*/false);
    if (body.is_discarded() || !body.is_object()) return std::nullopt;
    return body;
}

/// Reads an integer field; returns nullopt if missing or not an integer.
std::optional<int> intField(const json& body, const char* key) {
    auto it = body.find(key);
    if (it == body.end() || !it->is_number_integer()) return std::nullopt;
    return it->get<int>();
}

/// Reads a string field; returns nullopt if missing or not a string.
std::optional<std::string> stringField(const json& body, const char* key) {
    auto it = body.find(key);
    if (it == body.end() || !it->is_string()) return std::nullopt;
    return it->get<std::string>();
}

json postJson(const Post& post) {
    return json{
        {"id", post.id},
        {"user_id", post.user_id},
        {"username", post.username},
        {"content", post.content},
        {"likes_count", post.likes_count},
        {"comments_count", post.comments_count},
    };
}

json commentJson(const Comment& comment) {
    return json{{"id", comment.id}, {"username", comment.username}, {"text", comment.text}};
}

/// Runs a handler body; unexpected exceptions become a generic 500 (details go to the log).
crow::response safely(const std::function<crow::response()>& body) {
    try {
        return body();
    } catch (const std::exception& e) {
        std::cerr << "Unhandled error: " << e.what() << std::endl;
        return errorResponse(500, "internal server error");
    }
}

}  // namespace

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
    // ============ USERS ============

    CROW_ROUTE(app, "/users").methods("POST"_method)([this](const crow::request& req) {
        return safely([&]() -> crow::response {
            auto body = parseBody(req);
            auto username = body ? stringField(*body, "username") : std::nullopt;
            if (!username) return errorResponse(400, "body must be JSON with a string 'username'");

            auto result = db.createUser(*username);
            if (!result.ok()) return errorResponse(httpStatus(result.status), result.message);
            return jsonResponse(201, json{{"id", result.value}, {"username", *username}});
        });
    });

    CROW_ROUTE(app, "/users/<int>")([this](int user_id) {
        return safely([&]() -> crow::response {
            auto user = db.getUser(user_id);
            if (!user) return errorResponse(404, "user not found");
            return jsonResponse(200, json{{"id", user->id}, {"username", user->username}});
        });
    });

    CROW_ROUTE(app, "/users/<int>/posts")([this](int user_id) {
        return safely([&]() -> crow::response {
            if (!db.getUser(user_id)) return errorResponse(404, "user not found");
            json posts = json::array();
            for (const auto& post : db.getUserPosts(user_id)) posts.push_back(postJson(post));
            return jsonResponse(200, posts);
        });
    });

    // ============ FEED ============

    CROW_ROUTE(app, "/feed")([this](const crow::request& req) {
        return safely([&]() -> crow::response {
            int limit = 10;
            if (const char* param = req.url_params.get("limit")) {
                try {
                    limit = std::stoi(param);
                } catch (...) {
                    limit = 10;
                }
            }

            json feed = json::array();
            for (const auto& post : feed_manager.getFeed(limit)) {
                json item = postJson(post);
                item["score"] = post.getScore();
                feed.push_back(item);
            }
            return jsonResponse(200, feed);
        });
    });

    // ============ POSTS ============

    CROW_ROUTE(app, "/posts").methods("POST"_method)([this](const crow::request& req) {
        return safely([&]() -> crow::response {
            auto body = parseBody(req);
            auto user_id = body ? intField(*body, "user_id") : std::nullopt;
            auto content = body ? stringField(*body, "content") : std::nullopt;
            if (!user_id || !content) {
                return errorResponse(400, "body must be JSON with integer 'user_id' and string 'content'");
            }

            auto result = db.createPost(*user_id, *content);
            if (!result.ok()) return errorResponse(httpStatus(result.status), result.message);

            auto post = db.getPost(result.value);
            if (!post) return errorResponse(500, "internal server error");
            return jsonResponse(201, postJson(*post));
        });
    });

    CROW_ROUTE(app, "/posts/<int>")([this](int post_id) {
        return safely([&]() -> crow::response {
            auto post = db.getPost(post_id);
            if (!post) return errorResponse(404, "post not found");

            json comments = json::array();
            for (const auto& comment : db.getComments(post_id)) comments.push_back(commentJson(comment));

            json body = postJson(*post);
            body["comments"] = comments;
            return jsonResponse(200, body);
        });
    });

    CROW_ROUTE(app, "/posts/<int>").methods("DELETE"_method)([this](const crow::request& req, int post_id) {
        return safely([&]() -> crow::response {
            auto body = parseBody(req);
            auto user_id = body ? intField(*body, "user_id") : std::nullopt;
            if (!user_id) return errorResponse(400, "body must be JSON with integer 'user_id'");

            DbStatus status = db.deletePost(post_id, *user_id);
            if (status == DbStatus::NotFound) return errorResponse(404, "post not found");
            if (status == DbStatus::Forbidden) return errorResponse(403, "only the author can delete this post");
            return jsonResponse(200, json{{"message", "Post deleted"}});
        });
    });

    // ============ LIKES ============

    CROW_ROUTE(app, "/posts/<int>/like").methods("POST"_method)([this](const crow::request& req, int post_id) {
        return safely([&]() -> crow::response {
            auto body = parseBody(req);
            auto user_id = body ? intField(*body, "user_id") : std::nullopt;
            if (!user_id) return errorResponse(400, "body must be JSON with integer 'user_id'");

            auto result = db.likePost(post_id, *user_id);
            if (!result.ok()) return errorResponse(httpStatus(result.status), result.message);
            return jsonResponse(200, json{{"message", "Post liked"}, {"likes_count", result.value}});
        });
    });

    CROW_ROUTE(app, "/posts/<int>/unlike").methods("POST"_method)([this](const crow::request& req, int post_id) {
        return safely([&]() -> crow::response {
            auto body = parseBody(req);
            auto user_id = body ? intField(*body, "user_id") : std::nullopt;
            if (!user_id) return errorResponse(400, "body must be JSON with integer 'user_id'");

            auto result = db.unlikePost(post_id, *user_id);
            if (!result.ok()) return errorResponse(httpStatus(result.status), result.message);
            return jsonResponse(200, json{{"message", "Post unliked"}, {"likes_count", result.value}});
        });
    });

    // ============ COMMENTS ============

    CROW_ROUTE(app, "/posts/<int>/comments").methods("POST"_method)([this](const crow::request& req, int post_id) {
        return safely([&]() -> crow::response {
            auto body = parseBody(req);
            auto user_id = body ? intField(*body, "user_id") : std::nullopt;
            auto text = body ? stringField(*body, "text") : std::nullopt;
            if (!user_id || !text) {
                return errorResponse(400, "body must be JSON with integer 'user_id' and string 'text'");
            }

            auto result = db.addComment(post_id, *user_id, *text);
            if (!result.ok()) return errorResponse(httpStatus(result.status), result.message);

            auto post = db.getPost(post_id);
            json body_json = commentJson(result.value);
            body_json["post_comments_count"] = post ? post->comments_count : 0;
            return jsonResponse(201, body_json);
        });
    });

    CROW_ROUTE(app, "/posts/<int>/comments")([this](int post_id) {
        return safely([&]() -> crow::response {
            if (!db.getPost(post_id)) return errorResponse(404, "post not found");
            json comments = json::array();
            for (const auto& comment : db.getComments(post_id)) comments.push_back(commentJson(comment));
            return jsonResponse(200, comments);
        });
    });

    // ============ HEALTH ============

    CROW_ROUTE(app, "/health")([this]() {
        return safely([&]() -> crow::response {
            if (!db.ping()) return jsonResponse(503, json{{"status", "degraded"}, {"db", "unreachable"}});
            return jsonResponse(200, json{{"status", "ok"}, {"db", "ok"}});
        });
    });
}

void FeedRankAPI::run() {
    app.port(static_cast<std::uint16_t>(config.port)).multithreaded().run();
}
