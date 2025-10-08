#include "dbe/schema.hpp"
#include <sstream>
namespace dbe {
Column make_column(std::string_view name, ColumnType type, std::uint32_t max_size, bool pk) {
    if (name.empty()) throw ParseError("column name cannot be empty");
    if (name.size() >= NAME_SIZE) throw ParseError("column name too long: " + std::string(name));
    Column c{};
    copy_name(c.name, name);
    c.type = type;
    c.max_size = (type == ColumnType::Int) ? 8u : max_size;
    c.is_pk = pk ? 1u : 0u;
    if (type == ColumnType::Text && (max_size == 0 || max_size > 1000)) throw ParseError("TEXT size must be between 1 and 1000");
    return c;
}
TableSchema make_schema(std::string_view table_name_sv, const std::vector<Column>& columns, std::uint32_t root_page) {
    if (table_name_sv.empty()) throw ParseError("table name cannot be empty");
    if (table_name_sv.size() >= NAME_SIZE) throw ParseError("table name too long: " + std::string(table_name_sv));
    if (columns.empty()) throw ParseError("table must have at least one column");
    if (columns.size() > MAX_COLUMNS) throw ParseError("too many columns; maximum is " + std::to_string(MAX_COLUMNS));
    TableSchema s{};
    copy_name(s.name, table_name_sv);
    s.num_cols = static_cast<std::uint32_t>(columns.size());
    s.pk_index = -1;
    s.root_page = root_page;
    for (std::size_t i = 0; i < columns.size(); ++i) {
        s.cols[i] = columns[i];
        if (columns[i].is_pk) {
            if (s.pk_index != -1) throw ParseError("table may have only one PRIMARY KEY");
            s.pk_index = static_cast<std::int32_t>(i);
            if (columns[i].type != ColumnType::Int) throw ParseError("PRIMARY KEY must be INT in v2");
        }
        for (std::size_t j = 0; j < i; ++j) {
            if (name_equals(s.cols[j].name, name_to_string(columns[i].name))) throw ParseError("duplicate column name: " + name_to_string(columns[i].name));
        }
    }
    s.row_size = compute_row_size(s);
    validate_schema(s);
    return s;
}
std::uint32_t compute_row_size(const TableSchema& schema) {
    std::uint32_t total = 0;
    for (std::uint32_t i = 0; i < schema.num_cols; ++i) {
        const Column& c = schema.cols[i];
        if (c.type == ColumnType::Int) total += 8;
        else total += 4 + c.max_size;
    }
    return total;
}
std::uint32_t column_offset(const TableSchema& schema, std::uint32_t col_index) {
    if (col_index >= schema.num_cols) throw RuntimeError("column index out of range");
    std::uint32_t off = 0;
    for (std::uint32_t i = 0; i < col_index; ++i) off += (schema.cols[i].type == ColumnType::Int) ? 8u : 4u + schema.cols[i].max_size;
    return off;
}
std::optional<std::uint32_t> find_column_index(const TableSchema& schema, std::string_view name) {
    for (std::uint32_t i = 0; i < schema.num_cols; ++i) if (name_equals(schema.cols[i].name, name)) return i;
    return std::nullopt;
}
const Column& get_column(const TableSchema& schema, std::uint32_t index) {
    if (index >= schema.num_cols) throw RuntimeError("column index out of range");
    return schema.cols[index];
}
std::string table_name(const TableSchema& schema) { return name_to_string(schema.name); }
std::string column_name(const Column& c) { return name_to_string(c.name); }
bool is_pk_column(const TableSchema& schema, std::uint32_t index) { return schema.pk_index == static_cast<std::int32_t>(index); }
std::string schema_columns_string(const TableSchema& schema) {
    std::ostringstream os;
    for (std::uint32_t i = 0; i < schema.num_cols; ++i) {
        if (i) os << ", ";
        const Column& c = schema.cols[i];
        os << column_name(c) << ' ' << column_type_name(c.type);
        if (c.type == ColumnType::Text) os << '(' << c.max_size << ')';
        if (c.is_pk) os << " PRIMARY KEY";
    }
    return os.str();
}
std::string schema_to_string(const TableSchema& schema) {
    std::ostringstream os;
    os << "CREATE TABLE " << table_name(schema) << " (" << schema_columns_string(schema) << ");";
    return os.str();
}
void validate_schema(const TableSchema& schema) {
    if (schema.num_cols == 0 || schema.num_cols > MAX_COLUMNS) throw RuntimeError("invalid column count in schema " + table_name(schema));
    if (schema.pk_index < 0 || schema.pk_index >= static_cast<std::int32_t>(schema.num_cols)) throw RuntimeError("schema " + table_name(schema) + " has no valid primary key");
    if (schema.row_size != compute_row_size(schema)) throw RuntimeError("schema row_size mismatch for " + table_name(schema));
    if (schema.row_size == 0 || schema.row_size > PAGE_SIZE - 14) throw RuntimeError("row too large for one B+ tree page");
}
std::uint32_t pk_key_from_values(const TableSchema& schema, const std::vector<Value>& values) {
    if (schema.pk_index < 0 || static_cast<std::size_t>(schema.pk_index) >= values.size()) throw RuntimeError("missing primary key value");
    std::int64_t key64 = value_as_int(values[static_cast<std::size_t>(schema.pk_index)], "primary key");
    std::uint32_t key = checked_u32_key(key64);
    if (key == INVALID_PAGE_NUM) throw RuntimeError("primary key out of range");
    return key;
}
std::uint32_t pk_key_from_row_values(const TableSchema& schema, const std::vector<Value>& values) { return pk_key_from_values(schema, values); }
}
