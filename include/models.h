#ifndef MODELS_H
#define MODELS_H

#include <string>
#include <vector>
#include <ctime>
#include <cmath>

struct User {
    int id;
    std::string username;
    long long created_at;
};

struct Post {
    int id;
    int user_id;
    std::string content;
    long long created_at;
    int likes_count;
    int comments_count;
    std::string username;  // For display purposes
    
    // Calculate feed score using heap logic
    double getScore() const {
        long long now = std::time(nullptr);
        long long age_seconds = now - created_at;
        double age_factor = 1.0 + std::sqrt(age_seconds / 3600.0);  // Hours in seconds
        
        double engagement = (likes_count * 2.0) + (comments_count * 3.0);
        return engagement / age_factor;
    }
    
    // For max heap comparison
    bool operator<(const Post& other) const {
        return getScore() < other.getScore();
    }
};

struct Like {
    int id;
    int post_id;
    int user_id;
    long long created_at;
};

struct Comment {
    int id;
    int post_id;
    int user_id;
    std::string text;
    long long created_at;
    std::string username;  // For display
};

#endif
