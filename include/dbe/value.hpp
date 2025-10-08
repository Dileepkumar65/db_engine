#pragma once
#include "dbe/common.hpp"
#include "dbe/errors.hpp"
#include <variant>
#include <string>
#include <ostream>
namespace dbe {
enum class ColumnType : std::uint32_t { Int = 1, Text = 2 };
using Value = std::variant<std::monostate, std::int64_t, std::string>;
std::string column_type_name(ColumnType t);
ColumnType column_type_from_name(std::string_view s);
bool value_is_null(const Value& v);
bool value_is_int(const Value& v);
bool value_is_text(const Value& v);
std::int64_t value_as_int(const Value& v, std::string_view context = "value");
const std::string& value_as_text(const Value& v, std::string_view context = "value");
std::string value_to_string(const Value& v);
std::string value_debug(const Value& v);
int value_compare(const Value& a, const Value& b);
bool value_equal(const Value& a, const Value& b);
bool value_less(const Value& a, const Value& b);
Value value_cast_for_column(const Value& v, ColumnType t, std::uint32_t max_size, std::string_view column_name);
Value make_int(std::int64_t v);
Value make_text(std::string s);
std::ostream& operator<<(std::ostream& os, const Value& v);
}
