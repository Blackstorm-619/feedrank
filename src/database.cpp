#include "database.h"

#include <cstdio>
#include <ctime>
#include <stdexcept>
#include <utility>

// ===========================================================================
// RAII helpers
// ===========================================================================

/// Prepared statement that finalizes itself. Throws on prepare failure.
class Database::Statement {
public:
    Statement(sqlite3* conn, const char* sql) : conn(conn) {
        if (sqlite3_prepare_v2(conn, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            throw std::runtime_error(std::string("SQL prepare failed: ") + sqlite3_errmsg(conn));
        }
    }
    ~Statement() { sqlite3_finalize(stmt); }

    Statement(const Statement&) = delete;
    Statement& operator=(const Statement&) = delete;

    Statement& bind(int index, int value) {
        sqlite3_bind_int(stmt, index, value);
        return *this;
    }
    Statement& bind(int index, long long value) {
        sqlite3_bind_int64(stmt, index, value);
        return *this;
    }
    Statement& bind(int index, const std::string& value) {
        sqlite3_bind_text(stmt, index, value.c_str(), static_cast<int>(value.size()), SQLITE_TRANSIENT);
        return *this;
    }

    /// Advances to the next row. Returns true on SQLITE_ROW, false on SQLITE_DONE.
    bool next() {
        int rc = sqlite3_step(stmt);
        if (rc == SQLITE_ROW) return true;
        if (rc == SQLITE_DONE) return false;
        throw std::runtime_error(std::string("SQL step failed: ") + sqlite3_errmsg(conn));
    }

    /// Runs a write statement. Returns SQLITE_DONE or a SQLITE_CONSTRAINT_* code;
    /// throws on any other failure.
    int write() {
        int rc = sqlite3_step(stmt);
        if (rc == SQLITE_DONE || (rc & 0xff) == SQLITE_CONSTRAINT) return rc;
        throw std::runtime_error(std::string("SQL write failed: ") + sqlite3_errmsg(conn));
    }

    int columnInt(int col) const { return sqlite3_column_int(stmt, col); }
    long long columnInt64(int col) const { return sqlite3_column_int64(stmt, col); }
    std::string columnText(int col) const {
        const unsigned char* text = sqlite3_column_text(stmt, col);
        return text ? std::string(reinterpret_cast<const char*>(text)) : std::string();
    }

private:
    sqlite3* conn;
    sqlite3_stmt* stmt = nullptr;
};

/// BEGIN IMMEDIATE on construction; ROLLBACK on destruction unless committed.
class Database::Transaction {
public:
    explicit Transaction(Database& database) : database(database) { database.exec("BEGIN IMMEDIATE;"); }
    ~Transaction() {
        if (!committed) sqlite3_exec(database.db, "ROLLBACK;", nullptr, nullptr, nullptr);
    }

    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    void commit() {
        database.exec("COMMIT;");
        committed = true;
    }

private:
    Database& database;
    bool committed = false;
};

namespace {

constexpr const char* kPostColumns = R"(
    SELECT p.id, p.user_id, p.content, p.created_at, p.likes_count, p.comments_count, u.username
    FROM posts p
    JOIN users u ON p.user_id = u.id
)";

long long now() { return static_cast<long long>(std::time(nullptr)); }

}  // namespace

// ===========================================================================
// Lifecycle
// ===========================================================================

Database::Database(const std::string& path) : db_path(path) {
    int flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX;
    if (sqlite3_open_v2(path.c_str(), &db, flags, nullptr) != SQLITE_OK) {
        std::string msg = db ? sqlite3_errmsg(db) : "out of memory";
        sqlite3_close(db);
        db = nullptr;
        throw std::runtime_error("Cannot open database '" + path + "': " + msg);
    }
    sqlite3_extended_result_codes(db, 1);
    sqlite3_busy_timeout(db, 5000);
}

Database::~Database() {
    if (db) sqlite3_close(db);
}

void Database::exec(const char* sql) {
    char* err = nullptr;
    if (sqlite3_exec(db, sql, nullptr, nullptr, &err) != SQLITE_OK) {
        std::string msg = err ? err : sqlite3_errmsg(db);
        sqlite3_free(err);
        throw std::runtime_error("SQL exec failed: " + msg);
    }
}

bool Database::initialize() {
    std::lock_guard<std::mutex> lock(db_mutex);
    try {
        exec("PRAGMA foreign_keys = ON;");
        exec("PRAGMA journal_mode = WAL;");
        exec("PRAGMA synchronous = NORMAL;");
        exec(R"(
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
                likes_count INTEGER NOT NULL DEFAULT 0,
                comments_count INTEGER NOT NULL DEFAULT 0,
                FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE
            );

            CREATE TABLE IF NOT EXISTS likes (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                post_id INTEGER NOT NULL,
                user_id INTEGER NOT NULL,
                created_at INTEGER NOT NULL,
                UNIQUE(post_id, user_id),
                FOREIGN KEY(post_id) REFERENCES posts(id) ON DELETE CASCADE,
                FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE
            );

            CREATE TABLE IF NOT EXISTS comments (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                post_id INTEGER NOT NULL,
                user_id INTEGER NOT NULL,
                text TEXT NOT NULL,
                created_at INTEGER NOT NULL,
                FOREIGN KEY(post_id) REFERENCES posts(id) ON DELETE CASCADE,
                FOREIGN KEY(user_id) REFERENCES users(id) ON DELETE CASCADE
            );

            CREATE INDEX IF NOT EXISTS idx_posts_created_at ON posts(created_at);
            CREATE INDEX IF NOT EXISTS idx_posts_user_id ON posts(user_id);
            CREATE INDEX IF NOT EXISTS idx_comments_post_id ON comments(post_id);
            CREATE INDEX IF NOT EXISTS idx_likes_user_id ON likes(user_id);
        )");
        return true;
    } catch (const std::exception& e) {
        // Surface the reason to the operator; main() exits on false.
        std::fprintf(stderr, "Database initialization failed: %s\n", e.what());
        return false;
    }
}

bool Database::ping() {
    std::lock_guard<std::mutex> lock(db_mutex);
    try {
        Statement stmt(db, "SELECT 1;");
        return stmt.next() && stmt.columnInt(0) == 1;
    } catch (const std::exception&) {
        return false;
    }
}

// ===========================================================================
// Private helpers (caller must hold db_mutex)
// ===========================================================================

bool Database::userExists(int user_id) {
    Statement stmt(db, "SELECT 1 FROM users WHERE id = ?;");
    stmt.bind(1, user_id);
    return stmt.next();
}

bool Database::postExists(int post_id) {
    Statement stmt(db, "SELECT 1 FROM posts WHERE id = ?;");
    stmt.bind(1, post_id);
    return stmt.next();
}

/// Recomputes a post's denormalized counters from the likes/comments rows.
void Database::refreshCounts(int post_id) {
    Statement stmt(db, R"(
        UPDATE posts SET
            likes_count    = (SELECT COUNT(*) FROM likes    WHERE post_id = ?1),
            comments_count = (SELECT COUNT(*) FROM comments WHERE post_id = ?1)
        WHERE id = ?1;
    )");
    stmt.bind(1, post_id);
    stmt.write();
}

/// Reads a row produced by kPostColumns.
Post Database::readPost(const Statement& stmt) {
    Post post;
    post.id = stmt.columnInt(0);
    post.user_id = stmt.columnInt(1);
    post.content = stmt.columnText(2);
    post.created_at = stmt.columnInt64(3);
    post.likes_count = stmt.columnInt(4);
    post.comments_count = stmt.columnInt(5);
    post.username = stmt.columnText(6);
    return post;
}

// ===========================================================================
// Users
// ===========================================================================

DbResult<int> Database::createUser(const std::string& username) {
    std::lock_guard<std::mutex> lock(db_mutex);
    Statement stmt(db, "INSERT INTO users (username, created_at) VALUES (?, ?);");
    stmt.bind(1, username).bind(2, now());
    if (stmt.write() != SQLITE_DONE) {
        return DbResult<int>::failure(DbStatus::Conflict, "username already taken");
    }
    return DbResult<int>::success(static_cast<int>(sqlite3_last_insert_rowid(db)));
}

std::optional<User> Database::getUser(int user_id) {
    std::lock_guard<std::mutex> lock(db_mutex);
    Statement stmt(db, "SELECT id, username, created_at FROM users WHERE id = ?;");
    stmt.bind(1, user_id);
    if (!stmt.next()) return std::nullopt;
    User user;
    user.id = stmt.columnInt(0);
    user.username = stmt.columnText(1);
    user.created_at = stmt.columnInt64(2);
    return user;
}

std::vector<User> Database::listUsers() {
    std::lock_guard<std::mutex> lock(db_mutex);
    Statement stmt(db, "SELECT id, username, created_at FROM users ORDER BY id ASC;");
    std::vector<User> users;
    while (stmt.next()) {
        User user;
        user.id = stmt.columnInt(0);
        user.username = stmt.columnText(1);
        user.created_at = stmt.columnInt64(2);
        users.push_back(std::move(user));
    }
    return users;
}

// ===========================================================================
// Posts
// ===========================================================================

DbResult<int> Database::createPost(int user_id, const std::string& content,
                                   std::optional<long long> created_at) {
    std::lock_guard<std::mutex> lock(db_mutex);
    if (!userExists(user_id)) {
        return DbResult<int>::failure(DbStatus::NotFound, "user not found");
    }
    Statement stmt(db, "INSERT INTO posts (user_id, content, created_at) VALUES (?, ?, ?);");
    stmt.bind(1, user_id).bind(2, content).bind(3, created_at.value_or(now()));
    if (stmt.write() != SQLITE_DONE) {
        return DbResult<int>::failure(DbStatus::NotFound, "user not found");
    }
    return DbResult<int>::success(static_cast<int>(sqlite3_last_insert_rowid(db)));
}

std::optional<Post> Database::getPost(int post_id) {
    std::lock_guard<std::mutex> lock(db_mutex);
    Statement stmt(db, (std::string(kPostColumns) + " WHERE p.id = ?;").c_str());
    stmt.bind(1, post_id);
    if (!stmt.next()) return std::nullopt;
    return readPost(stmt);
}

std::vector<Post> Database::getUserPosts(int user_id) {
    std::lock_guard<std::mutex> lock(db_mutex);
    Statement stmt(db, (std::string(kPostColumns) + " WHERE p.user_id = ? ORDER BY p.created_at DESC, p.id DESC;").c_str());
    stmt.bind(1, user_id);
    std::vector<Post> posts;
    while (stmt.next()) posts.push_back(readPost(stmt));
    return posts;
}

std::vector<Post> Database::getAllPosts() {
    std::lock_guard<std::mutex> lock(db_mutex);
    Statement stmt(db, (std::string(kPostColumns) + " ORDER BY p.created_at DESC, p.id DESC;").c_str());
    std::vector<Post> posts;
    while (stmt.next()) posts.push_back(readPost(stmt));
    return posts;
}

DbStatus Database::deletePost(int post_id, int user_id) {
    std::lock_guard<std::mutex> lock(db_mutex);
    Transaction tx(*this);

    Statement owner(db, "SELECT user_id FROM posts WHERE id = ?;");
    owner.bind(1, post_id);
    if (!owner.next()) return DbStatus::NotFound;
    if (owner.columnInt(0) != user_id) return DbStatus::Forbidden;

    // Explicit child deletes so databases created before ON DELETE CASCADE are handled too.
    Statement likes(db, "DELETE FROM likes WHERE post_id = ?;");
    likes.bind(1, post_id).write();
    Statement comments(db, "DELETE FROM comments WHERE post_id = ?;");
    comments.bind(1, post_id).write();
    Statement post(db, "DELETE FROM posts WHERE id = ?;");
    post.bind(1, post_id).write();

    tx.commit();
    return DbStatus::Ok;
}

// ===========================================================================
// Likes
// ===========================================================================

DbResult<int> Database::likePost(int post_id, int user_id) {
    std::lock_guard<std::mutex> lock(db_mutex);
    Transaction tx(*this);

    if (!postExists(post_id)) return DbResult<int>::failure(DbStatus::NotFound, "post not found");
    if (!userExists(user_id)) return DbResult<int>::failure(DbStatus::NotFound, "user not found");

    Statement insert(db, "INSERT INTO likes (post_id, user_id, created_at) VALUES (?, ?, ?);");
    insert.bind(1, post_id).bind(2, user_id).bind(3, now());
    if (insert.write() != SQLITE_DONE) {
        return DbResult<int>::failure(DbStatus::Conflict, "post already liked by this user");
    }

    refreshCounts(post_id);
    Statement count(db, "SELECT likes_count FROM posts WHERE id = ?;");
    count.bind(1, post_id);
    count.next();
    int likes = count.columnInt(0);

    tx.commit();
    return DbResult<int>::success(likes);
}

DbResult<int> Database::unlikePost(int post_id, int user_id) {
    std::lock_guard<std::mutex> lock(db_mutex);
    Transaction tx(*this);

    if (!postExists(post_id)) return DbResult<int>::failure(DbStatus::NotFound, "post not found");

    Statement del(db, "DELETE FROM likes WHERE post_id = ? AND user_id = ?;");
    del.bind(1, post_id).bind(2, user_id).write();
    if (sqlite3_changes(db) == 0) {
        return DbResult<int>::failure(DbStatus::Conflict, "post is not liked by this user");
    }

    refreshCounts(post_id);
    Statement count(db, "SELECT likes_count FROM posts WHERE id = ?;");
    count.bind(1, post_id);
    count.next();
    int likes = count.columnInt(0);

    tx.commit();
    return DbResult<int>::success(likes);
}

bool Database::isPostLikedByUser(int post_id, int user_id) {
    std::lock_guard<std::mutex> lock(db_mutex);
    Statement stmt(db, "SELECT 1 FROM likes WHERE post_id = ? AND user_id = ? LIMIT 1;");
    stmt.bind(1, post_id).bind(2, user_id);
    return stmt.next();
}

std::unordered_set<int> Database::likedPostIds(int user_id) {
    std::lock_guard<std::mutex> lock(db_mutex);
    Statement stmt(db, "SELECT post_id FROM likes WHERE user_id = ?;");
    stmt.bind(1, user_id);
    std::unordered_set<int> ids;
    while (stmt.next()) ids.insert(stmt.columnInt(0));
    return ids;
}

// ===========================================================================
// Comments
// ===========================================================================

DbResult<Comment> Database::addComment(int post_id, int user_id, const std::string& text) {
    std::lock_guard<std::mutex> lock(db_mutex);
    Transaction tx(*this);

    if (!postExists(post_id)) return DbResult<Comment>::failure(DbStatus::NotFound, "post not found");

    Statement user(db, "SELECT username FROM users WHERE id = ?;");
    user.bind(1, user_id);
    if (!user.next()) return DbResult<Comment>::failure(DbStatus::NotFound, "user not found");

    Comment comment;
    comment.post_id = post_id;
    comment.user_id = user_id;
    comment.text = text;
    comment.created_at = now();
    comment.username = user.columnText(0);

    Statement insert(db, "INSERT INTO comments (post_id, user_id, text, created_at) VALUES (?, ?, ?, ?);");
    insert.bind(1, post_id).bind(2, user_id).bind(3, text).bind(4, comment.created_at);
    if (insert.write() != SQLITE_DONE) {
        return DbResult<Comment>::failure(DbStatus::NotFound, "post or user not found");
    }
    comment.id = static_cast<int>(sqlite3_last_insert_rowid(db));

    refreshCounts(post_id);
    tx.commit();
    return DbResult<Comment>::success(std::move(comment));
}

std::vector<Comment> Database::getComments(int post_id) {
    std::lock_guard<std::mutex> lock(db_mutex);
    Statement stmt(db, R"(
        SELECT c.id, c.post_id, c.user_id, c.text, c.created_at, u.username
        FROM comments c
        JOIN users u ON c.user_id = u.id
        WHERE c.post_id = ?
        ORDER BY c.created_at ASC, c.id ASC;
    )");
    stmt.bind(1, post_id);
    std::vector<Comment> comments;
    while (stmt.next()) {
        Comment comment;
        comment.id = stmt.columnInt(0);
        comment.post_id = stmt.columnInt(1);
        comment.user_id = stmt.columnInt(2);
        comment.text = stmt.columnText(3);
        comment.created_at = stmt.columnInt64(4);
        comment.username = stmt.columnText(5);
        comments.push_back(std::move(comment));
    }
    return comments;
}

// ===========================================================================
// Maintenance
// ===========================================================================

void Database::clearAll() {
    std::lock_guard<std::mutex> lock(db_mutex);
    Transaction tx(*this);
    exec("DELETE FROM likes; DELETE FROM comments; DELETE FROM posts; DELETE FROM users;");
    exec("DELETE FROM sqlite_sequence;");
    tx.commit();
}
