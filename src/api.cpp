#include "api.h"
#include <cstdint>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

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
    // ============ USER ROUTES ============
    
    // POST /users - Create a new user
    CROW_ROUTE(app, "/users").methods("POST"_method)
    ([this](const crow::request& req) {
        try {
            auto body = crow::json::load(req.body);
            std::string username = body["username"].s();
            
            int user_id = db.createUser(username);
            if (user_id == -1) {
                return crow::response(400, json({{"error", "Failed to create user"}}).dump());
            }
            
            return crow::response(201, json({
                {"id", user_id},
                {"username", username}
            }).dump());
        } catch (const std::exception& e) {
            return crow::response(400, json({{"error", e.what()}}).dump());
        }
    });
    
    // GET /users/{id} - Get user info
    CROW_ROUTE(app, "/users/<int>")
    ([this](int user_id) {
        User user = db.getUser(user_id);
        if (user.id == -1) {
            return crow::response(404, json({{"error", "User not found"}}).dump());
        }
        
        return crow::response(json({
            {"id", user.id},
            {"username", user.username}
        }).dump());
    });
    
    // ============ FEED ROUTES ============
    
    // GET /feed?limit=10 - Get personalized feed
    CROW_ROUTE(app, "/feed")
    ([this](const crow::request& req) {
        int limit = 10;
        auto limit_param = req.url_params.get("limit");
        if (limit_param) {
            try {
                limit = std::stoi(limit_param);
            } catch (...) {
                limit = 10;
            }
        }
        
        std::vector<Post> feed = feed_manager.getFeed(limit);
        json feed_json = json::array();
        
        for (const auto& post : feed) {
            feed_json.push_back(json({
                {"id", post.id},
                {"user_id", post.user_id},
                {"username", post.username},
                {"content", post.content},
                {"likes_count", post.likes_count},
                {"comments_count", post.comments_count},
                {"score", post.getScore()}
            }));
        }
        
        return crow::response(feed_json.dump());
    });
    
    // ============ POST ROUTES ============
    
    // POST /posts - Create a new post
    CROW_ROUTE(app, "/posts").methods("POST"_method)
    ([this](const crow::request& req) {
        try {
            auto body = crow::json::load(req.body);
            int user_id = body["user_id"].i();
            std::string content = body["content"].s();
            
            User user = db.getUser(user_id);
            if (user.id == -1) {
                return crow::response(404, json({{"error", "User not found"}}).dump());
            }
            
            int post_id = db.createPost(user_id, content);
            if (post_id == -1) {
                return crow::response(400, json({{"error", "Failed to create post"}}).dump());
            }
            
            Post post = db.getPost(post_id);
            return crow::response(201, json({
                {"id", post.id},
                {"user_id", post.user_id},
                {"username", post.username},
                {"content", post.content},
                {"likes_count", 0},
                {"comments_count", 0}
            }).dump());
        } catch (const std::exception& e) {
            return crow::response(400, json({{"error", e.what()}}).dump());
        }
    });
    
    // GET /posts/{id} - Get post details
    CROW_ROUTE(app, "/posts/<int>")
    ([this](int post_id) {
        Post post = db.getPost(post_id);
        if (post.id == -1) {
            return crow::response(404, json({{"error", "Post not found"}}).dump());
        }
        
        std::vector<Comment> comments = db.getComments(post_id);
        json comments_json = json::array();
        
        for (const auto& comment : comments) {
            comments_json.push_back(json({
                {"id", comment.id},
                {"username", comment.username},
                {"text", comment.text}
            }));
        }
        
        return crow::response(json({
            {"id", post.id},
            {"user_id", post.user_id},
            {"username", post.username},
            {"content", post.content},
            {"likes_count", post.likes_count},
            {"comments_count", post.comments_count},
            {"comments", comments_json}
        }).dump());
    });
    
    // DELETE /posts/{id} - Delete a post
    CROW_ROUTE(app, "/posts/<int>").methods("DELETE"_method)
    ([this](const crow::request& req, int post_id) {
        try {
            auto body = crow::json::load(req.body);
            int user_id = body["user_id"].i();
            
            Post post = db.getPost(post_id);
            if (post.id == -1) {
                return crow::response(404, json({{"error", "Post not found"}}).dump());
            }
            
            if (post.user_id != user_id) {
                return crow::response(403, json({{"error", "Unauthorized"}}).dump());
            }
            
            bool success = db.deletePost(post_id, user_id);
            if (!success) {
                return crow::response(400, json({{"error", "Failed to delete post"}}).dump());
            }
            
            return crow::response(200, json({{"message", "Post deleted"}}).dump());
        } catch (const std::exception& e) {
            return crow::response(400, json({{"error", e.what()}}).dump());
        }
    });
    
    // GET /users/{id}/posts - Get posts by user
    CROW_ROUTE(app, "/users/<int>/posts")
    ([this](int user_id) {
        User user = db.getUser(user_id);
        if (user.id == -1) {
            return crow::response(404, json({{"error", "User not found"}}).dump());
        }
        
        std::vector<Post> posts = db.getUserPosts(user_id);
        json posts_json = json::array();
        
        for (const auto& post : posts) {
            posts_json.push_back(json({
                {"id", post.id},
                {"user_id", post.user_id},
                {"username", post.username},
                {"content", post.content},
                {"likes_count", post.likes_count},
                {"comments_count", post.comments_count}
            }));
        }
        
        return crow::response(posts_json.dump());
    });
    
    // ============ LIKE ROUTES ============
    
    // POST /posts/{id}/like - Like a post
    CROW_ROUTE(app, "/posts/<int>/like").methods("POST"_method)
    ([this](const crow::request& req, int post_id) {
        try {
            auto body = crow::json::load(req.body);
            int user_id = body["user_id"].i();
            
            Post post = db.getPost(post_id);
            if (post.id == -1) {
                return crow::response(404, json({{"error", "Post not found"}}).dump());
            }
            
            if (db.isPostLikedByUser(post_id, user_id)) {
                return crow::response(400, json({{"error", "Post already liked"}}).dump());
            }
            
            bool success = db.likePost(post_id, user_id);
            if (!success) {
                return crow::response(400, json({{"error", "Failed to like post"}}).dump());
            }
            
            Post updated_post = db.getPost(post_id);
            return crow::response(json({
                {"message", "Post liked"},
                {"likes_count", updated_post.likes_count}
            }).dump());
        } catch (const std::exception& e) {
            return crow::response(400, json({{"error", e.what()}}).dump());
        }
    });
    
    // POST /posts/{id}/unlike - Unlike a post
    CROW_ROUTE(app, "/posts/<int>/unlike").methods("POST"_method)
    ([this](const crow::request& req, int post_id) {
        try {
            auto body = crow::json::load(req.body);
            int user_id = body["user_id"].i();
            
            Post post = db.getPost(post_id);
            if (post.id == -1) {
                return crow::response(404, json({{"error", "Post not found"}}).dump());
            }
            
            bool success = db.unlikePost(post_id, user_id);
            if (!success) {
                return crow::response(400, json({{"error", "Failed to unlike post"}}).dump());
            }
            
            Post updated_post = db.getPost(post_id);
            return crow::response(json({
                {"message", "Post unliked"},
                {"likes_count", updated_post.likes_count}
            }).dump());
        } catch (const std::exception& e) {
            return crow::response(400, json({{"error", e.what()}}).dump());
        }
    });
    
    // ============ COMMENT ROUTES ============
    
    // POST /posts/{id}/comments - Add comment
    CROW_ROUTE(app, "/posts/<int>/comments").methods("POST"_method)
    ([this](const crow::request& req, int post_id) {
        try {
            auto body = crow::json::load(req.body);
            int user_id = body["user_id"].i();
            std::string text = body["text"].s();
            
            Post post = db.getPost(post_id);
            if (post.id == -1) {
                return crow::response(404, json({{"error", "Post not found"}}).dump());
            }
            
            int comment_id = db.addComment(post_id, user_id, text);
            if (comment_id == -1) {
                return crow::response(400, json({{"error", "Failed to add comment"}}).dump());
            }
            
            User user = db.getUser(user_id);
            Post updated_post = db.getPost(post_id);
            
            return crow::response(201, json({
                {"id", comment_id},
                {"username", user.username},
                {"text", text},
                {"post_comments_count", updated_post.comments_count}
            }).dump());
        } catch (const std::exception& e) {
            return crow::response(400, json({{"error", e.what()}}).dump());
        }
    });
    
    // GET /posts/{id}/comments - Get all comments on post
    CROW_ROUTE(app, "/posts/<int>/comments")
    ([this](int post_id) {
        Post post = db.getPost(post_id);
        if (post.id == -1) {
            return crow::response(404, json({{"error", "Post not found"}}).dump());
        }
        
        std::vector<Comment> comments = db.getComments(post_id);
        json comments_json = json::array();
        
        for (const auto& comment : comments) {
            comments_json.push_back(json({
                {"id", comment.id},
                {"username", comment.username},
                {"text", comment.text}
            }));
        }
        
        return crow::response(comments_json.dump());
    });
    
    // ============ HEALTH CHECK ============
    
    CROW_ROUTE(app, "/health")
    ([]() {
        return crow::response(200, json({{"status", "ok"}}).dump());
    });
}

void FeedRankAPI::run() {
    app.port(static_cast<std::uint16_t>(config.port)).multithreaded().run();
}
