#include "database.h"
#include <iostream>
#include <stdexcept>

Database::Database(const std::string& path) : db_path(path), db(nullptr) {
    int rc = sqlite3_open(path.c_str(), &db);
    if (rc) {
        throw std::runtime_error("Cannot open database: " + std::string(sqlite3_errmsg(db)));
    }
}

Database::~Database() {
    if (db) {
        sqlite3_close(db);
    }
}

bool Database::initialize() {
    const char* sql = R"(
        CREATE TABLE IF NOT EXISTS users (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            username TEXT UNIQUE NOT NULL,
            created_at INTEGER NOT NULL
        );
        
        CREATE TABLE IF NOT EXISTS posts (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            user_id INTEGER NOT NULL,
            content TEXT NOT NULL,
            created_at INTEGER NOT NULL,
            likes_count INTEGER DEFAULT 0,
            comments_count INTEGER DEFAULT 0,
            FOREIGN KEY(user_id) REFERENCES users(id)
        );
        
        CREATE TABLE IF NOT EXISTS likes (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            post_id INTEGER NOT NULL,
            user_id INTEGER NOT NULL,
            created_at INTEGER NOT NULL,
            UNIQUE(post_id, user_id),
            FOREIGN KEY(post_id) REFERENCES posts(id),
            FOREIGN KEY(user_id) REFERENCES users(id)
        );
        
        CREATE TABLE IF NOT EXISTS comments (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            post_id INTEGER NOT NULL,
            user_id INTEGER NOT NULL,
            text TEXT NOT NULL,
            created_at INTEGER NOT NULL,
            FOREIGN KEY(post_id) REFERENCES posts(id),
            FOREIGN KEY(user_id) REFERENCES users(id)
        );
    )";
    
    char* err_msg = nullptr;
    int rc = sqlite3_exec(db, sql, nullptr, nullptr, &err_msg);
    
    if (rc != SQLITE_OK) {
        std::cerr << "SQL error: " << err_msg << std::endl;
        sqlite3_free(err_msg);
        return false;
    }
    
    return true;
}

// ============ USER OPERATIONS ============

int Database::createUser(const std::string& username) {
    const char* sql = "INSERT INTO users (username, created_at) VALUES (?, ?);";
    sqlite3_stmt* stmt;
    
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Prepare failed: " << sqlite3_errmsg(db) << std::endl;
        return -1;
    }
    
    sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_int64(stmt, 2, std::time(nullptr));
    
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        std::cerr << "Insert failed: " << sqlite3_errmsg(db) << std::endl;
        sqlite3_finalize(stmt);
        return -1;
    }
    
    int user_id = sqlite3_last_insert_rowid(db);
    sqlite3_finalize(stmt);
    return user_id;
}

User Database::getUser(int user_id) {
    const char* sql = "SELECT id, username, created_at FROM users WHERE id = ?;";
    sqlite3_stmt* stmt;
    User user = {-1, "", 0};
    
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return user;
    }
    
    sqlite3_bind_int(stmt, 1, user_id);
    
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        user.id = sqlite3_column_int(stmt, 0);
        user.username = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        user.created_at = sqlite3_column_int64(stmt, 2);
    }
    
    sqlite3_finalize(stmt);
    return user;
}

User Database::getUserByUsername(const std::string& username) {
    const char* sql = "SELECT id, username, created_at FROM users WHERE username = ?;";
    sqlite3_stmt* stmt;
    User user = {-1, "", 0};
    
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return user;
    }
    
    sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_STATIC);
    
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        user.id = sqlite3_column_int(stmt, 0);
        user.username = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
        user.created_at = sqlite3_column_int64(stmt, 2);
    }
    
    sqlite3_finalize(stmt);
    return user;
}

// ============ POST OPERATIONS ============

int Database::createPost(int user_id, const std::string& content) {
    const char* sql = "INSERT INTO posts (user_id, content, created_at) VALUES (?, ?, ?);";
    sqlite3_stmt* stmt;
    
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return -1;
    }
    
    sqlite3_bind_int(stmt, 1, user_id);
    sqlite3_bind_text(stmt, 2, content.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_int64(stmt, 3, std::time(nullptr));
    
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        sqlite3_finalize(stmt);
        return -1;
    }
    
    int post_id = sqlite3_last_insert_rowid(db);
    sqlite3_finalize(stmt);
    return post_id;
}

Post Database::getPost(int post_id) {
    const char* sql = R"(
        SELECT p.id, p.user_id, p.content, p.created_at, p.likes_count, p.comments_count, u.username
        FROM posts p
        JOIN users u ON p.user_id = u.id
        WHERE p.id = ?;
    )";
    sqlite3_stmt* stmt;
    Post post = {-1, -1, "", 0, 0, 0, ""};
    
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return post;
    }
    
    sqlite3_bind_int(stmt, 1, post_id);
    
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        post.id = sqlite3_column_int(stmt, 0);
        post.user_id = sqlite3_column_int(stmt, 1);
        post.content = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        post.created_at = sqlite3_column_int64(stmt, 3);
        post.likes_count = sqlite3_column_int(stmt, 4);
        post.comments_count = sqlite3_column_int(stmt, 5);
        post.username = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 6));
    }
    
    sqlite3_finalize(stmt);
    return post;
}

std::vector<Post> Database::getUserPosts(int user_id) {
    const char* sql = R"(
        SELECT p.id, p.user_id, p.content, p.created_at, p.likes_count, p.comments_count, u.username
        FROM posts p
        JOIN users u ON p.user_id = u.id
        WHERE p.user_id = ?
        ORDER BY p.created_at DESC;
    )";
    sqlite3_stmt* stmt;
    std::vector<Post> posts;
    
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return posts;
    }
    
    sqlite3_bind_int(stmt, 1, user_id);
    
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        Post post;
        post.id = sqlite3_column_int(stmt, 0);
        post.user_id = sqlite3_column_int(stmt, 1);
        post.content = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        post.created_at = sqlite3_column_int64(stmt, 3);
        post.likes_count = sqlite3_column_int(stmt, 4);
        post.comments_count = sqlite3_column_int(stmt, 5);
        post.username = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 6));
        posts.push_back(post);
    }
    
    sqlite3_finalize(stmt);
    return posts;
}

std::vector<Post> Database::getAllPosts() {
    const char* sql = R"(
        SELECT p.id, p.user_id, p.content, p.created_at, p.likes_count, p.comments_count, u.username
        FROM posts p
        JOIN users u ON p.user_id = u.id
        ORDER BY p.created_at DESC;
    )";
    sqlite3_stmt* stmt;
    std::vector<Post> posts;
    
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return posts;
    }
    
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        Post post;
        post.id = sqlite3_column_int(stmt, 0);
        post.user_id = sqlite3_column_int(stmt, 1);
        post.content = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 2));
        post.created_at = sqlite3_column_int64(stmt, 3);
        post.likes_count = sqlite3_column_int(stmt, 4);
        post.comments_count = sqlite3_column_int(stmt, 5);
        post.username = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 6));
        posts.push_back(post);
    }
    
    sqlite3_finalize(stmt);
    return posts;
}

bool Database::deletePost(int post_id, int user_id) {
    const char* sql = "DELETE FROM posts WHERE id = ? AND user_id = ?;";
    sqlite3_stmt* stmt;
    
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    
    sqlite3_bind_int(stmt, 1, post_id);
    sqlite3_bind_int(stmt, 2, user_id);
    
    bool success = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);
    return success;
}

// ============ LIKE OPERATIONS ============

bool Database::likePost(int post_id, int user_id) {
    const char* sql = "INSERT INTO likes (post_id, user_id, created_at) VALUES (?, ?, ?);";
    sqlite3_stmt* stmt;
    
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    
    sqlite3_bind_int(stmt, 1, post_id);
    sqlite3_bind_int(stmt, 2, user_id);
    sqlite3_bind_int64(stmt, 3, std::time(nullptr));
    
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        sqlite3_finalize(stmt);
        return false;
    }
    
    sqlite3_finalize(stmt);
    
    // Update post likes_count
    const char* update_sql = "UPDATE posts SET likes_count = likes_count + 1 WHERE id = ?;";
    if (sqlite3_prepare_v2(db, update_sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    
    sqlite3_bind_int(stmt, 1, post_id);
    bool success = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);
    return success;
}

bool Database::unlikePost(int post_id, int user_id) {
    const char* sql = "DELETE FROM likes WHERE post_id = ? AND user_id = ?;";
    sqlite3_stmt* stmt;
    
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    
    sqlite3_bind_int(stmt, 1, post_id);
    sqlite3_bind_int(stmt, 2, user_id);
    
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        sqlite3_finalize(stmt);
        return false;
    }
    
    sqlite3_finalize(stmt);
    
    // Update post likes_count
    const char* update_sql = "UPDATE posts SET likes_count = MAX(0, likes_count - 1) WHERE id = ?;";
    if (sqlite3_prepare_v2(db, update_sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    
    sqlite3_bind_int(stmt, 1, post_id);
    bool success = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);
    return success;
}

bool Database::isPostLikedByUser(int post_id, int user_id) {
    const char* sql = "SELECT 1 FROM likes WHERE post_id = ? AND user_id = ? LIMIT 1;";
    sqlite3_stmt* stmt;
    
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return false;
    }
    
    sqlite3_bind_int(stmt, 1, post_id);
    sqlite3_bind_int(stmt, 2, user_id);
    
    bool liked = (sqlite3_step(stmt) == SQLITE_ROW);
    sqlite3_finalize(stmt);
    return liked;
}

int Database::getLikeCount(int post_id) {
    const char* sql = "SELECT COUNT(*) FROM likes WHERE post_id = ?;";
    sqlite3_stmt* stmt;
    int count = 0;
    
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return 0;
    }
    
    sqlite3_bind_int(stmt, 1, post_id);
    
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        count = sqlite3_column_int(stmt, 0);
    }
    
    sqlite3_finalize(stmt);
    return count;
}

// ============ COMMENT OPERATIONS ============

int Database::addComment(int post_id, int user_id, const std::string& text) {
    const char* sql = "INSERT INTO comments (post_id, user_id, text, created_at) VALUES (?, ?, ?, ?);";
    sqlite3_stmt* stmt;
    
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return -1;
    }
    
    sqlite3_bind_int(stmt, 1, post_id);
    sqlite3_bind_int(stmt, 2, user_id);
    sqlite3_bind_text(stmt, 3, text.c_str(), -1, SQLITE_STATIC);
    sqlite3_bind_int64(stmt, 4, std::time(nullptr));
    
    if (sqlite3_step(stmt) != SQLITE_DONE) {
        sqlite3_finalize(stmt);
        return -1;
    }
    
    int comment_id = sqlite3_last_insert_rowid(db);
    sqlite3_finalize(stmt);
    
    // Update post comments_count
    const char* update_sql = "UPDATE posts SET comments_count = comments_count + 1 WHERE id = ?;";
    if (sqlite3_prepare_v2(db, update_sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return comment_id;
    }
    
    sqlite3_bind_int(stmt, 1, post_id);
    sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    
    return comment_id;
}

std::vector<Comment> Database::getComments(int post_id) {
    const char* sql = R"(
        SELECT c.id, c.post_id, c.user_id, c.text, c.created_at, u.username
        FROM comments c
        JOIN users u ON c.user_id = u.id
        WHERE c.post_id = ?
        ORDER BY c.created_at ASC;
    )";
    sqlite3_stmt* stmt;
    std::vector<Comment> comments;
    
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return comments;
    }
    
    sqlite3_bind_int(stmt, 1, post_id);
    
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        Comment comment;
        comment.id = sqlite3_column_int(stmt, 0);
        comment.post_id = sqlite3_column_int(stmt, 1);
        comment.user_id = sqlite3_column_int(stmt, 2);
        comment.text = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 3));
        comment.created_at = sqlite3_column_int64(stmt, 4);
        comment.username = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5));
        comments.push_back(comment);
    }
    
    sqlite3_finalize(stmt);
    return comments;
}

int Database::getCommentCount(int post_id) {
    const char* sql = "SELECT COUNT(*) FROM comments WHERE post_id = ?;";
    sqlite3_stmt* stmt;
    int count = 0;
    
    if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
        return 0;
    }
    
    sqlite3_bind_int(stmt, 1, post_id);
    
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        count = sqlite3_column_int(stmt, 0);
    }
    
    sqlite3_finalize(stmt);
    return count;
}
