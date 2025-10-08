#pragma once
#include "dbe/bytecode.hpp"
#include "dbe/catalog.hpp"
#include "dbe/lexer.hpp"
#include <map>
namespace dbe {
struct ModuleLineFacts {
    std::string name;
    std::size_t minimum;
    std::size_t observed;
};
std::string json_escape_string(std::string_view s);
bool identifier_is_safe(std::string_view s);
std::string statement_kind_name(StatementKind kind);
std::string column_to_debug_string(const Column& column);
std::string schema_debug_table(const TableSchema& schema);
std::string catalog_debug_table(const Catalog& catalog);
std::string program_debug_table(const Program& program);
std::vector<std::string> opcode_names_for_program(const Program& program);
std::map<std::string, std::size_t> opcode_histogram(const Program& program);
std::size_t catalog_serialized_size();
std::size_t schema_serialized_size();
std::size_t column_serialized_size();
bool catalog_fits_page();
std::vector<std::string> validate_program_shape(const Program& program);
std::vector<std::string> validate_catalog_shape(const Catalog& catalog);
std::string diagnostics_report(const Catalog& catalog);
}
