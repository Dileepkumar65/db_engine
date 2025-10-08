#include "dbe/parser.hpp"
#include <sstream>
namespace dbe {
Parser::Parser(std::string_view sql, CatalogManager& catalog) : lex_(sql), catalog_(catalog) {}
const Token& Parser::cur() const { return lex_.cur(); }
Token Parser::take() { return lex_.advance(); }
bool Parser::match(TokenType t) { return lex_.match(t); }
void Parser::expect(TokenType t, std::string_view what) { if (!match(t)) error_expected(what); }
[[noreturn]] void Parser::error_expected(std::string_view what) const {
    const Token& t = cur();
    std::ostringstream os;
    os << "parse error at line " << t.line << " col " << t.col << ": expected " << what << ", got " << token_type_name(t.type);
    if (t.type == TokenType::Error && !t.message.empty()) os << " (" << t.message << ")";
    throw ParseError(os.str());
}
[[noreturn]] void Parser::error_at(const Token& t, const std::string& msg) const {
    std::ostringstream os;
    os << "parse error at line " << t.line << " col " << t.col << ": " << msg << ", got " << token_type_name(t.type);
    throw ParseError(os.str());
}
std::string Parser::parse_ident(std::string_view what) {
    if (cur().type != TokenType::Ident) error_expected(what);
    std::string s(cur().text);
    take();
    return s;
}
std::uint32_t Parser::parse_positive_u32(std::string_view what) {
    if (cur().type != TokenType::Number) error_expected(what);
    if (cur().ival < 0 || cur().ival > static_cast<std::int64_t>(std::numeric_limits<std::uint32_t>::max())) error_at(cur(), "number out of range");
    std::uint32_t v = static_cast<std::uint32_t>(cur().ival);
    take();
    return v;
}
Value Parser::parse_literal() {
    if (cur().type == TokenType::Number) { auto v = cur().ival; take(); return Value{v}; }
    if (cur().type == TokenType::String) { std::string s = cur().message; take(); return Value{s}; }
    error_expected("literal value");
}
Program Parser::parse_program() {
    if (match(TokenType::KwExplain)) explain_ = true;
    Program p;
    switch (cur().type) {
        case TokenType::KwCreate: p = parse_create(); break;
        case TokenType::KwDrop: p = parse_drop(); break;
        case TokenType::KwInsert: p = parse_insert(); break;
        case TokenType::KwSelect: p = parse_select(); break;
        case TokenType::KwUpdate: p = parse_update(); break;
        case TokenType::KwDelete: p = parse_delete(); break;
        case TokenType::End: p.kind = StatementKind::Noop; break;
        default: error_expected("statement");
    }
    p.explain = explain_;
    finish_statement();
    return p;
}
void Parser::finish_statement() {
    match(TokenType::Semi);
    if (cur().type != TokenType::End) error_expected("end of statement");
}
Column Parser::parse_column_def() {
    std::string name = parse_ident("column name");
    ColumnType type;
    std::uint32_t max_size = 8;
    if (match(TokenType::KwInt)) type = ColumnType::Int;
    else if (match(TokenType::KwText)) {
        type = ColumnType::Text;
        expect(TokenType::LParen, "(" );
        max_size = parse_positive_u32("TEXT size");
        expect(TokenType::RParen, ")" );
    } else if (cur().type == TokenType::Ident) { std::string bad(cur().text); error_at(cur(), "unknown column type: " + bad); } else error_expected("column type");
    bool pk = false;
    if (match(TokenType::KwPrimary)) { expect(TokenType::KwKey, "KEY"); pk = true; }
    return make_column(name, type, max_size, pk);
}
Program Parser::parse_create() {
    expect(TokenType::KwCreate, "CREATE");
    expect(TokenType::KwTable, "TABLE");
    std::string name = parse_ident("table name");
    expect(TokenType::LParen, "(" );
    std::vector<Column> cols;
    cols.push_back(parse_column_def());
    while (match(TokenType::Comma)) cols.push_back(parse_column_def());
    expect(TokenType::RParen, ")" );
    Program p;
    p.kind = StatementKind::Create;
    p.create_schema = make_schema(name, cols, 0);
    return p;
}
Program Parser::parse_drop() {
    expect(TokenType::KwDrop, "DROP");
    expect(TokenType::KwTable, "TABLE");
    Program p;
    p.kind = StatementKind::Drop;
    p.drop_name = parse_ident("table name");
    return p;
}
TableSchema& Parser::resolve_table(const std::string& name, Program& p) {
    auto idx = catalog_.find_table_index(name);
    if (!idx) throw RuntimeError("no such table: " + name);
    p.table_index = static_cast<std::uint32_t>(*idx);
    p.schema = &catalog_.table_at(*idx);
    return *p.schema;
}
Program Parser::parse_insert() {
    expect(TokenType::KwInsert, "INSERT");
    expect(TokenType::KwInto, "INTO");
    std::string table = parse_ident("table name");
    Program p;
    p.kind = StatementKind::Insert;
    TableSchema& schema = resolve_table(table, p);
    expect(TokenType::KwValues, "VALUES");
    expect(TokenType::LParen, "(" );
    p.insert_values.push_back(parse_literal());
    while (match(TokenType::Comma)) p.insert_values.push_back(parse_literal());
    expect(TokenType::RParen, ")" );
    validate_values_for_schema(schema, p.insert_values);
    std::uint32_t key = pk_key_from_values(schema, p.insert_values);
    p.emit(Opcode::Open, p.table_index);
    p.emit(Opcode::Insert, key);
    p.emit(Opcode::Close);
    p.emit(Opcode::Halt);
    return p;
}
CmpOp Parser::parse_cmp_op() {
    switch (cur().type) {
        case TokenType::Eq: take(); return CmpOp::Eq;
        case TokenType::Neq: take(); return CmpOp::Neq;
        case TokenType::Lt: take(); return CmpOp::Lt;
        case TokenType::Lte: take(); return CmpOp::Lte;
        case TokenType::Gt: take(); return CmpOp::Gt;
        case TokenType::Gte: take(); return CmpOp::Gte;
        default: error_expected("comparison operator");
    }
}
std::unique_ptr<ExprNode> Parser::parse_cmp(const TableSchema& schema) {
    std::string col = parse_ident("column name");
    auto idx = find_column_index(schema, col);
    if (!idx) throw RuntimeError("unknown column in WHERE: " + col);
    CmpOp op = parse_cmp_op();
    Value lit = parse_literal();
    lit = value_cast_for_column(lit, schema.cols[*idx].type, schema.cols[*idx].max_size, column_name(schema.cols[*idx]));
    return make_cmp(*idx, op, lit);
}
std::unique_ptr<ExprNode> Parser::parse_and(const TableSchema& schema) {
    auto left = parse_cmp(schema);
    while (match(TokenType::KwAnd)) left = make_binary(ExprKind::And, std::move(left), parse_cmp(schema));
    return left;
}
std::unique_ptr<ExprNode> Parser::parse_or(const TableSchema& schema) {
    auto left = parse_and(schema);
    while (match(TokenType::KwOr)) left = make_binary(ExprKind::Or, std::move(left), parse_and(schema));
    return left;
}
std::unique_ptr<ExprNode> Parser::parse_expr(const TableSchema& schema) { return parse_or(schema); }
Program Parser::parse_select() {
    expect(TokenType::KwSelect, "SELECT");
    Program p;
    p.kind = StatementKind::Select;
    bool aggregate = false;
    if (match(TokenType::Star)) p.select_all = true;
    else {
        auto parse_agg = [&](AggKind k) {
            aggregate = true;
            expect(TokenType::LParen, "(" );
            if (k == AggKind::Count && match(TokenType::Star)) p.aggs.push_back(AggSpec{k, -1});
            else {
                std::string c = parse_ident("aggregate column");
                p.aggs.push_back(AggSpec{k, -2});
                p.drop_name = c;
            }
            expect(TokenType::RParen, ")" );
        };
        TokenType tt = cur().type;
        if (tt == TokenType::KwCount) { take(); parse_agg(AggKind::Count); }
        else if (tt == TokenType::KwMin) { take(); parse_agg(AggKind::Min); }
        else if (tt == TokenType::KwMax) { take(); parse_agg(AggKind::Max); }
        else if (tt == TokenType::KwSum) { take(); parse_agg(AggKind::Sum); }
        else if (tt == TokenType::KwAvg) { take(); parse_agg(AggKind::Avg); }
        else {
            std::string first = parse_ident("select column");
            p.drop_name = first;
            while (match(TokenType::Comma)) { std::string c = parse_ident("select column"); p.insert_values.push_back(Value{c}); }
        }
    }
    expect(TokenType::KwFrom, "FROM");
    std::string table = parse_ident("table name");
    TableSchema& schema = resolve_table(table, p);
    if (!p.select_all && p.aggs.empty()) {
        std::vector<std::string> names;
        if (!p.drop_name.empty()) names.push_back(p.drop_name);
        for (const auto& v : p.insert_values) names.push_back(std::get<std::string>(v));
        p.insert_values.clear();
        for (const auto& n : names) { auto idx = find_column_index(schema, n); if (!idx) throw RuntimeError("unknown selected column: " + n); p.select_cols.push_back(*idx); }
    }
    if (!p.aggs.empty()) {
        for (auto& a : p.aggs) if (a.col == -2) { auto idx = find_column_index(schema, p.drop_name); if (!idx) throw RuntimeError("unknown aggregate column: " + p.drop_name); a.col = static_cast<std::int32_t>(*idx); }
    }
    if (match(TokenType::KwWhere)) p.predicate = parse_expr(schema);
    if (match(TokenType::KwOrder)) {
        expect(TokenType::KwBy, "BY");
        std::string c = parse_ident("ORDER BY column");
        auto idx = find_column_index(schema, c);
        if (!idx) throw RuntimeError("unknown ORDER BY column: " + c);
        p.order_by_col = static_cast<std::int32_t>(*idx);
        if (match(TokenType::KwDesc)) p.order_desc = true;
        else match(TokenType::KwAsc);
    }
    if (match(TokenType::KwLimit)) p.limit = parse_positive_u32("LIMIT value");
    if (aggregate) compile_aggregate_plan(p);
    else if (p.order_by_col >= 0 || p.limit >= 0) compile_collect_sort_plan(p);
    else compile_select_plan(p, false);
    return p;
}
void Parser::compile_select_plan(Program& p, bool) {
    p.emit(Opcode::Open, p.table_index);
    std::uint32_t key = 0;
    if (expr_is_simple_pk_eq(p.predicate.get(), *p.schema, key)) {
        p.emit(Opcode::FindKey, key, 4);
        p.emit(Opcode::Result);
        p.emit(Opcode::Close);
        p.emit(Opcode::Halt);
    } else {
        p.emit(Opcode::Rewind, 0);
        std::size_t rewind = p.code.size() - 1;
        std::size_t body = p.code.size();
        if (p.predicate) p.emit(Opcode::Filter, 0);
        if (p.predicate) p.code.back().p1 = static_cast<std::int64_t>(p.code.size() + 1);
        p.emit(Opcode::Result);
        p.emit(Opcode::Next, static_cast<std::int64_t>(body));
        p.emit(Opcode::Close);
        p.code[rewind].p1 = static_cast<std::int64_t>(p.code.size() - 1);
        p.emit(Opcode::Halt);
    }
}
void Parser::compile_aggregate_plan(Program& p) {
    p.emit(Opcode::Open, p.table_index);
    p.emit(Opcode::Rewind, 0);
    std::size_t rewind = p.code.size() - 1;
    std::size_t body = p.code.size();
    if (p.predicate) { p.emit(Opcode::Filter, 0); p.code.back().p1 = static_cast<std::int64_t>(p.code.size() + 1); }
    for (std::size_t i = 0; i < p.aggs.size(); ++i) {
        switch (p.aggs[i].kind) {
            case AggKind::Count: p.emit(Opcode::AggCount, static_cast<std::int64_t>(i)); break;
            case AggKind::Min: p.emit(Opcode::AggMin, static_cast<std::int64_t>(i)); break;
            case AggKind::Max: p.emit(Opcode::AggMax, static_cast<std::int64_t>(i)); break;
            case AggKind::Sum: case AggKind::Avg: p.emit(Opcode::AggSum, static_cast<std::int64_t>(i)); break;
        }
    }
    p.emit(Opcode::Next, static_cast<std::int64_t>(body));
    p.emit(Opcode::Close);
    p.code[rewind].p1 = static_cast<std::int64_t>(p.code.size());
    p.emit(Opcode::AggEmit);
    p.emit(Opcode::Halt);
}
void Parser::compile_collect_sort_plan(Program& p) {
    p.emit(Opcode::Open, p.table_index);
    p.emit(Opcode::Rewind, 0);
    std::size_t rewind = p.code.size() - 1;
    std::size_t body = p.code.size();
    if (p.predicate) { p.emit(Opcode::Filter, 0); p.code.back().p1 = static_cast<std::int64_t>(p.code.size() + 1); }
    p.emit(Opcode::Collect);
    p.emit(Opcode::Next, static_cast<std::int64_t>(body));
    p.emit(Opcode::Close);
    p.code[rewind].p1 = static_cast<std::int64_t>(p.code.size());
    p.emit(Opcode::SortEmit);
    p.emit(Opcode::Halt);
}
Program Parser::parse_update() {
    expect(TokenType::KwUpdate, "UPDATE");
    std::string table = parse_ident("table name");
    Program p; p.kind = StatementKind::Update;
    TableSchema& schema = resolve_table(table, p);
    expect(TokenType::KwSet, "SET");
    while (true) {
        std::string c = parse_ident("assignment column");
        auto idx = find_column_index(schema, c); if (!idx) throw RuntimeError("unknown assignment column: " + c);
        expect(TokenType::Eq, "=");
        Value v = value_cast_for_column(parse_literal(), schema.cols[*idx].type, schema.cols[*idx].max_size, c);
        p.assigns.push_back(AssignSpec{*idx, v});
        if (!match(TokenType::Comma)) break;
    }
    if (match(TokenType::KwWhere)) p.predicate = parse_expr(schema);
    compile_update_or_delete_plan(p, true);
    return p;
}
Program Parser::parse_delete() {
    expect(TokenType::KwDelete, "DELETE");
    expect(TokenType::KwFrom, "FROM");
    std::string table = parse_ident("table name");
    Program p; p.kind = StatementKind::Delete;
    TableSchema& schema = resolve_table(table, p);
    if (match(TokenType::KwWhere)) p.predicate = parse_expr(schema);
    compile_update_or_delete_plan(p, false);
    return p;
}
void Parser::compile_scan_result_plan(Program& p) { compile_select_plan(p, false); }
void Parser::compile_update_or_delete_plan(Program& p, bool update) {
    p.emit(Opcode::Open, p.table_index);
    std::uint32_t key = 0;
    if (expr_is_simple_pk_eq(p.predicate.get(), *p.schema, key)) p.emit(update ? Opcode::Update : Opcode::Delete, key);
    else p.emit(update ? Opcode::Update : Opcode::Delete, 0);
    p.emit(Opcode::Close);
    p.emit(Opcode::Halt);
}
Program parse_sql(std::string_view sql, CatalogManager& catalog) { return Parser(sql, catalog).parse_program(); }
}
namespace dbe {
std::string parser_token_window(std::string_view sql) {
    Lexer lexer(sql);
    std::ostringstream os;
    for (std::size_t i = 0; i < 16; ++i) {
        const Token& t = lexer.cur();
        os << i;
        os << ':';
        os << token_type_name(t.type);
        os << '@';
        os << t.line;
        os << ':';
        os << t.col;
        if (!t.text.empty()) {
            os << '[';
            os << t.text;
            os << ']';
        }
        os << '\n';
        if (t.type == TokenType::End || t.type == TokenType::Error) {
            break;
        }
        lexer.advance();
    }
    return os.str();
}
bool parser_sql_starts_with_explain(std::string_view sql) {
    Lexer lexer(sql);
    return lexer.cur().type == TokenType::KwExplain;
}
bool parser_sql_looks_like_meta(std::string_view sql) {
    std::string t = trim_copy(sql);
    return !t.empty() && t.front() == '.';
}
std::vector<std::string> parser_collect_identifiers(std::string_view sql) {
    Lexer lexer(sql);
    std::vector<std::string> out;
    while (lexer.cur().type != TokenType::End && lexer.cur().type != TokenType::Error) {
        if (lexer.cur().type == TokenType::Ident) {
            out.push_back(std::string(lexer.cur().text));
        }
        lexer.advance();
    }
    return out;
}
std::vector<std::string> parser_collect_literals(std::string_view sql) {
    Lexer lexer(sql);
    std::vector<std::string> out;
    while (lexer.cur().type != TokenType::End && lexer.cur().type != TokenType::Error) {
        if (lexer.cur().type == TokenType::Number) {
            out.push_back(std::to_string(lexer.cur().ival));
        }
        if (lexer.cur().type == TokenType::String) {
            out.push_back(lexer.cur().message);
        }
        lexer.advance();
    }
    return out;
}
std::string parser_statement_family(std::string_view sql) {
    Lexer lexer(sql);
    if (lexer.cur().type == TokenType::KwExplain) {
        lexer.advance();
    }
    switch (lexer.cur().type) {
        case TokenType::KwCreate:
            return "DDL_CREATE";
        case TokenType::KwDrop:
            return "DDL_DROP";
        case TokenType::KwInsert:
            return "DML_INSERT";
        case TokenType::KwSelect:
            return "QUERY_SELECT";
        case TokenType::KwUpdate:
            return "DML_UPDATE";
        case TokenType::KwDelete:
            return "DML_DELETE";
        case TokenType::End:
            return "EMPTY";
        case TokenType::Error:
            return "LEXER_ERROR";
        default:
            return "UNKNOWN";
    }
}
std::string parser_brief(std::string_view sql) {
    std::ostringstream os;
    os << "family=";
    os << parser_statement_family(sql);
    os << '\n';
    os << "explain=";
    os << (parser_sql_starts_with_explain(sql) ? "true" : "false");
    os << '\n';
    auto ids = parser_collect_identifiers(sql);
    os << "identifiers=";
    for (std::size_t i = 0; i < ids.size(); ++i) {
        if (i != 0) {
            os << ',';
        }
        os << ids[i];
    }
    os << '\n';
    auto lits = parser_collect_literals(sql);
    os << "literals=";
    for (std::size_t i = 0; i < lits.size(); ++i) {
        if (i != 0) {
            os << ',';
        }
        os << lits[i];
    }
    os << '\n';
    return os.str();
}
}
namespace dbe {
std::vector<std::string> parser_keyword_inventory() {
    return {
        "CREATE",
        "DROP",
        "TABLE",
        "INSERT",
        "INTO",
        "VALUES",
        "SELECT",
        "FROM",
        "WHERE",
        "AND",
        "OR",
        "UPDATE",
        "SET",
        "DELETE",
        "ORDER",
        "BY",
        "ASC",
        "DESC",
        "LIMIT",
        "INT",
        "TEXT",
        "PRIMARY",
        "KEY",
        "COUNT",
        "MIN",
        "MAX",
        "SUM",
        "AVG",
        "EXPLAIN"
    };
}
bool parser_keyword_is_reserved(std::string_view word) {
    return keyword_token(word) != TokenType::Ident;
}
std::string parser_reserved_words_csv() {
    std::ostringstream os;
    auto words = parser_keyword_inventory();
    for (std::size_t i = 0; i < words.size(); ++i) {
        if (i != 0) {
            os << ',';
        }
        os << words[i];
    }
    return os.str();
}
}
