#include "dbe/vm.hpp"
#include "dbe/db.hpp"
#include <algorithm>
#include <sstream>
namespace dbe {
struct VM::AggState {
    bool seen{false};
    Value value{};
    std::int64_t sum{0};
    std::uint64_t count{0};
};
VM::VM(Database& db, std::ostream& out) : db_(db), out_(out) {}
std::vector<Value> VM::current_values(const TableSchema& schema) { return decode_row_bytes(schema, current_bytes(schema)); }
RowBytes VM::current_bytes(const TableSchema&) {
    if (!cursor_open_ || cursor_.end()) throw RuntimeError("cursor is not positioned on a row");
    return cursor_.value();
}
bool VM::position_at_key(const TableSchema& schema, std::uint32_t key) {
    cursor_ = db_.btree().find(schema, key);
    cursor_open_ = true;
    if (cursor_.end()) return false;
    RowBytes rb;
    return db_.btree().get(schema, key, rb);
}
void VM::emit_result(const Program& program, const std::vector<Value>& values) {
    if (program.select_all) out_ << row_to_string(values) << '\n';
    else out_ << row_to_string_projected(values, program.select_cols) << '\n';
}
void VM::collect_current(const TableSchema& schema) { collected_.push_back(current_bytes(schema)); }
void VM::sort_emit(const Program& program) {
    const TableSchema& schema = *program.schema;
    std::vector<std::vector<Value>> rows;
    rows.reserve(collected_.size());
    for (const auto& rb : collected_) rows.push_back(decode_row_bytes(schema, rb));
    if (program.order_by_col >= 0) {
        std::sort(rows.begin(), rows.end(), [&](const auto& a, const auto& b) {
            int cmp = value_compare(a[static_cast<std::size_t>(program.order_by_col)], b[static_cast<std::size_t>(program.order_by_col)]);
            return program.order_desc ? cmp > 0 : cmp < 0;
        });
    }
    std::size_t limit = rows.size();
    if (program.limit >= 0 && static_cast<std::uint64_t>(program.limit) < limit) limit = static_cast<std::size_t>(program.limit);
    for (std::size_t i = 0; i < limit; ++i) emit_result(program, rows[i]);
    collected_.clear();
}
void VM::aggregate_emit(const Program& program, const std::vector<AggState>& states, std::uint64_t total_rows) {
    std::vector<Value> outs;
    for (std::size_t i = 0; i < program.aggs.size(); ++i) {
        const auto& spec = program.aggs[i];
        const auto& st = states[i];
        switch (spec.kind) {
            case AggKind::Count: outs.push_back(Value{static_cast<std::int64_t>(total_rows)}); break;
            case AggKind::Min: outs.push_back(st.seen ? st.value : Value{std::int64_t{0}}); break;
            case AggKind::Max: outs.push_back(st.seen ? st.value : Value{std::int64_t{0}}); break;
            case AggKind::Sum: outs.push_back(Value{st.sum}); break;
            case AggKind::Avg: outs.push_back(Value{st.count ? st.sum / static_cast<std::int64_t>(st.count) : 0}); break;
        }
    }
    out_ << row_to_string(outs) << '\n';
}
void VM::execute_insert(Program& program) {
    TableSchema& schema = *program.schema;
    RowBytes rb = encode_row(schema, program.insert_values);
    std::uint32_t key = pk_key_from_values(schema, program.insert_values);
    db_.btree().insert(schema, key, rb);
    out_ << "Executed.\n";
}
void VM::execute_update(Program& program, bool fast_path, std::uint32_t key) {
    TableSchema& schema = *program.schema;
    std::vector<std::pair<std::uint32_t, Value>> assigns;
    for (const auto& a : program.assigns) assigns.push_back({a.col, a.value});
    std::uint64_t count = 0;
    if (fast_path) {
        RowBytes rb;
        if (db_.btree().get(schema, key, rb)) {
            auto vals = decode_row_bytes(schema, rb);
            if (expr_eval(program.predicate.get(), vals)) {
                auto nv = apply_assignments(schema, vals, assigns);
                db_.btree().update(schema, key, encode_row(schema, nv));
                ++count;
            }
        }
    } else {
        std::vector<std::uint32_t> keys;
        db_.btree().for_each(schema, [&](std::uint32_t k, const RowBytes& rb){ auto vals = decode_row_bytes(schema, rb); if (expr_eval(program.predicate.get(), vals)) keys.push_back(k); });
        for (auto k : keys) {
            RowBytes rb;
            if (db_.btree().get(schema, k, rb)) {
                auto vals = decode_row_bytes(schema, rb);
                auto nv = apply_assignments(schema, vals, assigns);
                db_.btree().update(schema, k, encode_row(schema, nv));
                ++count;
            }
        }
    }
    out_ << "Updated " << count << " rows.\n";
}
void VM::execute_delete(Program& program, bool fast_path, std::uint32_t key) {
    TableSchema& schema = *program.schema;
    std::uint64_t count = 0;
    if (fast_path) {
        RowBytes rb;
        if (db_.btree().get(schema, key, rb) && expr_eval(program.predicate.get(), decode_row_bytes(schema, rb))) { if (db_.btree().erase(schema, key)) ++count; }
    } else {
        std::vector<std::uint32_t> keys;
        db_.btree().for_each(schema, [&](std::uint32_t k, const RowBytes& rb){ auto vals = decode_row_bytes(schema, rb); if (expr_eval(program.predicate.get(), vals)) keys.push_back(k); });
        for (auto k : keys) if (db_.btree().erase(schema, k)) ++count;
    }
    out_ << "Deleted " << count << " rows.\n";
}
void VM::handle_opcode(Program& program, std::size_t& pc, std::vector<AggState>& aggs, std::uint64_t& row_count) {
    const Instruction& inst = program.code[pc];
    TableSchema& schema = *program.schema;
    switch (inst.op) {
        case Opcode::Open:
            cursor_open_ = false;
            ++pc;
            break;
        case Opcode::Rewind:
            cursor_ = db_.btree().start(schema);
            cursor_open_ = true;
            if (cursor_.end()) pc = static_cast<std::size_t>(inst.p1);
            else ++pc;
            break;
        case Opcode::Next:
            cursor_.advance();
            if (!cursor_.end()) pc = static_cast<std::size_t>(inst.p1);
            else ++pc;
            break;
        case Opcode::FindKey:
            if (!position_at_key(schema, static_cast<std::uint32_t>(inst.p1))) pc = static_cast<std::size_t>(inst.p2);
            else ++pc;
            break;
        case Opcode::Filter: {
            auto vals = current_values(schema);
            if (!expr_eval(program.predicate.get(), vals)) pc = static_cast<std::size_t>(inst.p1);
            else ++pc;
            break;
        }
        case Opcode::Result:
            emit_result(program, current_values(schema));
            ++pc;
            break;
        case Opcode::Collect:
            collect_current(schema);
            ++pc;
            break;
        case Opcode::AggCount:
            row_count++;
            ++pc;
            break;
        case Opcode::AggMin: {
            std::size_t i = static_cast<std::size_t>(inst.p1);
            auto vals = current_values(schema);
            Value v = vals[static_cast<std::size_t>(program.aggs[i].col)];
            if (!aggs[i].seen || value_compare(v, aggs[i].value) < 0) { aggs[i].value = v; aggs[i].seen = true; }
            ++pc;
            break;
        }
        case Opcode::AggMax: {
            std::size_t i = static_cast<std::size_t>(inst.p1);
            auto vals = current_values(schema);
            Value v = vals[static_cast<std::size_t>(program.aggs[i].col)];
            if (!aggs[i].seen || value_compare(v, aggs[i].value) > 0) { aggs[i].value = v; aggs[i].seen = true; }
            ++pc;
            break;
        }
        case Opcode::AggSum: {
            std::size_t i = static_cast<std::size_t>(inst.p1);
            auto vals = current_values(schema);
            const auto& spec = program.aggs[i];
            if (spec.col < 0) throw RuntimeError("SUM/AVG needs a column");
            if (schema.cols[static_cast<std::size_t>(spec.col)].type != ColumnType::Int) throw RuntimeError(agg_kind_name(spec.kind) + " requires INT column");
            aggs[i].sum += value_as_int(vals[static_cast<std::size_t>(spec.col)]);
            aggs[i].count += 1;
            aggs[i].seen = true;
            if (spec.kind == AggKind::Sum) row_count += 0;
            ++pc;
            break;
        }
        case Opcode::AggEmit:
            aggregate_emit(program, aggs, row_count);
            ++pc;
            break;
        case Opcode::SortEmit:
            sort_emit(program);
            ++pc;
            break;
        case Opcode::Insert:
            execute_insert(program);
            ++pc;
            break;
        case Opcode::Update:
            execute_update(program, inst.p1 != 0, static_cast<std::uint32_t>(inst.p1));
            ++pc;
            break;
        case Opcode::Delete:
            execute_delete(program, inst.p1 != 0, static_cast<std::uint32_t>(inst.p1));
            ++pc;
            break;
        case Opcode::Close:
            cursor_open_ = false;
            ++pc;
            break;
        case Opcode::Halt:
            pc = program.code.size();
            break;
    }
}
void VM::run(Program& program) {
    if (!program.schema) throw RuntimeError("program has no table schema");
    std::vector<AggState> aggs(program.aggs.size());
    std::uint64_t row_count = 0;
    for (std::size_t pc = 0; pc < program.code.size();) handle_opcode(program, pc, aggs, row_count);
}
}
namespace dbe {
std::string vm_opcode_category(Opcode op) {
    switch (op) {
        case Opcode::Open:
        case Opcode::Close:
        case Opcode::Halt:
            return "lifecycle";
        case Opcode::Rewind:
        case Opcode::Next:
        case Opcode::FindKey:
            return "cursor";
        case Opcode::Filter:
            return "predicate";
        case Opcode::Result:
            return "output";
        case Opcode::Collect:
        case Opcode::SortEmit:
            return "sort";
        case Opcode::AggCount:
        case Opcode::AggMin:
        case Opcode::AggMax:
        case Opcode::AggSum:
        case Opcode::AggEmit:
            return "aggregate";
        case Opcode::Insert:
        case Opcode::Update:
        case Opcode::Delete:
            return "mutation";
    }
    return "unknown";
}
bool vm_opcode_reads_cursor(Opcode op) {
    switch (op) {
        case Opcode::Filter:
        case Opcode::Result:
        case Opcode::Collect:
        case Opcode::AggCount:
        case Opcode::AggMin:
        case Opcode::AggMax:
        case Opcode::AggSum:
            return true;
        default:
            return false;
    }
}
bool vm_opcode_moves_cursor(Opcode op) {
    switch (op) {
        case Opcode::Rewind:
        case Opcode::Next:
        case Opcode::FindKey:
            return true;
        default:
            return false;
    }
}
bool vm_opcode_writes_tree(Opcode op) {
    switch (op) {
        case Opcode::Insert:
        case Opcode::Update:
        case Opcode::Delete:
            return true;
        default:
            return false;
    }
}
std::vector<std::string> vm_program_safety_notes(const Program& program) {
    std::vector<std::string> notes;
    bool has_open = false;
    bool has_close = false;
    bool has_halt = false;
    bool reads_cursor = false;
    bool moves_cursor = false;
    bool writes_tree = false;
    for (const auto& inst : program.code) {
        if (inst.op == Opcode::Open) {
            has_open = true;
        }
        if (inst.op == Opcode::Close) {
            has_close = true;
        }
        if (inst.op == Opcode::Halt) {
            has_halt = true;
        }
        if (vm_opcode_reads_cursor(inst.op)) {
            reads_cursor = true;
        }
        if (vm_opcode_moves_cursor(inst.op)) {
            moves_cursor = true;
        }
        if (vm_opcode_writes_tree(inst.op)) {
            writes_tree = true;
        }
        if ((inst.op == Opcode::Rewind || inst.op == Opcode::Next || inst.op == Opcode::Filter) && inst.p1 > static_cast<std::int64_t>(program.code.size())) {
            notes.push_back("jump target past end at " + opcode_name(inst.op));
        }
        if (inst.op == Opcode::FindKey && inst.p2 > static_cast<std::int64_t>(program.code.size())) {
            notes.push_back("find-key miss target past end");
        }
    }
    if (!has_open && program.schema != nullptr) {
        notes.push_back("table program has no open opcode");
    }
    if (!has_close && program.schema != nullptr) {
        notes.push_back("table program has no close opcode");
    }
    if (!has_halt) {
        notes.push_back("program has no halt opcode");
    }
    if (reads_cursor && !moves_cursor) {
        notes.push_back("program reads cursor without cursor positioning opcode");
    }
    if (writes_tree && program.schema == nullptr) {
        notes.push_back("mutation program lacks schema");
    }
    return notes;
}
std::string vm_program_flow_summary(const Program& program) {
    std::ostringstream os;
    os << "flow";
    os << " instructions=";
    os << program.code.size();
    os << " categories=";
    std::vector<std::string> cats;
    for (const auto& inst : program.code) {
        std::string cat = vm_opcode_category(inst.op);
        if (std::find(cats.begin(), cats.end(), cat) == cats.end()) {
            cats.push_back(cat);
        }
    }
    for (std::size_t i = 0; i < cats.size(); ++i) {
        if (i != 0) {
            os << ',';
        }
        os << cats[i];
    }
    os << '\n';
    auto notes = vm_program_safety_notes(program);
    if (notes.empty()) {
        os << "notes=none\n";
    } else {
        for (const auto& note : notes) {
            os << "note=";
            os << note;
            os << '\n';
        }
    }
    return os.str();
}
}
namespace dbe {
std::size_t vm_count_mutating_opcodes(const Program& program) {
    std::size_t n = 0;
    for (const auto& inst : program.code) {
        if (vm_opcode_writes_tree(inst.op)) {
            ++n;
        }
    }
    return n;
}
}
