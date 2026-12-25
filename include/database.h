#ifndef DATABASE_H
#define DATABASE_H

#include <sqlite3.h>
#include <string>
#include <vector>
#include "models.h"

class Database {
private:
    std::string db_path;
    sqlite3* db;
    
public:
    Database(const std::string& path = "feedrank.db");
    ~Database();
    
    // Initialize database schema
    bool initialize();
    
    // User operations
    int createUser(const std::string& username);
    User getUser(int user_id);
    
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
    
    // Comment operations
    int addComment(int post_id, int user_id, const std::string& text);
    std::vector<Comment> getComments(int post_id);
    
    bool isOpen() { return db != nullptr; }
};

#endif
