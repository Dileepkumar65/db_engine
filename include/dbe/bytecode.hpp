#pragma once
#include "dbe/expr.hpp"
#include <memory>
namespace dbe {
enum class Opcode {
    Open, Rewind, Next, FindKey, Filter, Result,
    Collect, AggCount, AggMin, AggMax, AggSum, AggEmit, SortEmit,
    Insert, Update, Delete, Close, Halt
};
enum class AggKind { Count, Min, Max, Sum, Avg };
struct Instruction {
    Opcode op{Opcode::Halt};
    std::int64_t p1{0};
    std::int64_t p2{0};
    std::int64_t p3{0};
};
struct AggSpec {
    AggKind kind{AggKind::Count};
    std::int32_t col{-1};
};
struct AssignSpec {
    std::uint32_t col{0};
    Value value{};
};
enum class StatementKind { Create, Drop, Insert, Select, Update, Delete, Explain, Noop };
struct Program {
    std::vector<Instruction> code{};
    std::unique_ptr<ExprNode> predicate{};
    std::vector<std::uint32_t> select_cols{};
    bool select_all{false};
    std::vector<AggSpec> aggs{};
    std::int32_t order_by_col{-1};
    bool order_desc{false};
    std::int64_t limit{-1};
    std::vector<Value> insert_values{};
    std::vector<AssignSpec> assigns{};
    std::uint32_t table_index{0};
    TableSchema* schema{nullptr};
    StatementKind kind{StatementKind::Noop};
    bool explain{false};
    TableSchema create_schema{};
    std::string drop_name{};
    void emit(Opcode op, std::int64_t p1 = 0, std::int64_t p2 = 0, std::int64_t p3 = 0);
};
std::string opcode_name(Opcode op);
std::string agg_kind_name(AggKind k);
std::string instruction_to_string(const Instruction& inst, std::size_t pc);
std::string program_to_string(const Program& program);
}
