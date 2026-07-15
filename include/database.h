#ifndef DATABASE_H
#define DATABASE_H

#include <sqlite3.h>
#include <string>
#include <vector>
#include "models.h"

class Database {
private:
    sqlite3* db;
    std::string db_path;
    
public:
    Database(const std::string& path = "feedrank.db");
    ~Database();
    
    // Initialize database schema
    bool initialize();
    
    // User operations
    int createUser(const std::string& username);
    User getUser(int user_id);
    User getUserByUsername(const std::string& username);
    
    // Post operations
    int createPost(int user_id, const std::string& content);
    Post getPost(int post_id);
    std::vector<Post> getUserPosts(int user_id);
    std::vector<Post> getAllPosts();
    bool deletePost(int post_id, int user_id);
    
    // Like operations
    bool likePost(int post_id, int user_id);
    bool unlikePost(int post_id, int user_id);
    bool isPostLikedByUser(int post_id, int user_id);
    int getLikeCount(int post_id);
    
    // Comment operations
    int addComment(int post_id, int user_id, const std::string& text);
    std::vector<Comment> getComments(int post_id);
    int getCommentCount(int post_id);
    
    // Helper
    sqlite3* getConnection() { return db; }
    bool isOpen() { return db != nullptr; }
};

#endif
