#pragma once
#include "dbe/pager.hpp"
#include "dbe/row.hpp"
#include <functional>
#include <cstring>
namespace dbe {
enum class NodeType : std::uint8_t { Internal = 0, Leaf = 1 };
class U32Ref {
public:
    explicit U32Ref(std::uint8_t* p) : p_(p) {}
    operator std::uint32_t() const { std::uint32_t v; std::memcpy(&v, p_, sizeof(v)); return v; }
    U32Ref& operator=(std::uint32_t v) { std::memcpy(p_, &v, sizeof(v)); return *this; }
    U32Ref& operator--() { std::uint32_t v = static_cast<std::uint32_t>(*this); --v; *this = v; return *this; }
    std::uint32_t operator--(int) { std::uint32_t v = static_cast<std::uint32_t>(*this); *this = v - 1; return v; }
private:
    std::uint8_t* p_;
};

constexpr std::uint32_t NODE_TYPE_SIZE = sizeof(std::uint8_t);
constexpr std::uint32_t NODE_TYPE_OFFSET = 0;
constexpr std::uint32_t IS_ROOT_SIZE = sizeof(std::uint8_t);
constexpr std::uint32_t IS_ROOT_OFFSET = NODE_TYPE_OFFSET + NODE_TYPE_SIZE;
constexpr std::uint32_t PARENT_POINTER_SIZE = sizeof(std::uint32_t);
constexpr std::uint32_t PARENT_POINTER_OFFSET = IS_ROOT_OFFSET + IS_ROOT_SIZE;
constexpr std::uint32_t COMMON_NODE_HEADER_SIZE = NODE_TYPE_SIZE + IS_ROOT_SIZE + PARENT_POINTER_SIZE;
constexpr std::uint32_t LEAF_NODE_NUM_CELLS_SIZE = sizeof(std::uint32_t);
constexpr std::uint32_t LEAF_NODE_NUM_CELLS_OFFSET = COMMON_NODE_HEADER_SIZE;
constexpr std::uint32_t LEAF_NODE_NEXT_LEAF_SIZE = sizeof(std::uint32_t);
constexpr std::uint32_t LEAF_NODE_NEXT_LEAF_OFFSET = LEAF_NODE_NUM_CELLS_OFFSET + LEAF_NODE_NUM_CELLS_SIZE;
constexpr std::uint32_t LEAF_NODE_HEADER_SIZE = COMMON_NODE_HEADER_SIZE + LEAF_NODE_NUM_CELLS_SIZE + LEAF_NODE_NEXT_LEAF_SIZE;
constexpr std::uint32_t LEAF_NODE_KEY_SIZE = sizeof(std::uint32_t);
constexpr std::uint32_t LEAF_NODE_KEY_OFFSET = 0;
constexpr std::uint32_t INTERNAL_NODE_NUM_KEYS_SIZE = sizeof(std::uint32_t);
constexpr std::uint32_t INTERNAL_NODE_NUM_KEYS_OFFSET = COMMON_NODE_HEADER_SIZE;
constexpr std::uint32_t INTERNAL_NODE_RIGHT_CHILD_SIZE = sizeof(std::uint32_t);
constexpr std::uint32_t INTERNAL_NODE_RIGHT_CHILD_OFFSET = INTERNAL_NODE_NUM_KEYS_OFFSET + INTERNAL_NODE_NUM_KEYS_SIZE;
constexpr std::uint32_t INTERNAL_NODE_HEADER_SIZE = COMMON_NODE_HEADER_SIZE + INTERNAL_NODE_NUM_KEYS_SIZE + INTERNAL_NODE_RIGHT_CHILD_SIZE;
constexpr std::uint32_t INTERNAL_NODE_CHILD_SIZE = sizeof(std::uint32_t);
constexpr std::uint32_t INTERNAL_NODE_KEY_SIZE = sizeof(std::uint32_t);
constexpr std::uint32_t INTERNAL_NODE_CELL_SIZE = INTERNAL_NODE_CHILD_SIZE + INTERNAL_NODE_KEY_SIZE;
constexpr std::uint32_t INTERNAL_NODE_MAX_CELLS = 3;
class CatalogManager;
class Cursor;
class BTree {
public:
    BTree(Pager& pager, CatalogManager& catalog);
    BTree(const BTree&) = delete;
    BTree& operator=(const BTree&) = delete;
    void initialize_table_root(TableSchema& schema);
    Cursor find(const TableSchema& schema, std::uint32_t key);
    Cursor start(const TableSchema& schema);
    bool exists(const TableSchema& schema, std::uint32_t key);
    bool get(const TableSchema& schema, std::uint32_t key, RowBytes& out);
    void insert(const TableSchema& schema, std::uint32_t key, const RowBytes& row);
    bool update(const TableSchema& schema, std::uint32_t key, const RowBytes& row);
    bool erase(const TableSchema& schema, std::uint32_t key);
    std::vector<RowBytes> scan_all(const TableSchema& schema);
    void for_each(const TableSchema& schema, const std::function<void(std::uint32_t,const RowBytes&)>& fn);
    std::string print_tree(const TableSchema& schema);
    std::string constants_for(const TableSchema& schema) const;
    std::uint32_t leaf_max_cells(const TableSchema& schema) const;
    std::uint32_t leaf_cell_size(const TableSchema& schema) const;
private:
    Pager& pager_;
    CatalogManager& catalog_;
    NodeType get_node_type(const std::uint8_t* node) const;
    void set_node_type(std::uint8_t* node, NodeType type);
    bool is_node_root(const std::uint8_t* node) const;
    void set_node_root(std::uint8_t* node, bool is_root);
    U32Ref node_parent(std::uint8_t* node);
    std::uint32_t node_parent(const std::uint8_t* node) const;
    U32Ref leaf_node_num_cells(std::uint8_t* node);
    std::uint32_t leaf_node_num_cells(const std::uint8_t* node) const;
    U32Ref leaf_node_next_leaf(std::uint8_t* node);
    std::uint32_t leaf_node_next_leaf(const std::uint8_t* node) const;
    std::uint8_t* leaf_node_cell(const TableSchema& schema, std::uint8_t* node, std::uint32_t cell_num);
    const std::uint8_t* leaf_node_cell(const TableSchema& schema, const std::uint8_t* node, std::uint32_t cell_num) const;
    U32Ref leaf_node_key(const TableSchema& schema, std::uint8_t* node, std::uint32_t cell_num);
    std::uint32_t leaf_node_key(const TableSchema& schema, const std::uint8_t* node, std::uint32_t cell_num) const;
    std::uint8_t* leaf_node_value(const TableSchema& schema, std::uint8_t* node, std::uint32_t cell_num);
    const std::uint8_t* leaf_node_value(const TableSchema& schema, const std::uint8_t* node, std::uint32_t cell_num) const;
    U32Ref internal_node_num_keys(std::uint8_t* node);
    std::uint32_t internal_node_num_keys(const std::uint8_t* node) const;
    U32Ref internal_node_right_child(std::uint8_t* node);
    std::uint32_t internal_node_right_child(const std::uint8_t* node) const;
    std::uint8_t* internal_node_cell(std::uint8_t* node, std::uint32_t cell_num);
    const std::uint8_t* internal_node_cell(const std::uint8_t* node, std::uint32_t cell_num) const;
    U32Ref internal_node_child(std::uint8_t* node, std::uint32_t child_num);
    std::uint32_t internal_node_child(const std::uint8_t* node, std::uint32_t child_num) const;
    U32Ref internal_node_key(std::uint8_t* node, std::uint32_t key_num);
    std::uint32_t internal_node_key(const std::uint8_t* node, std::uint32_t key_num) const;
    void initialize_leaf_node(std::uint8_t* node);
    void initialize_internal_node(std::uint8_t* node);
    std::uint32_t get_node_max_key(const TableSchema& schema, std::uint8_t* node);
    std::uint32_t get_node_max_key_const(const TableSchema& schema, const std::uint8_t* node) const;
    Cursor leaf_node_find(const TableSchema& schema, std::uint32_t page_num, std::uint32_t key);
    Cursor internal_node_find(const TableSchema& schema, std::uint32_t page_num, std::uint32_t key);
    std::uint32_t internal_node_find_child(const std::uint8_t* node, std::uint32_t key) const;
    void leaf_node_insert(Cursor& cursor, std::uint32_t key, const RowBytes& value);
    void leaf_node_split_and_insert(Cursor& cursor, std::uint32_t key, const RowBytes& value);
    void internal_node_insert(const TableSchema& schema, std::uint32_t parent_page_num, std::uint32_t child_page_num);
    void internal_node_split_and_insert(const TableSchema& schema, std::uint32_t parent_page_num, std::uint32_t child_page_num);
    void update_internal_node_key(std::uint8_t* node, std::uint32_t old_key, std::uint32_t new_key);
    void create_new_root(const TableSchema& schema, std::uint32_t right_child_page_num);
    bool leaf_node_delete(const TableSchema& schema, Cursor& cursor);
    void leaf_node_update(const TableSchema& schema, Cursor& cursor, const RowBytes& value);
    void print_tree_rec(const TableSchema& schema, std::uint32_t page_num, std::uint32_t indent, std::string& out);
    friend class Cursor;
};
class Cursor {
public:
    Cursor(BTree* tree, const TableSchema* schema, std::uint32_t page_num, std::uint32_t cell_num, bool end);
    Cursor() = default;
    bool end() const;
    std::uint32_t key() const;
    RowBytes value() const;
    void advance();
    std::uint32_t page_num() const;
    std::uint32_t cell_num() const;
    void set_position(std::uint32_t page, std::uint32_t cell);
private:
    friend class BTree;
    BTree* tree_{nullptr};
    const TableSchema* schema_{nullptr};
    std::uint32_t page_num_{0};
    std::uint32_t cell_num_{0};
    bool end_{true};
};
}
