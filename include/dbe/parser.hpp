#pragma once
#include "dbe/bytecode.hpp"
#include "dbe/catalog.hpp"
#include "dbe/lexer.hpp"
namespace dbe {
class Parser {
public:
    Parser(std::string_view sql, CatalogManager& catalog);
    Program parse_program();
private:
    Lexer lex_;
    CatalogManager& catalog_;
    bool explain_{false};
    const Token& cur() const;
    Token take();
    bool match(TokenType t);
    void expect(TokenType t, std::string_view what);
    [[noreturn]] void error_expected(std::string_view what) const;
    [[noreturn]] void error_at(const Token& tok, const std::string& msg) const;
    std::string parse_ident(std::string_view what);
    Value parse_literal();
    std::uint32_t parse_positive_u32(std::string_view what);
    Program parse_create();
    Program parse_drop();
    Program parse_insert();
    Program parse_select();
    Program parse_update();
    Program parse_delete();
    Column parse_column_def();
    std::unique_ptr<ExprNode> parse_expr(const TableSchema& schema);
    std::unique_ptr<ExprNode> parse_or(const TableSchema& schema);
    std::unique_ptr<ExprNode> parse_and(const TableSchema& schema);
    std::unique_ptr<ExprNode> parse_cmp(const TableSchema& schema);
    CmpOp parse_cmp_op();
    TableSchema& resolve_table(const std::string& name, Program& p);
    void finish_statement();
    void compile_select_plan(Program& p, bool mutating);
    void compile_scan_result_plan(Program& p);
    void compile_aggregate_plan(Program& p);
    void compile_collect_sort_plan(Program& p);
    void compile_update_or_delete_plan(Program& p, bool update);
};
Program parse_sql(std::string_view sql, CatalogManager& catalog);
}
