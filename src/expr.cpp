#include "dbe/expr.hpp"
#include <sstream>
namespace dbe {
std::unique_ptr<ExprNode> make_cmp(std::uint32_t col, CmpOp op, Value lit) {
    auto n = std::make_unique<ExprNode>();
    n->kind = ExprKind::Cmp;
    n->col_index = col;
    n->op = op;
    n->literal = std::move(lit);
    return n;
}
std::unique_ptr<ExprNode> make_binary(ExprKind kind, std::unique_ptr<ExprNode> left, std::unique_ptr<ExprNode> right) {
    auto n = std::make_unique<ExprNode>();
    n->kind = kind;
    n->left = std::move(left);
    n->right = std::move(right);
    return n;
}
bool compare_values(CmpOp op, const Value& a, const Value& b) {
    int c = value_compare(a, b);
    switch (op) {
        case CmpOp::Eq: return c == 0;
        case CmpOp::Neq: return c != 0;
        case CmpOp::Lt: return c < 0;
        case CmpOp::Lte: return c <= 0;
        case CmpOp::Gt: return c > 0;
        case CmpOp::Gte: return c >= 0;
    }
    return false;
}
bool expr_eval(const ExprNode* expr, const std::vector<Value>& row_values) {
    if (!expr) return true;
    switch (expr->kind) {
        case ExprKind::And: return expr_eval(expr->left.get(), row_values) && expr_eval(expr->right.get(), row_values);
        case ExprKind::Or: return expr_eval(expr->left.get(), row_values) || expr_eval(expr->right.get(), row_values);
        case ExprKind::Cmp:
            if (expr->col_index >= row_values.size()) throw RuntimeError("expression column index out of range");
            return compare_values(expr->op, row_values[expr->col_index], expr->literal);
    }
    return false;
}
std::string cmp_op_name(CmpOp op) {
    switch (op) {
        case CmpOp::Eq: return "="; case CmpOp::Neq: return "!="; case CmpOp::Lt: return "<"; case CmpOp::Lte: return "<="; case CmpOp::Gt: return ">"; case CmpOp::Gte: return ">=";
    }
    return "?";
}
std::string expr_to_string(const ExprNode* expr, const TableSchema* schema) {
    if (!expr) return "<none>";
    std::ostringstream os;
    if (expr->kind == ExprKind::And || expr->kind == ExprKind::Or) {
        os << '(' << expr_to_string(expr->left.get(), schema) << (expr->kind == ExprKind::And ? " AND " : " OR ") << expr_to_string(expr->right.get(), schema) << ')';
    } else {
        if (schema && expr->col_index < schema->num_cols) os << column_name(schema->cols[expr->col_index]); else os << '#' << expr->col_index;
        os << ' ' << cmp_op_name(expr->op) << ' ' << value_debug(expr->literal);
    }
    return os.str();
}
bool expr_is_simple_pk_eq(const ExprNode* expr, const TableSchema& schema, std::uint32_t& key_out) {
    if (!expr || expr->kind != ExprKind::Cmp || expr->op != CmpOp::Eq) return false;
    if (schema.pk_index < 0 || expr->col_index != static_cast<std::uint32_t>(schema.pk_index)) return false;
    if (!value_is_int(expr->literal)) return false;
    std::uint32_t k = checked_u32_key(value_as_int(expr->literal));
    if (k == INVALID_PAGE_NUM) return false;
    key_out = k;
    return true;
}
bool expr_is_simple_pk_range(const ExprNode* expr, const TableSchema& schema, CmpOp& op_out, std::uint32_t& key_out) {
    if (!expr || expr->kind != ExprKind::Cmp) return false;
    if (schema.pk_index < 0 || expr->col_index != static_cast<std::uint32_t>(schema.pk_index)) return false;
    if (!value_is_int(expr->literal)) return false;
    std::uint32_t k = checked_u32_key(value_as_int(expr->literal));
    if (k == INVALID_PAGE_NUM) return false;
    op_out = expr->op;
    key_out = k;
    return true;
}
std::unique_ptr<ExprNode> clone_expr(const ExprNode* expr) {
    if (!expr) return nullptr;
    if (expr->kind == ExprKind::Cmp) return make_cmp(expr->col_index, expr->op, expr->literal);
    return make_binary(expr->kind, clone_expr(expr->left.get()), clone_expr(expr->right.get()));
}
}
