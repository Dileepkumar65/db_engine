#include "dbe/value.hpp"
#include <sstream>
#include <iomanip>
namespace dbe {
std::string column_type_name(ColumnType t) {
    switch (t) {
        case ColumnType::Int: return "INT";
        case ColumnType::Text: return "TEXT";
    }
    return "UNKNOWN";
}
ColumnType column_type_from_name(std::string_view s) {
    std::string l = lower_copy(s);
    if (l == "int") return ColumnType::Int;
    if (l == "text") return ColumnType::Text;
    throw ParseError("unknown column type: " + std::string(s));
}
bool value_is_null(const Value& v) { return std::holds_alternative<std::monostate>(v); }
bool value_is_int(const Value& v) { return std::holds_alternative<std::int64_t>(v); }
bool value_is_text(const Value& v) { return std::holds_alternative<std::string>(v); }
std::int64_t value_as_int(const Value& v, std::string_view context) {
    if (!value_is_int(v)) throw TypeError(std::string(context) + " must be INT");
    return std::get<std::int64_t>(v);
}
const std::string& value_as_text(const Value& v, std::string_view context) {
    if (!value_is_text(v)) throw TypeError(std::string(context) + " must be TEXT");
    return std::get<std::string>(v);
}
std::string value_to_string(const Value& v) {
    return std::visit([](const auto& x) -> std::string {
        using T = std::decay_t<decltype(x)>;
        if constexpr (std::is_same_v<T, std::monostate>) return "NULL";
        else if constexpr (std::is_same_v<T, std::int64_t>) return std::to_string(x);
        else return x;
    }, v);
}
std::string value_debug(const Value& v) {
    if (value_is_null(v)) return "NULL";
    if (value_is_int(v)) return "INT(" + std::to_string(std::get<std::int64_t>(v)) + ")";
    std::ostringstream os;
    os << "TEXT(\"";
    for (char c : std::get<std::string>(v)) {
        if (c == '\\' || c == '"') os << '\\' << c;
        else if (c == '\n') os << "\\n";
        else os << c;
    }
    os << "\")";
    return os.str();
}
int value_compare(const Value& a, const Value& b) {
    if (a.index() != b.index()) throw TypeError("cannot compare values of different types: " + value_debug(a) + " vs " + value_debug(b));
    if (value_is_null(a)) return 0;
    if (value_is_int(a)) {
        auto av = std::get<std::int64_t>(a);
        auto bv = std::get<std::int64_t>(b);
        if (av < bv) return -1;
        if (av > bv) return 1;
        return 0;
    }
    const auto& as = std::get<std::string>(a);
    const auto& bs = std::get<std::string>(b);
    if (as < bs) return -1;
    if (as > bs) return 1;
    return 0;
}
bool value_equal(const Value& a, const Value& b) { return value_compare(a, b) == 0; }
bool value_less(const Value& a, const Value& b) { return value_compare(a, b) < 0; }
Value value_cast_for_column(const Value& v, ColumnType t, std::uint32_t max_size, std::string_view column_name) {
    if (t == ColumnType::Int) {
        if (!value_is_int(v)) throw TypeError("column " + std::string(column_name) + " expects INT");
        return v;
    }
    if (!value_is_text(v)) throw TypeError("column " + std::string(column_name) + " expects TEXT");
    const auto& s = std::get<std::string>(v);
    if (s.size() > max_size) throw RuntimeError("string too long for column " + std::string(column_name));
    return v;
}
Value make_int(std::int64_t v) { return Value{v}; }
Value make_text(std::string s) { return Value{std::move(s)}; }
std::ostream& operator<<(std::ostream& os, const Value& v) { os << value_to_string(v); return os; }
}
