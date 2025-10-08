#include "dbe/row.hpp"
#include <cstring>
#include <sstream>
namespace dbe {
static void put_i64(std::uint8_t* dest, std::int64_t v) { std::memcpy(dest, &v, sizeof(v)); }
static std::int64_t get_i64(const std::uint8_t* src) { std::int64_t v; std::memcpy(&v, src, sizeof(v)); return v; }
static void put_u32(std::uint8_t* dest, std::uint32_t v) { std::memcpy(dest, &v, sizeof(v)); }
static std::uint32_t get_u32(const std::uint8_t* src) { std::uint32_t v; std::memcpy(&v, src, sizeof(v)); return v; }
void validate_values_for_schema(const TableSchema& schema, const std::vector<Value>& values) {
    if (values.size() != schema.num_cols) throw RuntimeError("wrong number of values for table " + table_name(schema));
    for (std::uint32_t i = 0; i < schema.num_cols; ++i) value_cast_for_column(values[i], schema.cols[i].type, schema.cols[i].max_size, column_name(schema.cols[i]));
}
void encode_value_into(const Column& col, const Value& value, std::uint8_t* dest) {
    Value checked = value_cast_for_column(value, col.type, col.max_size, column_name(col));
    if (col.type == ColumnType::Int) {
        put_i64(dest, std::get<std::int64_t>(checked));
    } else {
        const std::string& s = std::get<std::string>(checked);
        put_u32(dest, static_cast<std::uint32_t>(s.size()));
        std::memset(dest + 4, 0, col.max_size);
        if (!s.empty()) std::memcpy(dest + 4, s.data(), s.size());
    }
}
Value decode_value_from(const Column& col, const std::uint8_t* src) {
    if (col.type == ColumnType::Int) return Value{get_i64(src)};
    std::uint32_t len = get_u32(src);
    if (len > col.max_size) throw RuntimeError("corrupt row: text length exceeds column max");
    return Value{std::string(reinterpret_cast<const char*>(src + 4), len)};
}
RowBytes encode_row(const TableSchema& schema, const std::vector<Value>& values) {
    validate_values_for_schema(schema, values);
    RowBytes bytes(schema.row_size, 0);
    for (std::uint32_t i = 0; i < schema.num_cols; ++i) {
        std::uint32_t off = column_offset(schema, i);
        encode_value_into(schema.cols[i], values[i], bytes.data() + off);
    }
    return bytes;
}
std::vector<Value> decode_row(const TableSchema& schema, const void* data) {
    const auto* src = static_cast<const std::uint8_t*>(data);
    std::vector<Value> values;
    values.reserve(schema.num_cols);
    for (std::uint32_t i = 0; i < schema.num_cols; ++i) values.push_back(decode_value_from(schema.cols[i], src + column_offset(schema, i)));
    return values;
}
std::vector<Value> decode_row_bytes(const TableSchema& schema, const RowBytes& bytes) {
    if (bytes.size() != schema.row_size) throw RuntimeError("row byte size mismatch");
    return decode_row(schema, bytes.data());
}
Value decode_column(const TableSchema& schema, const void* data, std::uint32_t col_index) {
    return decode_value_from(get_column(schema, col_index), static_cast<const std::uint8_t*>(data) + column_offset(schema, col_index));
}
std::string row_to_string(const std::vector<Value>& values) {
    std::ostringstream os;
    os << '(';
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i) os << ", ";
        os << value_to_string(values[i]);
    }
    os << ')';
    return os.str();
}
std::string row_to_string_projected(const std::vector<Value>& values, const std::vector<std::uint32_t>& cols) {
    std::ostringstream os;
    os << '(';
    for (std::size_t i = 0; i < cols.size(); ++i) {
        if (i) os << ", ";
        if (cols[i] >= values.size()) throw RuntimeError("projection column out of range");
        os << value_to_string(values[cols[i]]);
    }
    os << ')';
    return os.str();
}
std::vector<Value> apply_assignments(const TableSchema& schema, const std::vector<Value>& old_values, const std::vector<std::pair<std::uint32_t, Value>>& assigns) {
    auto out = old_values;
    for (const auto& p : assigns) {
        if (p.first >= schema.num_cols) throw RuntimeError("assignment column out of range");
        if (is_pk_column(schema, p.first)) throw RuntimeError("cannot update primary key column");
        out[p.first] = value_cast_for_column(p.second, schema.cols[p.first].type, schema.cols[p.first].max_size, column_name(schema.cols[p.first]));
    }
    return out;
}
}
namespace dbe {
std::size_t encoded_row_capacity_for_schema(const TableSchema& schema) {
    return schema.row_size;
}
}
