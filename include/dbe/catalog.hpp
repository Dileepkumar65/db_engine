#pragma once
#include "dbe/schema.hpp"
#include <optional>
#include <iosfwd>
namespace dbe {
class Pager;
struct Catalog {
    std::uint32_t magic{CATALOG_MAGIC};
    std::uint32_t version{CATALOG_VERSION};
    std::uint32_t num_tables{0};
    std::uint32_t next_unused_page{1};
    std::array<TableSchema, MAX_TABLES> tables{};
};
static_assert(std::is_trivially_copyable<Catalog>::value, "Catalog must remain POD for page 0 memcpy");
static_assert(sizeof(Catalog) <= PAGE_SIZE, "Catalog must fit on one 4KB page");
class CatalogManager {
public:
    CatalogManager();
    Catalog& data();
    const Catalog& data() const;
    void load(Pager& pager);
    void save(Pager& pager) const;
    TableSchema& add_table(Pager& pager, const TableSchema& schema);
    bool drop_table(std::string_view name);
    TableSchema* find_table(std::string_view name);
    const TableSchema* find_table(std::string_view name) const;
    std::optional<std::size_t> find_table_index(std::string_view name) const;
    TableSchema& table_at(std::size_t index);
    const TableSchema& table_at(std::size_t index) const;
    std::uint32_t allocate_page();
    void ensure_valid() const;
    std::string to_json() const;
    void print_json(std::ostream& os) const;
    std::vector<std::string> table_names() const;
private:
    Catalog catalog_{};
};
std::string catalog_summary(const Catalog& catalog);
std::string catalog_to_json(const Catalog& catalog);
}
