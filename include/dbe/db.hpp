#pragma once
#include "dbe/catalog.hpp"
#include "dbe/btree.hpp"
#include "dbe/parser.hpp"
namespace dbe {
class Database {
public:
    explicit Database(const std::string& filename);
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;
    Database(Database&&) = delete;
    Database& operator=(Database&&) = delete;
    Pager& pager();
    const Pager& pager() const;
    CatalogManager& catalog();
    const CatalogManager& catalog() const;
    BTree& btree();
    void execute_sql(std::string_view sql, std::ostream& out);
    void create_table(TableSchema schema);
    void drop_table(std::string_view name);
    void flush();
    std::string stats_string() const;
    std::string schema_string(std::string_view table = {}) const;
private:
    Pager pager_;
    CatalogManager catalog_;
    BTree btree_;
};
}
