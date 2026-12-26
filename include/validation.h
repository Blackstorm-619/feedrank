#ifndef VALIDATION_H
#define VALIDATION_H

#include <cstddef>
#include <optional>
#include <string>

/// Input rules for the REST API. Pure functions, no HTTP types, so they are unit-testable.
namespace validation {

constexpr std::size_t kUsernameMin = 3;
constexpr std::size_t kUsernameMax = 32;
constexpr std::size_t kPostMax = 500;     ///< max post length in characters (code points)
constexpr std::size_t kCommentMax = 300;  ///< max comment length in characters (code points)
constexpr int kFeedDefaultLimit = 10;
constexpr int kFeedMaxLimit = 100;

/// Removes leading and trailing ASCII whitespace.
std::string trim(const std::string& s);

/// Number of Unicode code points in a UTF-8 string.
std::size_t codepointCount(const std::string& s);

/// Usernames: kUsernameMin..kUsernameMax chars of [A-Za-z0-9_].
/// @return an error message, or nullopt if valid.
std::optional<std::string> checkUsername(const std::string& username);

/// Free text (already trimmed): non-empty and at most max_chars code points.
/// @return an error message naming `field`, or nullopt if valid.
std::optional<std::string> checkText(const std::string& text, const std::string& field, std::size_t max_chars);

/// Parses a strictly positive decimal integer (no sign, no trailing junk).
std::optional<int> parsePositiveInt(const std::string& raw);

/// Feed page size: absent -> default; valid -> clamped to 1..kFeedMaxLimit.
/// @return nullopt if the value is present but not an integer.
std::optional<int> parseFeedLimit(const char* raw);

}  // namespace validation

#endif
