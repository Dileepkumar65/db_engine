#pragma once
#include "dbe/schema.hpp"
#include <vector>
namespace dbe {
using RowBytes = std::vector<std::uint8_t>;
RowBytes encode_row(const TableSchema& schema, const std::vector<Value>& values);
std::vector<Value> decode_row(const TableSchema& schema, const void* data);
std::vector<Value> decode_row_bytes(const TableSchema& schema, const RowBytes& bytes);
Value decode_column(const TableSchema& schema, const void* data, std::uint32_t col_index);
void encode_value_into(const Column& col, const Value& value, std::uint8_t* dest);
Value decode_value_from(const Column& col, const std::uint8_t* src);
std::string row_to_string(const std::vector<Value>& values);
std::string row_to_string_projected(const std::vector<Value>& values, const std::vector<std::uint32_t>& cols);
std::vector<Value> apply_assignments(const TableSchema& schema, const std::vector<Value>& old_values, const std::vector<std::pair<std::uint32_t, Value>>& assigns);
void validate_values_for_schema(const TableSchema& schema, const std::vector<Value>& values);
}
