#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>
#include <limits>
namespace dbe {
constexpr std::size_t PAGE_SIZE = 4096;
constexpr std::size_t TABLE_MAX_PAGES = 10000;
constexpr std::uint32_t CATALOG_MAGIC = 0xDB02DB02u;
constexpr std::uint32_t CATALOG_VERSION = 1;
constexpr std::size_t MAX_TABLES = 4;
constexpr std::size_t MAX_COLUMNS = 8;
constexpr std::size_t NAME_SIZE = 32;
constexpr std::uint32_t INVALID_PAGE_NUM = 0xFFFFFFFFu;
constexpr std::size_t PROGRAM_MAX = 128;
constexpr std::size_t MAX_AGGS = 4;
inline std::string trim_copy(std::string_view sv) {
    std::size_t a = 0;
    while (a < sv.size() && (sv[a] == ' ' || sv[a] == '\t' || sv[a] == '\r' || sv[a] == '\n')) ++a;
    std::size_t b = sv.size();
    while (b > a && (sv[b-1] == ' ' || sv[b-1] == '\t' || sv[b-1] == '\r' || sv[b-1] == '\n')) --b;
    return std::string(sv.substr(a, b-a));
}
inline bool is_identifier_start(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}
inline bool is_identifier_continue(char c) {
    return is_identifier_start(c) || (c >= '0' && c <= '9');
}
inline char ascii_lower(char c) {
    if (c >= 'A' && c <= 'Z') return char(c - 'A' + 'a');
    return c;
}
inline std::string lower_copy(std::string_view sv) {
    std::string out;
    out.reserve(sv.size());
    for (char c : sv) out.push_back(ascii_lower(c));
    return out;
}
inline void copy_name(std::array<char, NAME_SIZE>& dst, std::string_view src) {
    dst.fill('\0');
    std::size_t n = src.size() < NAME_SIZE - 1 ? src.size() : NAME_SIZE - 1;
    for (std::size_t i = 0; i < n; ++i) dst[i] = src[i];
}
inline std::string name_to_string(const std::array<char, NAME_SIZE>& arr) {
    std::size_t n = 0;
    while (n < arr.size() && arr[n] != '\0') ++n;
    return std::string(arr.data(), n);
}
inline bool name_equals(const std::array<char, NAME_SIZE>& arr, std::string_view s) {
    return lower_copy(name_to_string(arr)) == lower_copy(s);
}
inline std::uint32_t checked_u32_key(std::int64_t v) {
    if (v < 0 || v > static_cast<std::int64_t>(std::numeric_limits<std::uint32_t>::max())) return INVALID_PAGE_NUM;
    return static_cast<std::uint32_t>(v);
}
}
