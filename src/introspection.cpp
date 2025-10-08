#include "dbe/introspection.hpp"
#include <sstream>
#include <iomanip>
namespace dbe {
std::string json_escape_string(std::string_view s) {
    std::ostringstream os;
    for (char c : s) {
        switch (c) {
            case '\\':
                os << "\\\\";
                break;
            case '"':
                os << "\\\"";
                break;
            case '\n':
                os << "\\n";
                break;
            case '\r':
                os << "\\r";
                break;
            case '\t':
                os << "\\t";
                break;
            default:
                if (static_cast<unsigned char>(c) < 32) {
                    os << "\\u";
                    os << std::hex;
                    os << std::setw(4);
                    os << std::setfill('0');
                    os << static_cast<int>(static_cast<unsigned char>(c));
                    os << std::dec;
                } else {
                    os << c;
                }
                break;
        }
    }
    return os.str();
}
bool identifier_is_safe(std::string_view s) {
    if (s.empty()) {
        return false;
    }
    if (!is_identifier_start(s.front())) {
        return false;
    }
    for (char c : s) {
        if (!is_identifier_continue(c)) {
            return false;
        }
    }
    return true;
}
std::string statement_kind_name(StatementKind kind) {
    switch (kind) {
        case StatementKind::Create:
            return "CREATE";
        case StatementKind::Drop:
            return "DROP";
        case StatementKind::Insert:
            return "INSERT";
        case StatementKind::Select:
            return "SELECT";
        case StatementKind::Update:
            return "UPDATE";
        case StatementKind::Delete:
            return "DELETE";
        case StatementKind::Explain:
            return "EXPLAIN";
        case StatementKind::Noop:
            return "NOOP";
    }
    return "UNKNOWN";
}
std::string column_to_debug_string(const Column& column) {
    std::ostringstream os;
    os << column_name(column);
    os << ':';
    os << column_type_name(column.type);
    os << ':';
    os << column.max_size;
    os << ':';
    os << (column.is_pk ? "pk" : "nonpk");
    return os.str();
}
std::string schema_debug_table(const TableSchema& schema) {
    std::ostringstream os;
    os << "schema ";
    os << table_name(schema);
    os << " root=";
    os << schema.root_page;
    os << " row_size=";
    os << schema.row_size;
    os << " pk=";
    os << schema.pk_index;
    os << '\n';
    for (std::uint32_t i = 0; i < schema.num_cols; ++i) {
        os << "  col ";
        os << i;
        os << ' ';
        os << column_to_debug_string(schema.cols[i]);
        os << " offset=";
        os << column_offset(schema, i);
        os << '\n';
    }
    return os.str();
}
std::string catalog_debug_table(const Catalog& catalog) {
    std::ostringstream os;
    os << "catalog magic=";
    os << catalog.magic;
    os << " version=";
    os << catalog.version;
    os << " tables=";
    os << catalog.num_tables;
    os << " next=";
    os << catalog.next_unused_page;
    os << '\n';
    for (std::uint32_t i = 0; i < catalog.num_tables; ++i) {
        os << schema_debug_table(catalog.tables[i]);
    }
    return os.str();
}
std::vector<std::string> opcode_names_for_program(const Program& program) {
    std::vector<std::string> names;
    names.reserve(program.code.size());
    for (const auto& inst : program.code) {
        names.push_back(opcode_name(inst.op));
    }
    return names;
}
std::map<std::string, std::size_t> opcode_histogram(const Program& program) {
    std::map<std::string, std::size_t> counts;
    for (const auto& inst : program.code) {
        counts[opcode_name(inst.op)] += 1;
    }
    return counts;
}
std::string program_debug_table(const Program& program) {
    std::ostringstream os;
    os << "program kind=";
    os << statement_kind_name(program.kind);
    os << " explain=";
    os << (program.explain ? "true" : "false");
    os << " table_index=";
    os << program.table_index;
    os << '\n';
    if (program.schema != nullptr) {
        os << "table=";
        os << table_name(*program.schema);
        os << '\n';
    }
    if (program.predicate) {
        os << "predicate=";
        os << expr_to_string(program.predicate.get(), program.schema);
        os << '\n';
    }
    for (std::size_t i = 0; i < program.code.size(); ++i) {
        os << instruction_to_string(program.code[i], i);
        os << '\n';
    }
    auto hist = opcode_histogram(program);
    for (const auto& pair : hist) {
        os << "hist ";
        os << pair.first;
        os << '=';
        os << pair.second;
        os << '\n';
    }
    return os.str();
}
std::size_t catalog_serialized_size() {
    return sizeof(Catalog);
}
std::size_t schema_serialized_size() {
    return sizeof(TableSchema);
}
std::size_t column_serialized_size() {
    return sizeof(Column);
}
bool catalog_fits_page() {
    return catalog_serialized_size() <= PAGE_SIZE;
}
static void add_problem(std::vector<std::string>& problems, std::string text) {
    problems.push_back(std::move(text));
}
std::vector<std::string> validate_program_shape(const Program& program) {
    std::vector<std::string> problems;
    if (program.code.empty() && program.kind != StatementKind::Create && program.kind != StatementKind::Drop && program.kind != StatementKind::Noop) {
        add_problem(problems, "program has no bytecode");
    }
    if (!program.code.empty() && program.code.back().op != Opcode::Halt) {
        add_problem(problems, "program does not halt explicitly");
    }
    if ((program.kind == StatementKind::Select || program.kind == StatementKind::Insert || program.kind == StatementKind::Update || program.kind == StatementKind::Delete) && program.schema == nullptr) {
        add_problem(problems, "table program has no resolved schema");
    }
    if (program.select_all && !program.select_cols.empty()) {
        add_problem(problems, "program selects all and projected columns at once");
    }
    if (!program.aggs.empty() && (!program.select_cols.empty() || program.select_all)) {
        add_problem(problems, "aggregate program mixes aggregate and row projection");
    }
    for (std::size_t i = 0; i < program.code.size(); ++i) {
        const auto& inst = program.code[i];
        if ((inst.op == Opcode::Rewind || inst.op == Opcode::FindKey || inst.op == Opcode::Filter || inst.op == Opcode::Next) && inst.p1 < 0) {
            add_problem(problems, "negative jump operand at pc " + std::to_string(i));
        }
        if (inst.op == Opcode::FindKey && inst.p2 < 0) {
            add_problem(problems, "negative miss jump at pc " + std::to_string(i));
        }
    }
    return problems;
}
std::vector<std::string> validate_catalog_shape(const Catalog& catalog) {
    std::vector<std::string> problems;
    if (catalog.magic != CATALOG_MAGIC) {
        add_problem(problems, "catalog magic mismatch");
    }
    if (catalog.version != CATALOG_VERSION) {
        add_problem(problems, "catalog version mismatch");
    }
    if (catalog.num_tables > MAX_TABLES) {
        add_problem(problems, "catalog table count exceeds maximum");
    }
    if (catalog.next_unused_page == 0) {
        add_problem(problems, "next unused page points at catalog page");
    }
    if (catalog.next_unused_page >= TABLE_MAX_PAGES) {
        add_problem(problems, "next unused page exceeds file limit");
    }
    for (std::uint32_t i = 0; i < catalog.num_tables && i < MAX_TABLES; ++i) {
        const TableSchema& schema = catalog.tables[i];
        std::string prefix = "table " + std::to_string(i) + " ";
        if (table_name(schema).empty()) {
            add_problem(problems, prefix + "has empty name");
        }
        if (!identifier_is_safe(table_name(schema))) {
            add_problem(problems, prefix + "has unsafe name");
        }
        if (schema.num_cols == 0) {
            add_problem(problems, prefix + "has no columns");
        }
        if (schema.num_cols > MAX_COLUMNS) {
            add_problem(problems, prefix + "has too many columns");
        }
        if (schema.pk_index < 0) {
            add_problem(problems, prefix + "has no primary key");
        }
        if (schema.row_size != compute_row_size(schema)) {
            add_problem(problems, prefix + "row size mismatch");
        }
        for (std::uint32_t c = 0; c < schema.num_cols && c < MAX_COLUMNS; ++c) {
            std::string cname = column_name(schema.cols[c]);
            if (cname.empty()) {
                add_problem(problems, prefix + "column " + std::to_string(c) + " has empty name");
            }
            if (!identifier_is_safe(cname)) {
                add_problem(problems, prefix + "column " + std::to_string(c) + " has unsafe name");
            }
            if (schema.cols[c].type == ColumnType::Int && schema.cols[c].max_size != 8) {
                add_problem(problems, prefix + "INT column " + cname + " has non-8 size");
            }
            if (schema.cols[c].type == ColumnType::Text && schema.cols[c].max_size == 0) {
                add_problem(problems, prefix + "TEXT column " + cname + " has zero size");
            }
        }
    }
    return problems;
}
std::string diagnostics_report(const Catalog& catalog) {
    std::ostringstream os;
    os << "diagnostics\n";
    os << "catalog_size=";
    os << catalog_serialized_size();
    os << '\n';
    os << "schema_size=";
    os << schema_serialized_size();
    os << '\n';
    os << "column_size=";
    os << column_serialized_size();
    os << '\n';
    os << "fits_page=";
    os << (catalog_fits_page() ? "true" : "false");
    os << '\n';
    auto problems = validate_catalog_shape(catalog);
    if (problems.empty()) {
        os << "catalog_ok=true\n";
    } else {
        os << "catalog_ok=false\n";
        for (const auto& p : problems) {
            os << "problem=";
            os << p;
            os << '\n';
        }
    }
    return os.str();
}
}
