#include "dbe/catalog.hpp"
#include "dbe/pager.hpp"
#include <cstring>
#include <sstream>
namespace dbe {
CatalogManager::CatalogManager() { catalog_.magic = CATALOG_MAGIC; catalog_.version = CATALOG_VERSION; catalog_.next_unused_page = 1; }
Catalog& CatalogManager::data() { return catalog_; }
const Catalog& CatalogManager::data() const { return catalog_; }
void CatalogManager::load(Pager& pager) {
    std::uint8_t* page = pager.get_page(0);
    bool all_zero = true;
    for (std::size_t i = 0; i < PAGE_SIZE; ++i) if (page[i] != 0) { all_zero = false; break; }
    if (all_zero) {
        catalog_ = Catalog{};
        catalog_.magic = CATALOG_MAGIC;
        catalog_.version = CATALOG_VERSION;
        catalog_.num_tables = 0;
        catalog_.next_unused_page = 1;
        save(pager);
        return;
    }
    std::memcpy(&catalog_, page, sizeof(Catalog));
    ensure_valid();
}
void CatalogManager::save(Pager& pager) const {
    std::uint8_t* page = pager.get_page(0);
    std::memset(page, 0, PAGE_SIZE);
    std::memcpy(page, &catalog_, sizeof(Catalog));
    pager.mark_dirty(0);
}
void CatalogManager::ensure_valid() const {
    if (catalog_.magic != CATALOG_MAGIC) throw RuntimeError("foreign or corrupt database file: catalog magic mismatch");
    if (catalog_.version != CATALOG_VERSION) throw RuntimeError("unsupported database catalog version");
    if (catalog_.num_tables > MAX_TABLES) throw RuntimeError("corrupt catalog: too many tables");
    if (catalog_.next_unused_page == 0 || catalog_.next_unused_page >= TABLE_MAX_PAGES) throw RuntimeError("corrupt catalog: invalid next page");
    for (std::uint32_t i = 0; i < catalog_.num_tables; ++i) validate_schema(catalog_.tables[i]);
}
TableSchema& CatalogManager::add_table(Pager& pager, const TableSchema& schema_in) {
    ensure_valid();
    if (find_table(schema_in.name.data())) throw RuntimeError("table already exists: " + table_name(schema_in));
    if (catalog_.num_tables >= MAX_TABLES) throw RuntimeError("too many tables; maximum is " + std::to_string(MAX_TABLES));
    TableSchema schema = schema_in;
    validate_schema(schema);
    catalog_.tables[catalog_.num_tables] = schema;
    TableSchema& ref = catalog_.tables[catalog_.num_tables];
    catalog_.num_tables += 1;
    save(pager);
    return ref;
}
bool CatalogManager::drop_table(std::string_view name) {
    auto idx = find_table_index(name);
    if (!idx) return false;
    for (std::size_t i = *idx; i + 1 < catalog_.num_tables; ++i) catalog_.tables[i] = catalog_.tables[i + 1];
    catalog_.tables[catalog_.num_tables - 1] = TableSchema{};
    catalog_.num_tables -= 1;
    return true;
}
TableSchema* CatalogManager::find_table(std::string_view name) {
    auto idx = find_table_index(name);
    if (!idx) return nullptr;
    return &catalog_.tables[*idx];
}
const TableSchema* CatalogManager::find_table(std::string_view name) const {
    auto idx = find_table_index(name);
    if (!idx) return nullptr;
    return &catalog_.tables[*idx];
}
std::optional<std::size_t> CatalogManager::find_table_index(std::string_view name) const {
    for (std::size_t i = 0; i < catalog_.num_tables; ++i) if (name_equals(catalog_.tables[i].name, name)) return i;
    return std::nullopt;
}
TableSchema& CatalogManager::table_at(std::size_t index) {
    if (index >= catalog_.num_tables) throw RuntimeError("table index out of range");
    return catalog_.tables[index];
}
const TableSchema& CatalogManager::table_at(std::size_t index) const {
    if (index >= catalog_.num_tables) throw RuntimeError("table index out of range");
    return catalog_.tables[index];
}
std::uint32_t CatalogManager::allocate_page() {
    if (catalog_.next_unused_page >= TABLE_MAX_PAGES) throw RuntimeError("database is full");
    return catalog_.next_unused_page++;
}
std::vector<std::string> CatalogManager::table_names() const {
    std::vector<std::string> names;
    for (std::uint32_t i = 0; i < catalog_.num_tables; ++i) names.push_back(table_name(catalog_.tables[i]));
    return names;
}
static std::string json_escape(std::string_view s) {
    std::ostringstream os;
    for (char c : s) {
        if (c == '\\' || c == '"') os << '\\' << c;
        else if (c == '\n') os << "\\n";
        else os << c;
    }
    return os.str();
}
std::string CatalogManager::to_json() const { return catalog_to_json(catalog_); }
void CatalogManager::print_json(std::ostream& os) const { os << to_json(); }
std::string catalog_to_json(const Catalog& catalog) {
    std::ostringstream os;
    os << "{\n  \"magic\": " << catalog.magic << ",\n  \"version\": " << catalog.version << ",\n  \"num_tables\": " << catalog.num_tables << ",\n  \"next_unused_page\": " << catalog.next_unused_page << ",\n  \"tables\": [";
    for (std::uint32_t i = 0; i < catalog.num_tables; ++i) {
        const auto& t = catalog.tables[i];
        os << (i ? "," : "") << "\n    {\"name\": \"" << json_escape(table_name(t)) << "\", \"root_page\": " << t.root_page << ", \"row_size\": " << t.row_size << ", \"columns\": [";
        for (std::uint32_t j = 0; j < t.num_cols; ++j) {
            const auto& c = t.cols[j];
            os << (j ? ", " : "") << "{\"name\": \"" << json_escape(column_name(c)) << "\", \"type\": \"" << column_type_name(c.type) << "\", \"max_size\": " << c.max_size << ", \"primary_key\": " << (c.is_pk ? "true" : "false") << "}";
        }
        os << "]}";
    }
    os << "\n  ]\n}";
    return os.str();
}
std::string catalog_summary(const Catalog& catalog) {
    std::ostringstream os;
    os << "tables=" << catalog.num_tables << " next_unused_page=" << catalog.next_unused_page;
    return os.str();
}
}
namespace dbe {
std::vector<std::string> catalog_table_debug_names(const Catalog& catalog) {
    std::vector<std::string> names;
    for (std::uint32_t i = 0; i < catalog.num_tables; ++i) {
        names.push_back(table_name(catalog.tables[i]));
    }
    return names;
}
bool catalog_has_table_named(const Catalog& catalog, std::string_view name) {
    for (std::uint32_t i = 0; i < catalog.num_tables; ++i) {
        if (name_equals(catalog.tables[i].name, name)) {
            return true;
        }
    }
    return false;
}
std::string catalog_capacity_string(const Catalog& catalog) {
    std::ostringstream os;
    os << catalog.num_tables;
    os << '/';
    os << MAX_TABLES;
    os << " tables, next page ";
    os << catalog.next_unused_page;
    return os.str();
}
}
