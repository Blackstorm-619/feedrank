#ifndef DATABASE_H
#define DATABASE_H

#include <sqlite3.h>

#include <mutex>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#include "models.h"

/// Outcome of a database operation that can fail for a domain reason.
enum class DbStatus {
    Ok,
    NotFound,   ///< A referenced user/post/like does not exist
    Conflict,   ///< Uniqueness violated (duplicate username, already liked, not liked)
    Forbidden,  ///< Caller is not allowed to perform the operation (not the owner)
};

/// Result of an operation: a status, a human-readable message on failure,
/// and a value that is meaningful only when status == DbStatus::Ok.
template <typename T>
struct DbResult {
    DbStatus status = DbStatus::Ok;
    T value{};
    std::string message;

    bool ok() const { return status == DbStatus::Ok; }

    static DbResult success(T v) { return {DbStatus::Ok, std::move(v), {}}; }
    static DbResult failure(DbStatus s, std::string msg) { return {s, T{}, std::move(msg)}; }
};

/// Thread-safe SQLite access layer.
///
/// A single connection is shared by all HTTP worker threads; every public
/// method holds an internal mutex for its whole duration, and multi-statement
/// writes run inside a transaction so counters never drift from the rows.
///
/// Expected outcomes (not found, duplicate, not owner) are reported through
/// DbStatus. Unexpected SQLite failures throw std::runtime_error.
class Database {
public:
    /// Opens (or creates) the database file. Use ":memory:" for tests.
    /// @throws std::runtime_error if the file cannot be opened.
    explicit Database(const std::string& path);
    ~Database();

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    /// Applies connection pragmas and creates tables and indexes if missing.
    [[nodiscard]] bool initialize();

    /// Cheap connectivity probe for health checks.
    [[nodiscard]] bool ping();

    // ---- Users ----
    /// @return new user id; Conflict if the username is taken.
    DbResult<int> createUser(const std::string& username);
    std::optional<User> getUser(int user_id);
    /// All users, oldest first.
    std::vector<User> listUsers();

    // ---- Posts ----
    /// @param created_at Unix seconds; defaults to now (seeding passes past times).
    /// @return new post id; NotFound if the user does not exist.
    DbResult<int> createPost(int user_id, const std::string& content,
                             std::optional<long long> created_at = std::nullopt);
    std::optional<Post> getPost(int post_id);
    std::vector<Post> getUserPosts(int user_id);
    std::vector<Post> getAllPosts();
    /// Deletes a post and its likes and comments.
    /// @return NotFound if no such post; Forbidden if user_id is not the author.
    DbStatus deletePost(int post_id, int user_id);

    // ---- Likes ----
    /// @return the post's new like count; NotFound if post/user missing,
    ///         Conflict if the user already liked the post.
    DbResult<int> likePost(int post_id, int user_id);
    /// @return the post's new like count; NotFound if post missing,
    ///         Conflict if the user had not liked the post.
    DbResult<int> unlikePost(int post_id, int user_id);
    bool isPostLikedByUser(int post_id, int user_id);
    /// Ids of every post the user has liked (for "liked by me" flags in one query).
    std::unordered_set<int> likedPostIds(int user_id);

    // ---- Comments ----
    /// @return the created comment; NotFound if post/user missing.
    DbResult<Comment> addComment(int post_id, int user_id, const std::string& text);
    std::vector<Comment> getComments(int post_id);

    // ---- Maintenance ----
    /// Deletes every row and resets id sequences. Used only by dev seeding.
    void clearAll();

private:
    class Statement;
    class Transaction;

    void exec(const char* sql);
    bool userExists(int user_id);
    bool postExists(int post_id);
    void refreshCounts(int post_id);
    static Post readPost(const Statement& stmt);

    std::string db_path;
    sqlite3* db = nullptr;
    std::mutex db_mutex;
};

#endif
