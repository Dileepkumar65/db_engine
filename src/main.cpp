#include "dbe/db.hpp"
#include <iostream>
#include <sstream>
#include <fstream>
#include <unistd.h>
using namespace dbe;
static void print_help() {
    std::cout << "db_engine v2 commands:\n";
    std::cout << "  .help                 show this help\n";
    std::cout << "  .exit                 flush and exit\n";
    std::cout << "  .tables               list tables\n";
    std::cout << "  .schema [name]        print CREATE TABLE statements\n";
    std::cout << "  .schema --json        print catalog as JSON\n";
    std::cout << "  .stats                print pager and row statistics\n";
    std::cout << "  .btree [table]        print B+ tree structure\n";
    std::cout << "  .constants            print sizing constants\n";
    std::cout << "SQL: CREATE/DROP/INSERT/SELECT/UPDATE/DELETE, EXPLAIN <stmt>\n";
}
static std::vector<std::string> split_words(const std::string& s) {
    std::istringstream is(s);
    std::vector<std::string> out;
    std::string w;
    while (is >> w) out.push_back(w);
    return out;
}
static bool handle_meta(Database& db, const std::string& line) {
    auto words = split_words(line);
    if (words.empty()) return true;
    const std::string& cmd = words[0];
    if (cmd == ".exit") { db.flush(); return false; }
    if (cmd == ".help") { print_help(); return true; }
    if (cmd == ".tables") {
        auto names = db.catalog().table_names();
        for (std::size_t i = 0; i < names.size(); ++i) { if (i) std::cout << ' '; std::cout << names[i]; }
        std::cout << '\n';
        return true;
    }
    if (cmd == ".schema") {
        if (words.size() > 1 && words[1] == "--json") std::cout << db.catalog().to_json() << '\n';
        else if (words.size() > 1) std::cout << db.schema_string(words[1]);
        else std::cout << db.schema_string();
        return true;
    }
    if (cmd == ".stats") { std::cout << db.stats_string(); return true; }
    if (cmd == ".constants") {
        if (db.catalog().data().num_tables == 0) {
            std::cout << "PAGE_SIZE: " << PAGE_SIZE << '\n';
            std::cout << "MAX_TABLES: " << MAX_TABLES << '\n';
            std::cout << "MAX_COLUMNS: " << MAX_COLUMNS << '\n';
            std::cout << "Catalog bytes: " << sizeof(Catalog) << '\n';
        } else {
            std::cout << db.btree().constants_for(db.catalog().data().tables[0]);
            std::cout << "MAX_TABLES: " << MAX_TABLES << '\n';
            std::cout << "MAX_COLUMNS: " << MAX_COLUMNS << '\n';
            std::cout << "Catalog bytes: " << sizeof(Catalog) << '\n';
        }
        return true;
    }
    if (cmd == ".btree") {
        const TableSchema* schema = nullptr;
        if (words.size() > 1) schema = db.catalog().find_table(words[1]);
        else if (db.catalog().data().num_tables > 0) schema = &db.catalog().data().tables[0];
        if (!schema) std::cout << "Error: no such table\n";
        else std::cout << db.btree().print_tree(*schema);
        return true;
    }
    std::cout << "Unrecognized command " << cmd << "\n";
    return true;
}
static bool statement_complete(const std::string& sql) {
    bool in_str = false;
    for (std::size_t i = 0; i < sql.size(); ++i) {
        char c = sql[i];
        if (c == '\'') {
            if (in_str && i + 1 < sql.size() && sql[i + 1] == '\'') { ++i; continue; }
            in_str = !in_str;
        }
        if (!in_str && c == ';') return true;
    }
    return false;
}
int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Must supply a database filename.\n";
        return 1;
    }
    try {
        Database db(argv[1]);
        std::string line;
        std::string pending;
        bool interactive = ::isatty(STDIN_FILENO);
        while (true) {
            if (interactive) std::cout << (pending.empty() ? "db > " : "   > ") << std::flush;
            if (!std::getline(std::cin, line)) break;
            if (pending.empty() && !line.empty() && line[0] == '.') {
                try { if (!handle_meta(db, line)) break; } catch (const DbError& e) { std::cout << "Error: " << e.what() << '\n'; }
                continue;
            }
            if (!pending.empty()) pending += '\n';
            pending += line;
            if (!statement_complete(pending) && !interactive) {
                std::string t = trim_copy(pending);
                if (t.empty()) { pending.clear(); continue; }
            }
            if (statement_complete(pending) || !interactive) {
                std::string sql = trim_copy(pending);
                pending.clear();
                if (sql.empty()) continue;
                try { db.execute_sql(sql, std::cout); }
                catch (const DbError& e) { std::cout << "Error: " << e.what() << '\n'; }
            }
        }
        if (!pending.empty()) {
            try { db.execute_sql(pending, std::cout); }
            catch (const DbError& e) { std::cout << "Error: " << e.what() << '\n'; }
        }
        db.flush();
    } catch (const DbError& e) {
        std::cerr << "Fatal: " << e.what() << '\n';
        return 1;
    }
    return 0;
}
namespace dbe_main_support {
std::string join_for_display(const std::vector<std::string>& items, const std::string& sep) {
    std::ostringstream os;
    for (std::size_t i = 0; i < items.size(); ++i) {
        if (i != 0) {
            os << sep;
        }
        os << items[i];
    }
    return os.str();
}
bool line_is_blank_for_repl(const std::string& line) {
    for (char c : line) {
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') {
            return false;
        }
    }
    return true;
}
std::string normalize_meta_command(const std::string& line) {
    std::string t = dbe::trim_copy(line);
    std::string out;
    bool last_space = false;
    for (char c : t) {
        bool space = c == ' ' || c == '\t';
        if (space) {
            if (!last_space) {
                out.push_back(' ');
            }
        } else {
            out.push_back(c);
        }
        last_space = space;
    }
    return out;
}
}
