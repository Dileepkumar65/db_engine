#pragma once
#include "dbe/bytecode.hpp"
#include "dbe/btree.hpp"
#include "dbe/catalog.hpp"
#include <ostream>
namespace dbe {
class Database;
class VM {
public:
    VM(Database& db, std::ostream& out);
    void run(Program& program);
private:
    Database& db_;
    std::ostream& out_;
    struct AggState;
    Cursor cursor_{};
    bool cursor_open_{false};
    std::vector<RowBytes> collected_{};
    std::vector<Value> current_values(const TableSchema& schema);
    RowBytes current_bytes(const TableSchema& schema);
    bool position_at_key(const TableSchema& schema, std::uint32_t key);
    void emit_result(const Program& program, const std::vector<Value>& values);
    void collect_current(const TableSchema& schema);
    void sort_emit(const Program& program);
    void aggregate_emit(const Program& program, const std::vector<AggState>& states, std::uint64_t count);
    void execute_insert(Program& program);
    void execute_update(Program& program, bool fast_path, std::uint32_t key);
    void execute_delete(Program& program, bool fast_path, std::uint32_t key);
    void handle_opcode(Program& program, std::size_t& pc, std::vector<AggState>& aggs, std::uint64_t& row_count);
};
}
