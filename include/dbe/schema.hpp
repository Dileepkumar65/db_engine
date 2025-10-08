#pragma once
#include "dbe/common.hpp"
#include "dbe/value.hpp"
#include <array>
#include <optional>
namespace dbe {
struct Column {
    std::array<char, NAME_SIZE> name{};
    ColumnType type{ColumnType::Int};
    std::uint32_t max_size{8};
    std::uint8_t is_pk{0};
    std::array<std::uint8_t,3> reserved{};
};
struct TableSchema {
    std::array<char, NAME_SIZE> name{};
    std::uint32_t num_cols{0};
    std::array<Column, MAX_COLUMNS> cols{};
    std::int32_t pk_index{-1};
    std::uint32_t row_size{0};
    std::uint32_t root_page{0};
};
static_assert(std::is_trivially_copyable<Column>::value, "Column must remain POD for catalog persistence");
static_assert(std::is_trivially_copyable<TableSchema>::value, "TableSchema must remain POD for catalog persistence");
Column make_column(std::string_view name, ColumnType type, std::uint32_t max_size, bool pk);
TableSchema make_schema(std::string_view table_name, const std::vector<Column>& columns, std::uint32_t root_page);
std::uint32_t compute_row_size(const TableSchema& schema);
std::uint32_t column_offset(const TableSchema& schema, std::uint32_t col_index);
std::optional<std::uint32_t> find_column_index(const TableSchema& schema, std::string_view name);
const Column& get_column(const TableSchema& schema, std::uint32_t index);
std::string schema_to_string(const TableSchema& schema);
std::string schema_columns_string(const TableSchema& schema);
void validate_schema(const TableSchema& schema);
std::string table_name(const TableSchema& schema);
std::string column_name(const Column& c);
bool is_pk_column(const TableSchema& schema, std::uint32_t index);
std::uint32_t pk_key_from_values(const TableSchema& schema, const std::vector<Value>& values);
std::uint32_t pk_key_from_row_values(const TableSchema& schema, const std::vector<Value>& values);
}
