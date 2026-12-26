#ifndef MODELS_H
#define MODELS_H

#include <algorithm>
#include <cmath>
#include <ctime>
#include <string>

/// Current Unix time in seconds. Take it once per request and pass it down,
/// so every score in that request is computed against the same instant.
inline long long unixNow() { return static_cast<long long>(std::time(nullptr)); }

/// A registered user.
struct User {
    int id = 0;
    std::string username;
    long long created_at = 0;  ///< Unix seconds
};

/// A feed post with denormalized engagement counts.
struct Post {
    int id = 0;
    int user_id = 0;
    std::string content;
    long long created_at = 0;  ///< Unix seconds
    int likes_count = 0;
    int comments_count = 0;
    std::string username;  ///< Author's username (joined for display)

    /// Feed ranking score at time `now` (Unix seconds): engagement decayed by
    /// the square root of age in hours.
    ///   score = (2 * likes + 3 * comments) / (1 + sqrt(age_hours))
    /// Age is clamped at 0 so a timestamp slightly in the future (clock skew)
    /// cannot produce NaN. Pure: same inputs, same score.
    double getScore(long long now) const {
        long long age_seconds = std::max(0LL, now - created_at);
        double age_factor = 1.0 + std::sqrt(static_cast<double>(age_seconds) / 3600.0);

        double engagement = (likes_count * 2.0) + (comments_count * 3.0);
        return engagement / age_factor;
    }
};

/// A comment on a post.
struct Comment {
    int id = 0;
    int post_id = 0;
    int user_id = 0;
    std::string text;
    long long created_at = 0;  ///< Unix seconds
    std::string username;      ///< Commenter's username (joined for display)
};

#endif
