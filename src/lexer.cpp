#include "dbe/lexer.hpp"
#include <cerrno>
#include <cstdlib>
#include <unordered_map>
namespace dbe {
Lexer::Lexer(std::string_view src) : src_(src) { cur_ = read_token(); next_ = read_token(); }
const Token& Lexer::cur() const { return cur_; }
const Token& Lexer::next() const { return next_; }
std::string_view Lexer::source() const { return src_; }
Token Lexer::advance() { Token old = cur_; cur_ = next_; next_ = read_token(); return old; }
bool Lexer::match(TokenType t) { if (cur_.type == t) { advance(); return true; } return false; }
std::string Lexer::source_text(const Token& t) const { return std::string(t.text); }
char Lexer::peek_char(std::size_t off) const { if (pos_ + off >= src_.size()) return '\0'; return src_[pos_ + off]; }
char Lexer::take_char() {
    char c = peek_char();
    if (c == '\0') return c;
    ++pos_;
    if (c == '\n') { ++line_; col_ = 1; }
    else ++col_;
    return c;
}
void Lexer::skip_space_and_comments() {
    bool again = true;
    while (again) {
        again = false;
        while (peek_char() == ' ' || peek_char() == '\t' || peek_char() == '\r' || peek_char() == '\n') take_char();
        if (peek_char() == '-' && peek_char(1) == '-') {
            while (peek_char() != '\0' && peek_char() != '\n') take_char();
            again = true;
        }
    }
}
Token Lexer::make_simple(TokenType type, std::size_t start, std::uint32_t line, std::uint32_t col, std::size_t len) {
    Token t;
    t.type = type;
    t.text = src_.substr(start, len);
    t.line = line;
    t.col = col;
    return t;
}
Token Lexer::read_number(std::size_t start, std::uint32_t line, std::uint32_t col) {
    bool neg = false;
    if (peek_char() == '-') { neg = true; take_char(); }
    while (peek_char() >= '0' && peek_char() <= '9') take_char();
    auto sv = src_.substr(start, pos_ - start);
    Token t;
    t.type = TokenType::Number;
    t.text = sv;
    t.line = line;
    t.col = col;
    errno = 0;
    char* end = nullptr;
    long long v = std::strtoll(std::string(sv).c_str(), &end, 10);
    if (errno != 0 || end == nullptr) {
        t.type = TokenType::Error;
        t.message = "invalid integer literal";
    } else {
        t.ival = static_cast<std::int64_t>(v);
    }
    (void)neg;
    return t;
}
TokenType keyword_token(std::string_view word) {
    static const std::unordered_map<std::string, TokenType> kws = {
        {"create",TokenType::KwCreate},{"drop",TokenType::KwDrop},{"table",TokenType::KwTable},
        {"insert",TokenType::KwInsert},{"into",TokenType::KwInto},{"values",TokenType::KwValues},
        {"select",TokenType::KwSelect},{"from",TokenType::KwFrom},{"where",TokenType::KwWhere},
        {"and",TokenType::KwAnd},{"or",TokenType::KwOr},{"update",TokenType::KwUpdate},
        {"set",TokenType::KwSet},{"delete",TokenType::KwDelete},{"order",TokenType::KwOrder},
        {"by",TokenType::KwBy},{"asc",TokenType::KwAsc},{"desc",TokenType::KwDesc},
        {"limit",TokenType::KwLimit},{"int",TokenType::KwInt},{"text",TokenType::KwText},
        {"primary",TokenType::KwPrimary},{"key",TokenType::KwKey},{"count",TokenType::KwCount},
        {"min",TokenType::KwMin},{"max",TokenType::KwMax},{"sum",TokenType::KwSum},{"avg",TokenType::KwAvg},
        {"explain",TokenType::KwExplain}
    };
    auto it = kws.find(lower_copy(word));
    if (it == kws.end()) return TokenType::Ident;
    return it->second;
}
Token Lexer::read_ident_or_keyword(std::size_t start, std::uint32_t line, std::uint32_t col) {
    while (is_identifier_continue(peek_char())) take_char();
    Token t;
    t.text = src_.substr(start, pos_ - start);
    t.type = keyword_token(t.text);
    t.line = line;
    t.col = col;
    return t;
}
Token Lexer::read_string(std::size_t start, std::uint32_t line, std::uint32_t col) {
    take_char();
    std::string val;
    bool closed = false;
    while (peek_char() != '\0') {
        char c = take_char();
        if (c == '\'') {
            if (peek_char() == '\'') { take_char(); val.push_back('\''); }
            else { closed = true; break; }
        } else {
            val.push_back(c);
        }
    }
    Token t;
    t.line = line;
    t.col = col;
    t.text = src_.substr(start, pos_ - start);
    if (!closed) {
        t.type = TokenType::Error;
        t.message = "unterminated string literal";
    } else {
        t.type = TokenType::String;
        t.message = std::move(val);
    }
    return t;
}
Token Lexer::read_token() {
    skip_space_and_comments();
    std::size_t start = pos_;
    std::uint32_t line = line_;
    std::uint32_t col = col_;
    char c = peek_char();
    if (c == '\0') return make_simple(TokenType::End, start, line, col, 0);
    if (c == '-' && peek_char(1) >= '0' && peek_char(1) <= '9') return read_number(start, line, col);
    if (c >= '0' && c <= '9') return read_number(start, line, col);
    if (is_identifier_start(c)) return read_ident_or_keyword(start, line, col);
    if (c == '\'') return read_string(start, line, col);
    take_char();
    switch (c) {
        case '(': return make_simple(TokenType::LParen, start, line, col, 1);
        case ')': return make_simple(TokenType::RParen, start, line, col, 1);
        case ',': return make_simple(TokenType::Comma, start, line, col, 1);
        case '*': return make_simple(TokenType::Star, start, line, col, 1);
        case ';': return make_simple(TokenType::Semi, start, line, col, 1);
        case '=': return make_simple(TokenType::Eq, start, line, col, 1);
        case '!': if (peek_char() == '=') { take_char(); return make_simple(TokenType::Neq, start, line, col, 2); } break;
        case '<': if (peek_char() == '=') { take_char(); return make_simple(TokenType::Lte, start, line, col, 2); } return make_simple(TokenType::Lt, start, line, col, 1);
        case '>': if (peek_char() == '=') { take_char(); return make_simple(TokenType::Gte, start, line, col, 2); } return make_simple(TokenType::Gt, start, line, col, 1);
    }
    Token t = make_simple(TokenType::Error, start, line, col, 1);
    t.message = std::string("unexpected character '") + c + "'";
    return t;
}
std::string token_type_name(TokenType t) {
    switch (t) {
        case TokenType::Ident: return "identifier"; case TokenType::Number: return "number"; case TokenType::String: return "string";
        case TokenType::LParen: return "("; case TokenType::RParen: return ")"; case TokenType::Comma: return ","; case TokenType::Star: return "*"; case TokenType::Semi: return ";";
        case TokenType::Eq: return "="; case TokenType::Neq: return "!="; case TokenType::Lt: return "<"; case TokenType::Lte: return "<="; case TokenType::Gt: return ">"; case TokenType::Gte: return ">=";
        case TokenType::KwCreate: return "CREATE"; case TokenType::KwDrop: return "DROP"; case TokenType::KwTable: return "TABLE"; case TokenType::KwInsert: return "INSERT"; case TokenType::KwInto: return "INTO"; case TokenType::KwValues: return "VALUES";
        case TokenType::KwSelect: return "SELECT"; case TokenType::KwFrom: return "FROM"; case TokenType::KwWhere: return "WHERE"; case TokenType::KwAnd: return "AND"; case TokenType::KwOr: return "OR";
        case TokenType::KwUpdate: return "UPDATE"; case TokenType::KwSet: return "SET"; case TokenType::KwDelete: return "DELETE"; case TokenType::KwOrder: return "ORDER"; case TokenType::KwBy: return "BY";
        case TokenType::KwAsc: return "ASC"; case TokenType::KwDesc: return "DESC"; case TokenType::KwLimit: return "LIMIT"; case TokenType::KwInt: return "INT"; case TokenType::KwText: return "TEXT";
        case TokenType::KwPrimary: return "PRIMARY"; case TokenType::KwKey: return "KEY"; case TokenType::KwCount: return "COUNT"; case TokenType::KwMin: return "MIN"; case TokenType::KwMax: return "MAX"; case TokenType::KwSum: return "SUM"; case TokenType::KwAvg: return "AVG"; case TokenType::KwExplain: return "EXPLAIN";
        case TokenType::End: return "end of input"; case TokenType::Error: return "lexer error";
    }
    return "token";
}
}
