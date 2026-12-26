#include "validation.h"

#include <algorithm>
#include <charconv>
#include <cctype>

namespace validation {

std::string trim(const std::string& s) {
    auto is_space = [](unsigned char c) { return std::isspace(c) != 0; };
    auto begin = std::find_if_not(s.begin(), s.end(), is_space);
    auto end = std::find_if_not(s.rbegin(), s.rend(), is_space).base();
    return begin < end ? std::string(begin, end) : std::string();
}

std::size_t codepointCount(const std::string& s) {
    // Count every byte that is not a UTF-8 continuation byte (10xxxxxx).
    return static_cast<std::size_t>(std::count_if(s.begin(), s.end(), [](char c) {
        return (static_cast<unsigned char>(c) & 0xC0) != 0x80;
    }));
}

std::optional<std::string> checkUsername(const std::string& username) {
    if (username.size() < kUsernameMin || username.size() > kUsernameMax) {
        return "username must be " + std::to_string(kUsernameMin) + "-" + std::to_string(kUsernameMax) +
               " characters";
    }
    bool allowed = std::all_of(username.begin(), username.end(), [](unsigned char c) {
        return std::isalnum(c) != 0 || c == '_';
    });
    if (!allowed) return "username may contain only letters, digits and underscores";
    return std::nullopt;
}

std::optional<std::string> checkText(const std::string& text, const std::string& field, std::size_t max_chars) {
    if (text.empty()) return field + " must not be empty";
    if (codepointCount(text) > max_chars) {
        return field + " must be at most " + std::to_string(max_chars) + " characters";
    }
    return std::nullopt;
}

std::optional<int> parsePositiveInt(const std::string& raw) {
    int value = 0;
    const char* begin = raw.data();
    const char* end = raw.data() + raw.size();
    if (raw.empty() || raw[0] == '-' || raw[0] == '+') return std::nullopt;
    auto [ptr, ec] = std::from_chars(begin, end, value);
    if (ec != std::errc() || ptr != end || value <= 0) return std::nullopt;
    return value;
}

std::optional<int> parseFeedLimit(const char* raw) {
    if (raw == nullptr) return kFeedDefaultLimit;
    std::string s(raw);
    if (s.empty()) return kFeedDefaultLimit;

    int value = 0;
    auto [ptr, ec] = std::from_chars(s.data(), s.data() + s.size(), value);
    if (ec == std::errc::result_out_of_range) return s[0] == '-' ? 1 : kFeedMaxLimit;  // clamp huge values
    if (ec != std::errc() || ptr != s.data() + s.size()) return std::nullopt;
    return std::clamp(value, 1, kFeedMaxLimit);
}

}  // namespace validation
