#pragma once
#include "dbe/common.hpp"
#include <string_view>
namespace dbe {
enum class TokenType {
    Ident, Number, String,
    LParen, RParen, Comma, Star, Semi,
    Eq, Neq, Lt, Lte, Gt, Gte,
    KwCreate, KwDrop, KwTable, KwInsert, KwInto, KwValues,
    KwSelect, KwFrom, KwWhere, KwAnd, KwOr,
    KwUpdate, KwSet, KwDelete,
    KwOrder, KwBy, KwAsc, KwDesc, KwLimit,
    KwInt, KwText, KwPrimary, KwKey,
    KwCount, KwMin, KwMax, KwSum, KwAvg,
    KwExplain,
    End, Error
};
struct Token {
    TokenType type{TokenType::End};
    std::string_view text{};
    std::int64_t ival{0};
    std::uint32_t line{1};
    std::uint32_t col{1};
    std::string message{};
};
class Lexer {
public:
    explicit Lexer(std::string_view src);
    const Token& cur() const;
    const Token& next() const;
    Token advance();
    bool match(TokenType t);
    std::string source_text(const Token& t) const;
    std::string_view source() const;
private:
    std::string_view src_;
    std::size_t pos_{0};
    std::uint32_t line_{1};
    std::uint32_t col_{1};
    Token cur_{};
    Token next_{};
    Token read_token();
    char peek_char(std::size_t off = 0) const;
    char take_char();
    void skip_space_and_comments();
    Token make_simple(TokenType type, std::size_t start, std::uint32_t line, std::uint32_t col, std::size_t len);
    Token read_number(std::size_t start, std::uint32_t line, std::uint32_t col);
    Token read_ident_or_keyword(std::size_t start, std::uint32_t line, std::uint32_t col);
    Token read_string(std::size_t start, std::uint32_t line, std::uint32_t col);
};
std::string token_type_name(TokenType t);
TokenType keyword_token(std::string_view word);
}
