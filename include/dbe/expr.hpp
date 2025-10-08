#pragma once
#include "dbe/row.hpp"
#include <memory>
namespace dbe {
enum class ExprKind { And, Or, Cmp };
enum class CmpOp { Eq, Neq, Lt, Lte, Gt, Gte };
struct ExprNode {
    ExprKind kind{ExprKind::Cmp};
    std::unique_ptr<ExprNode> left{};
    std::unique_ptr<ExprNode> right{};
    std::uint32_t col_index{0};
    CmpOp op{CmpOp::Eq};
    Value literal{};
};
std::unique_ptr<ExprNode> make_cmp(std::uint32_t col, CmpOp op, Value lit);
std::unique_ptr<ExprNode> make_binary(ExprKind kind, std::unique_ptr<ExprNode> left, std::unique_ptr<ExprNode> right);
bool expr_eval(const ExprNode* expr, const std::vector<Value>& row_values);
bool compare_values(CmpOp op, const Value& a, const Value& b);
std::string cmp_op_name(CmpOp op);
std::string expr_to_string(const ExprNode* expr, const TableSchema* schema = nullptr);
bool expr_is_simple_pk_eq(const ExprNode* expr, const TableSchema& schema, std::uint32_t& key_out);
bool expr_is_simple_pk_range(const ExprNode* expr, const TableSchema& schema, CmpOp& op_out, std::uint32_t& key_out);
std::unique_ptr<ExprNode> clone_expr(const ExprNode* expr);
}
