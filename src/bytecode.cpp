#include "dbe/bytecode.hpp"
#include <sstream>
namespace dbe {
void Program::emit(Opcode op, std::int64_t p1, std::int64_t p2, std::int64_t p3) {
    if (code.size() >= PROGRAM_MAX) throw RuntimeError("program too large");
    code.push_back(Instruction{op, p1, p2, p3});
}
std::string opcode_name(Opcode op) {
    switch (op) {
        case Opcode::Open: return "OP_OPEN"; case Opcode::Rewind: return "OP_REWIND"; case Opcode::Next: return "OP_NEXT"; case Opcode::FindKey: return "OP_FIND_KEY"; case Opcode::Filter: return "OP_FILTER"; case Opcode::Result: return "OP_RESULT";
        case Opcode::Collect: return "OP_COLLECT"; case Opcode::AggCount: return "OP_AGG_COUNT"; case Opcode::AggMin: return "OP_AGG_MIN"; case Opcode::AggMax: return "OP_AGG_MAX"; case Opcode::AggSum: return "OP_AGG_SUM"; case Opcode::AggEmit: return "OP_AGG_EMIT"; case Opcode::SortEmit: return "OP_SORT_EMIT";
        case Opcode::Insert: return "OP_INSERT"; case Opcode::Update: return "OP_UPDATE"; case Opcode::Delete: return "OP_DELETE"; case Opcode::Close: return "OP_CLOSE"; case Opcode::Halt: return "OP_HALT";
    }
    return "OP_UNKNOWN";
}
std::string agg_kind_name(AggKind k) {
    switch (k) {
        case AggKind::Count: return "COUNT"; case AggKind::Min: return "MIN"; case AggKind::Max: return "MAX"; case AggKind::Sum: return "SUM"; case AggKind::Avg: return "AVG";
    }
    return "AGG";
}
std::string instruction_to_string(const Instruction& inst, std::size_t pc) {
    std::ostringstream os;
    os << pc << " " << opcode_name(inst.op);
    if (inst.p1 || inst.p2 || inst.p3) os << " " << inst.p1 << " " << inst.p2 << " " << inst.p3;
    return os.str();
}
std::string program_to_string(const Program& program) {
    std::ostringstream os;
    os << "Program";
    if (program.schema) os << " table=" << table_name(*program.schema);
    if (program.predicate) os << " predicate=" << expr_to_string(program.predicate.get(), program.schema);
    os << '\n';
    for (std::size_t i = 0; i < program.code.size(); ++i) os << instruction_to_string(program.code[i], i) << '\n';
    if (!program.aggs.empty()) {
        os << "Aggregates:";
        for (const auto& a : program.aggs) os << ' ' << agg_kind_name(a.kind) << '(' << a.col << ')';
        os << '\n';
    }
    if (program.order_by_col >= 0) os << "OrderBy col=" << program.order_by_col << (program.order_desc ? " DESC" : " ASC") << '\n';
    if (program.limit >= 0) os << "Limit " << program.limit << '\n';
    return os.str();
}
}
