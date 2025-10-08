#include "dbe/db.hpp"
#include "dbe/vm.hpp"
#include <sstream>
namespace dbe {
Database::Database(const std::string& filename) : pager_(filename), catalog_(), btree_(pager_, catalog_) { catalog_.load(pager_); }
Database::~Database() { try { flush(); } catch (...) {} }
Pager& Database::pager() { return pager_; }
const Pager& Database::pager() const { return pager_; }
CatalogManager& Database::catalog() { return catalog_; }
const CatalogManager& Database::catalog() const { return catalog_; }
BTree& Database::btree() { return btree_; }
void Database::create_table(TableSchema schema) {
    if (catalog_.find_table(table_name(schema))) throw RuntimeError("table already exists: " + table_name(schema));
    schema.root_page = catalog_.allocate_page();
    schema.row_size = compute_row_size(schema);
    validate_schema(schema);
    btree_.initialize_table_root(schema);
    catalog_.add_table(pager_, schema);
    catalog_.save(pager_);
}
void Database::drop_table(std::string_view name) {
    if (!catalog_.drop_table(name)) throw RuntimeError("no such table: " + std::string(name));
    catalog_.save(pager_);
}
void Database::execute_sql(std::string_view sql, std::ostream& out) {
    Program p = parse_sql(sql, catalog_);
    if (p.kind == StatementKind::Noop) return;
    if (p.explain) { out << program_to_string(p); return; }
    if (p.kind == StatementKind::Create) { create_table(p.create_schema); out << "Executed.\n"; return; }
    if (p.kind == StatementKind::Drop) { drop_table(p.drop_name); out << "Executed.\n"; return; }
    VM vm(*this, out);
    vm.run(p);
}
void Database::flush() { catalog_.save(pager_); pager_.flush_all(); }
std::string Database::stats_string() const {
    std::ostringstream os;
    os << "pages: " << pager_.num_pages() << '\n';
    os << "catalog: " << catalog_summary(catalog_.data()) << '\n';
    for (std::uint32_t i = 0; i < catalog_.data().num_tables; ++i) {
        const auto& t = catalog_.data().tables[i];
        std::uint64_t count = 0;
        const_cast<Database*>(this)->btree_.for_each(t, [&](std::uint32_t, const RowBytes&){ ++count; });
        os << "table " << table_name(t) << ": rows=" << count << " root=" << t.root_page << " row_size=" << t.row_size << '\n';
    }
    const auto& st = pager_.stats();
    os << "page_reads: " << st.page_reads << '\n';
    os << "cache_hits: " << st.cache_hits << '\n';
    os << "cache_misses: " << st.cache_misses << '\n';
    os << "dirty_writes: " << st.dirty_writes << '\n';
    return os.str();
}
std::string Database::schema_string(std::string_view table) const {
    std::ostringstream os;
    if (!table.empty()) {
        const auto* t = catalog_.find_table(table);
        if (!t) throw RuntimeError("no such table: " + std::string(table));
        os << schema_to_string(*t) << '\n';
    } else {
        for (std::uint32_t i = 0; i < catalog_.data().num_tables; ++i) os << schema_to_string(catalog_.data().tables[i]) << '\n';
    }
    return os.str();
}
}
