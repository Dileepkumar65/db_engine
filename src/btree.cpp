#include "dbe/btree.hpp"
#include "dbe/catalog.hpp"
#include <cstring>
#include <sstream>
namespace dbe {
static U32Ref u32_at(std::uint8_t* p, std::uint32_t off) { return U32Ref(p + off); }
static std::uint32_t u32_at_const(const std::uint8_t* p, std::uint32_t off) { std::uint32_t v; std::memcpy(&v, p + off, sizeof(v)); return v; }
BTree::BTree(Pager& pager, CatalogManager& catalog) : pager_(pager), catalog_(catalog) {}
std::uint32_t BTree::leaf_cell_size(const TableSchema& schema) const { return LEAF_NODE_KEY_SIZE + schema.row_size; }
std::uint32_t BTree::leaf_max_cells(const TableSchema& schema) const { return static_cast<std::uint32_t>((PAGE_SIZE - LEAF_NODE_HEADER_SIZE) / leaf_cell_size(schema)); }
NodeType BTree::get_node_type(const std::uint8_t* node) const { return static_cast<NodeType>(*(node + NODE_TYPE_OFFSET)); }
void BTree::set_node_type(std::uint8_t* node, NodeType type) { *(node + NODE_TYPE_OFFSET) = static_cast<std::uint8_t>(type); }
bool BTree::is_node_root(const std::uint8_t* node) const { return *(node + IS_ROOT_OFFSET) != 0; }
void BTree::set_node_root(std::uint8_t* node, bool is_root) { *(node + IS_ROOT_OFFSET) = is_root ? 1u : 0u; }
U32Ref BTree::node_parent(std::uint8_t* node) { return u32_at(node, PARENT_POINTER_OFFSET); }
std::uint32_t BTree::node_parent(const std::uint8_t* node) const { return u32_at_const(node, PARENT_POINTER_OFFSET); }
U32Ref BTree::leaf_node_num_cells(std::uint8_t* node) { return u32_at(node, LEAF_NODE_NUM_CELLS_OFFSET); }
std::uint32_t BTree::leaf_node_num_cells(const std::uint8_t* node) const { return u32_at_const(node, LEAF_NODE_NUM_CELLS_OFFSET); }
U32Ref BTree::leaf_node_next_leaf(std::uint8_t* node) { return u32_at(node, LEAF_NODE_NEXT_LEAF_OFFSET); }
std::uint32_t BTree::leaf_node_next_leaf(const std::uint8_t* node) const { return u32_at_const(node, LEAF_NODE_NEXT_LEAF_OFFSET); }
std::uint8_t* BTree::leaf_node_cell(const TableSchema& schema, std::uint8_t* node, std::uint32_t cell_num) { return node + LEAF_NODE_HEADER_SIZE + cell_num * leaf_cell_size(schema); }
const std::uint8_t* BTree::leaf_node_cell(const TableSchema& schema, const std::uint8_t* node, std::uint32_t cell_num) const { return node + LEAF_NODE_HEADER_SIZE + cell_num * leaf_cell_size(schema); }
U32Ref BTree::leaf_node_key(const TableSchema& schema, std::uint8_t* node, std::uint32_t cell_num) { return U32Ref(leaf_node_cell(schema, node, cell_num)); }
std::uint32_t BTree::leaf_node_key(const TableSchema& schema, const std::uint8_t* node, std::uint32_t cell_num) const { std::uint32_t v; std::memcpy(&v, leaf_node_cell(schema, node, cell_num), sizeof(v)); return v; }
std::uint8_t* BTree::leaf_node_value(const TableSchema& schema, std::uint8_t* node, std::uint32_t cell_num) { return leaf_node_cell(schema, node, cell_num) + LEAF_NODE_KEY_SIZE; }
const std::uint8_t* BTree::leaf_node_value(const TableSchema& schema, const std::uint8_t* node, std::uint32_t cell_num) const { return leaf_node_cell(schema, node, cell_num) + LEAF_NODE_KEY_SIZE; }
U32Ref BTree::internal_node_num_keys(std::uint8_t* node) { return u32_at(node, INTERNAL_NODE_NUM_KEYS_OFFSET); }
std::uint32_t BTree::internal_node_num_keys(const std::uint8_t* node) const { return u32_at_const(node, INTERNAL_NODE_NUM_KEYS_OFFSET); }
U32Ref BTree::internal_node_right_child(std::uint8_t* node) { return u32_at(node, INTERNAL_NODE_RIGHT_CHILD_OFFSET); }
std::uint32_t BTree::internal_node_right_child(const std::uint8_t* node) const { return u32_at_const(node, INTERNAL_NODE_RIGHT_CHILD_OFFSET); }
std::uint8_t* BTree::internal_node_cell(std::uint8_t* node, std::uint32_t cell_num) { return node + INTERNAL_NODE_HEADER_SIZE + cell_num * INTERNAL_NODE_CELL_SIZE; }
const std::uint8_t* BTree::internal_node_cell(const std::uint8_t* node, std::uint32_t cell_num) const { return node + INTERNAL_NODE_HEADER_SIZE + cell_num * INTERNAL_NODE_CELL_SIZE; }
U32Ref BTree::internal_node_child(std::uint8_t* node, std::uint32_t child_num) {
    std::uint32_t num_keys = internal_node_num_keys(node);
    if (child_num > num_keys) throw RuntimeError("internal child index out of range");
    if (child_num == num_keys) return internal_node_right_child(node);
    return U32Ref(internal_node_cell(node, child_num));
}
std::uint32_t BTree::internal_node_child(const std::uint8_t* node, std::uint32_t child_num) const {
    std::uint32_t num_keys = internal_node_num_keys(node);
    if (child_num > num_keys) throw RuntimeError("internal child index out of range");
    if (child_num == num_keys) return internal_node_right_child(node);
    { std::uint32_t v; std::memcpy(&v, internal_node_cell(node, child_num), sizeof(v)); return v; }
}
U32Ref BTree::internal_node_key(std::uint8_t* node, std::uint32_t key_num) { return U32Ref(internal_node_cell(node, key_num) + INTERNAL_NODE_CHILD_SIZE); }
std::uint32_t BTree::internal_node_key(const std::uint8_t* node, std::uint32_t key_num) const { std::uint32_t v; std::memcpy(&v, internal_node_cell(node, key_num) + INTERNAL_NODE_CHILD_SIZE, sizeof(v)); return v; }
void BTree::initialize_leaf_node(std::uint8_t* node) {
    std::memset(node, 0, PAGE_SIZE);
    set_node_type(node, NodeType::Leaf);
    set_node_root(node, false);
    leaf_node_num_cells(node) = 0;
    leaf_node_next_leaf(node) = 0;
    node_parent(node) = 0;
}
void BTree::initialize_internal_node(std::uint8_t* node) {
    std::memset(node, 0, PAGE_SIZE);
    set_node_type(node, NodeType::Internal);
    set_node_root(node, false);
    internal_node_num_keys(node) = 0;
    internal_node_right_child(node) = INVALID_PAGE_NUM;
    node_parent(node) = 0;
}
void BTree::initialize_table_root(TableSchema& schema) {
    std::uint8_t* root = pager_.get_page(schema.root_page);
    initialize_leaf_node(root);
    set_node_root(root, true);
    pager_.mark_dirty(schema.root_page);
}
std::uint32_t BTree::get_node_max_key(const TableSchema& schema, std::uint8_t* node) {
    if (get_node_type(node) == NodeType::Leaf) {
        std::uint32_t n = leaf_node_num_cells(node);
        if (n == 0) return 0;
        return leaf_node_key(schema, node, n - 1);
    }
    std::uint32_t right = internal_node_right_child(node);
    if (right == INVALID_PAGE_NUM) return 0;
    return get_node_max_key(schema, pager_.get_page(right));
}
std::uint32_t BTree::get_node_max_key_const(const TableSchema& schema, const std::uint8_t* node) const {
    if (get_node_type(node) == NodeType::Leaf) {
        std::uint32_t n = leaf_node_num_cells(node);
        if (n == 0) return 0;
        return leaf_node_key(schema, node, n - 1);
    }
    std::uint32_t right = internal_node_right_child(node);
    if (right == INVALID_PAGE_NUM) return 0;
    return get_node_max_key_const(schema, pager_.get_page(right));
}
Cursor BTree::leaf_node_find(const TableSchema& schema, std::uint32_t page_num, std::uint32_t key) {
    std::uint8_t* node = pager_.get_page(page_num);
    std::uint32_t num_cells = leaf_node_num_cells(node);
    std::uint32_t lo = 0, hi = num_cells;
    while (lo != hi) {
        std::uint32_t mid = (lo + hi) / 2;
        std::uint32_t k = leaf_node_key(schema, node, mid);
        if (key == k) return Cursor(this, &schema, page_num, mid, false);
        if (key < k) hi = mid;
        else lo = mid + 1;
    }
    return Cursor(this, &schema, page_num, lo, false);
}
std::uint32_t BTree::internal_node_find_child(const std::uint8_t* node, std::uint32_t key) const {
    std::uint32_t num_keys = internal_node_num_keys(node);
    std::uint32_t lo = 0, hi = num_keys;
    while (lo != hi) {
        std::uint32_t mid = (lo + hi) / 2;
        if (internal_node_key(node, mid) >= key) hi = mid;
        else lo = mid + 1;
    }
    return lo;
}
Cursor BTree::internal_node_find(const TableSchema& schema, std::uint32_t page_num, std::uint32_t key) {
    std::uint8_t* node = pager_.get_page(page_num);
    std::uint32_t child_index = internal_node_find_child(node, key);
    std::uint32_t child_page = internal_node_child(node, child_index);
    std::uint8_t* child = pager_.get_page(child_page);
    if (get_node_type(child) == NodeType::Leaf) return leaf_node_find(schema, child_page, key);
    return internal_node_find(schema, child_page, key);
}
Cursor BTree::find(const TableSchema& schema, std::uint32_t key) {
    Cursor c = start(schema);
    while (!c.end()) {
        std::uint32_t k = c.key();
        if (k >= key) return c;
        c.advance();
    }
    return c;
}
Cursor BTree::start(const TableSchema& schema) {
    std::uint32_t page = schema.root_page;
    std::uint8_t* node = pager_.get_page(page);
    while (get_node_type(node) == NodeType::Internal) {
        page = internal_node_child(node, 0);
        node = pager_.get_page(page);
    }
    bool empty = leaf_node_num_cells(node) == 0;
    return Cursor(this, &schema, page, 0, empty);
}
bool BTree::exists(const TableSchema& schema, std::uint32_t key) {
    Cursor c = find(schema, key);
    if (c.end()) return false;
    std::uint8_t* node = pager_.get_page(c.page_num());
    return c.cell_num() < leaf_node_num_cells(node) && leaf_node_key(schema, node, c.cell_num()) == key;
}
bool BTree::get(const TableSchema& schema, std::uint32_t key, RowBytes& out) {
    Cursor c = find(schema, key);
    if (c.end()) return false;
    std::uint8_t* node = pager_.get_page(c.page_num());
    if (c.cell_num() >= leaf_node_num_cells(node) || leaf_node_key(schema, node, c.cell_num()) != key) return false;
    out.assign(leaf_node_value(schema, node, c.cell_num()), leaf_node_value(schema, node, c.cell_num()) + schema.row_size);
    return true;
}
void BTree::update_internal_node_key(std::uint8_t* node, std::uint32_t old_key, std::uint32_t new_key) {
    std::uint32_t idx = internal_node_find_child(node, old_key);
    if (idx >= internal_node_num_keys(node)) return;
    internal_node_key(node, idx) = new_key;
}
void BTree::create_new_root(const TableSchema& schema, std::uint32_t right_child_page_num) {
    std::uint8_t* root = pager_.get_page(schema.root_page);
    std::uint8_t* right_child = pager_.get_page(right_child_page_num);
    std::uint32_t left_child_page_num = catalog_.allocate_page();
    std::uint8_t* left_child = pager_.get_page(left_child_page_num);
    if (get_node_type(root) == NodeType::Internal) {
        initialize_internal_node(right_child);
        initialize_internal_node(left_child);
    }
    std::memcpy(left_child, root, PAGE_SIZE);
    set_node_root(left_child, false);
    if (get_node_type(left_child) == NodeType::Internal) {
        for (std::uint32_t i = 0; i < internal_node_num_keys(left_child); ++i) {
            std::uint8_t* gc = pager_.get_page(internal_node_child(left_child, i));
            node_parent(gc) = left_child_page_num;
            pager_.mark_dirty(internal_node_child(left_child, i));
        }
        std::uint8_t* gc_right = pager_.get_page(internal_node_right_child(left_child));
        node_parent(gc_right) = left_child_page_num;
        pager_.mark_dirty(internal_node_right_child(left_child));
    }
    initialize_internal_node(root);
    set_node_root(root, true);
    internal_node_num_keys(root) = 1;
    internal_node_child(root, 0) = left_child_page_num;
    internal_node_key(root, 0) = get_node_max_key(schema, left_child);
    internal_node_right_child(root) = right_child_page_num;
    node_parent(left_child) = schema.root_page;
    node_parent(right_child) = schema.root_page;
    pager_.mark_dirty(schema.root_page);
    pager_.mark_dirty(left_child_page_num);
    pager_.mark_dirty(right_child_page_num);
}
void BTree::internal_node_insert(const TableSchema& schema, std::uint32_t parent_page_num, std::uint32_t child_page_num) {
    std::uint8_t* parent = pager_.get_page(parent_page_num);
    std::uint8_t* child = pager_.get_page(child_page_num);
    std::uint32_t child_max_key = get_node_max_key(schema, child);
    std::uint32_t index = internal_node_find_child(parent, child_max_key);
    std::uint32_t original_num_keys = internal_node_num_keys(parent);
    if (original_num_keys >= INTERNAL_NODE_MAX_CELLS) {
        internal_node_split_and_insert(schema, parent_page_num, child_page_num);
        return;
    }
    std::uint32_t right_child_page_num = internal_node_right_child(parent);
    if (right_child_page_num == INVALID_PAGE_NUM) {
        internal_node_right_child(parent) = child_page_num;
        node_parent(child) = parent_page_num;
        pager_.mark_dirty(parent_page_num);
        pager_.mark_dirty(child_page_num);
        return;
    }
    std::uint8_t* right_child = pager_.get_page(right_child_page_num);
    internal_node_num_keys(parent) = original_num_keys + 1;
    if (child_max_key > get_node_max_key(schema, right_child)) {
        internal_node_child(parent, original_num_keys) = right_child_page_num;
        internal_node_key(parent, original_num_keys) = get_node_max_key(schema, right_child);
        internal_node_right_child(parent) = child_page_num;
    } else {
        for (std::uint32_t i = original_num_keys; i > index; --i) std::memcpy(internal_node_cell(parent, i), internal_node_cell(parent, i - 1), INTERNAL_NODE_CELL_SIZE);
        internal_node_child(parent, index) = child_page_num;
        internal_node_key(parent, index) = child_max_key;
    }
    node_parent(child) = parent_page_num;
    pager_.mark_dirty(parent_page_num);
    pager_.mark_dirty(child_page_num);
}
void BTree::internal_node_split_and_insert(const TableSchema& schema, std::uint32_t parent_page_num, std::uint32_t child_page_num) {
    std::uint32_t old_page_num = parent_page_num;
    std::uint8_t* old_node = pager_.get_page(parent_page_num);
    std::uint32_t old_max = get_node_max_key(schema, old_node);
    std::uint8_t* child = pager_.get_page(child_page_num);
    std::uint32_t child_max = get_node_max_key(schema, child);
    std::uint32_t new_page_num = catalog_.allocate_page();
    bool splitting_root = is_node_root(old_node);
    std::uint8_t* parent = nullptr;
    std::uint8_t* new_node = nullptr;
    if (splitting_root) {
        create_new_root(schema, new_page_num);
        parent = pager_.get_page(schema.root_page);
        old_page_num = internal_node_child(parent, 0);
        old_node = pager_.get_page(old_page_num);
        new_node = pager_.get_page(new_page_num);
    } else {
        parent = pager_.get_page(node_parent(old_node));
        new_node = pager_.get_page(new_page_num);
        initialize_internal_node(new_node);
    }
    std::uint32_t old_num_keys = internal_node_num_keys(old_node);
    std::uint32_t cur_page_num = internal_node_right_child(old_node);
    std::uint8_t* cur = pager_.get_page(cur_page_num);
    internal_node_insert(schema, new_page_num, cur_page_num);
    node_parent(cur) = new_page_num;
    internal_node_right_child(old_node) = INVALID_PAGE_NUM;
    for (std::int32_t i = static_cast<std::int32_t>(INTERNAL_NODE_MAX_CELLS) - 1; i > static_cast<std::int32_t>(INTERNAL_NODE_MAX_CELLS / 2); --i) {
        cur_page_num = internal_node_child(old_node, static_cast<std::uint32_t>(i));
        cur = pager_.get_page(cur_page_num);
        internal_node_insert(schema, new_page_num, cur_page_num);
        node_parent(cur) = new_page_num;
        --old_num_keys; internal_node_num_keys(old_node) = old_num_keys;
    }
    internal_node_right_child(old_node) = internal_node_child(old_node, old_num_keys - 1);
    --old_num_keys; internal_node_num_keys(old_node) = old_num_keys;
    std::uint32_t max_after_split = get_node_max_key(schema, old_node);
    std::uint32_t destination_page_num = (child_max < max_after_split) ? old_page_num : new_page_num;
    internal_node_insert(schema, destination_page_num, child_page_num);
    node_parent(child) = destination_page_num;
    update_internal_node_key(parent, old_max, get_node_max_key(schema, old_node));
    if (!splitting_root) {
        internal_node_insert(schema, node_parent(old_node), new_page_num);
        node_parent(new_node) = node_parent(old_node);
    }
    pager_.mark_dirty(old_page_num);
    pager_.mark_dirty(new_page_num);
    pager_.mark_dirty(child_page_num);
    pager_.mark_dirty(splitting_root ? schema.root_page : node_parent(old_node));
}
void BTree::leaf_node_split_and_insert(Cursor& cursor, std::uint32_t key, const RowBytes& value) {
    std::uint8_t* old_node = pager_.get_page(cursor.page_num());
    std::uint32_t old_max = get_node_max_key(*cursor.schema_, old_node);
    std::uint32_t new_page_num = catalog_.allocate_page();
    std::uint8_t* new_node = pager_.get_page(new_page_num);
    initialize_leaf_node(new_node);
    node_parent(new_node) = node_parent(old_node);
    leaf_node_next_leaf(new_node) = leaf_node_next_leaf(old_node);
    leaf_node_next_leaf(old_node) = new_page_num;
    std::uint32_t max_cells = leaf_max_cells(*cursor.schema_);
    std::uint32_t right_split_count = (max_cells + 1) / 2;
    std::uint32_t left_split_count = (max_cells + 1) - right_split_count;
    for (std::int32_t i = static_cast<std::int32_t>(max_cells); i >= 0; --i) {
        bool goes_right = i >= static_cast<std::int32_t>(left_split_count);
        std::uint8_t* dest_node = goes_right ? new_node : old_node;
        std::uint32_t index = goes_right ? static_cast<std::uint32_t>(i) - left_split_count : static_cast<std::uint32_t>(i);
        std::uint8_t* dest = leaf_node_cell(*cursor.schema_, dest_node, index);
        if (i == static_cast<std::int32_t>(cursor.cell_num())) {
            leaf_node_key(*cursor.schema_, dest_node, index) = key;
            std::memcpy(leaf_node_value(*cursor.schema_, dest_node, index), value.data(), cursor.schema_->row_size);
        } else if (i > static_cast<std::int32_t>(cursor.cell_num())) {
            std::memcpy(dest, leaf_node_cell(*cursor.schema_, old_node, static_cast<std::uint32_t>(i - 1)), leaf_cell_size(*cursor.schema_));
        } else {
            std::memcpy(dest, leaf_node_cell(*cursor.schema_, old_node, static_cast<std::uint32_t>(i)), leaf_cell_size(*cursor.schema_));
        }
    }
    leaf_node_num_cells(old_node) = left_split_count;
    leaf_node_num_cells(new_node) = right_split_count;
    if (is_node_root(old_node)) {
        create_new_root(*cursor.schema_, new_page_num);
        return;
    }
    std::uint32_t parent_page_num = node_parent(old_node);
    std::uint32_t new_max = get_node_max_key(*cursor.schema_, old_node);
    std::uint8_t* parent = pager_.get_page(parent_page_num);
    update_internal_node_key(parent, old_max, new_max);
    internal_node_insert(*cursor.schema_, parent_page_num, new_page_num);
    pager_.mark_dirty(cursor.page_num());
    pager_.mark_dirty(new_page_num);
    pager_.mark_dirty(parent_page_num);
}
void BTree::leaf_node_insert(Cursor& cursor, std::uint32_t key, const RowBytes& value) {
    std::uint8_t* node = pager_.get_page(cursor.page_num());
    std::uint32_t num_cells = leaf_node_num_cells(node);
    if (num_cells >= leaf_max_cells(*cursor.schema_)) {
        leaf_node_split_and_insert(cursor, key, value);
        return;
    }
    if (cursor.cell_num() < num_cells) {
        for (std::uint32_t i = num_cells; i > cursor.cell_num(); --i) std::memcpy(leaf_node_cell(*cursor.schema_, node, i), leaf_node_cell(*cursor.schema_, node, i - 1), leaf_cell_size(*cursor.schema_));
    }
    leaf_node_num_cells(node) = num_cells + 1;
    leaf_node_key(*cursor.schema_, node, cursor.cell_num()) = key;
    std::memcpy(leaf_node_value(*cursor.schema_, node, cursor.cell_num()), value.data(), cursor.schema_->row_size);
    pager_.mark_dirty(cursor.page_num());
}
void BTree::insert(const TableSchema& schema, std::uint32_t key, const RowBytes& row) {
    if (row.size() != schema.row_size) throw RuntimeError("BTree insert row size mismatch");
    Cursor c = find(schema, key);
    std::uint8_t* node = pager_.get_page(c.page_num());
    if (c.cell_num() < leaf_node_num_cells(node) && leaf_node_key(schema, node, c.cell_num()) == key) throw RuntimeError("duplicate primary key");
    leaf_node_insert(c, key, row);
}
void BTree::leaf_node_update(const TableSchema& schema, Cursor& cursor, const RowBytes& value) {
    std::uint8_t* node = pager_.get_page(cursor.page_num());
    if (cursor.cell_num() >= leaf_node_num_cells(node)) throw RuntimeError("update cursor out of range");
    std::memcpy(leaf_node_value(schema, node, cursor.cell_num()), value.data(), schema.row_size);
    pager_.mark_dirty(cursor.page_num());
}
bool BTree::update(const TableSchema& schema, std::uint32_t key, const RowBytes& row) {
    Cursor c = find(schema, key);
    std::uint8_t* node = pager_.get_page(c.page_num());
    if (c.cell_num() >= leaf_node_num_cells(node) || leaf_node_key(schema, node, c.cell_num()) != key) return false;
    leaf_node_update(schema, c, row);
    return true;
}
bool BTree::leaf_node_delete(const TableSchema& schema, Cursor& cursor) {
    std::uint8_t* node = pager_.get_page(cursor.page_num());
    std::uint32_t num_cells = leaf_node_num_cells(node);
    if (cursor.cell_num() >= num_cells) return false;
    for (std::uint32_t i = cursor.cell_num(); i + 1 < num_cells; ++i) std::memcpy(leaf_node_cell(schema, node, i), leaf_node_cell(schema, node, i + 1), leaf_cell_size(schema));
    leaf_node_num_cells(node) = num_cells - 1;
    pager_.mark_dirty(cursor.page_num());
    return true;
}
bool BTree::erase(const TableSchema& schema, std::uint32_t key) {
    Cursor c = find(schema, key);
    std::uint8_t* node = pager_.get_page(c.page_num());
    if (c.cell_num() >= leaf_node_num_cells(node) || leaf_node_key(schema, node, c.cell_num()) != key) return false;
    return leaf_node_delete(schema, c);
}
void BTree::for_each(const TableSchema& schema, const std::function<void(std::uint32_t,const RowBytes&)>& fn) {
    Cursor c = start(schema);
    while (!c.end()) {
        fn(c.key(), c.value());
        c.advance();
    }
}
std::vector<RowBytes> BTree::scan_all(const TableSchema& schema) {
    std::vector<RowBytes> rows;
    for_each(schema, [&](std::uint32_t, const RowBytes& rb){ rows.push_back(rb); });
    return rows;
}
void BTree::print_tree_rec(const TableSchema& schema, std::uint32_t page_num, std::uint32_t indent, std::string& out) {
    std::uint8_t* node = pager_.get_page(page_num);
    out.append(indent * 2, ' ');
    if (get_node_type(node) == NodeType::Leaf) {
        std::uint32_t n = leaf_node_num_cells(node);
        out += "- leaf (page " + std::to_string(page_num) + ", size " + std::to_string(n) + ")\n";
        for (std::uint32_t i = 0; i < n; ++i) {
            out.append((indent + 1) * 2, ' ');
            out += "- " + std::to_string(leaf_node_key(schema, node, i)) + "\n";
        }
    } else {
        std::uint32_t n = internal_node_num_keys(node);
        out += "- internal (page " + std::to_string(page_num) + ", size " + std::to_string(n) + ")\n";
        for (std::uint32_t i = 0; i < n; ++i) {
            print_tree_rec(schema, internal_node_child(node, i), indent + 1, out);
            out.append((indent + 1) * 2, ' ');
            out += "- key " + std::to_string(internal_node_key(node, i)) + "\n";
        }
        if (internal_node_right_child(node) != INVALID_PAGE_NUM) print_tree_rec(schema, internal_node_right_child(node), indent + 1, out);
    }
}
std::string BTree::print_tree(const TableSchema& schema) { std::string out; print_tree_rec(schema, schema.root_page, 0, out); return out; }
std::string BTree::constants_for(const TableSchema& schema) const {
    std::ostringstream os;
    os << "PAGE_SIZE: " << PAGE_SIZE << '\n';
    os << "COMMON_NODE_HEADER_SIZE: " << COMMON_NODE_HEADER_SIZE << '\n';
    os << "LEAF_NODE_HEADER_SIZE: " << LEAF_NODE_HEADER_SIZE << '\n';
    os << "LEAF_NODE_CELL_SIZE: " << leaf_cell_size(schema) << '\n';
    os << "LEAF_NODE_SPACE_FOR_CELLS: " << (PAGE_SIZE - LEAF_NODE_HEADER_SIZE) << '\n';
    os << "LEAF_NODE_MAX_CELLS: " << leaf_max_cells(schema) << '\n';
    os << "INTERNAL_NODE_MAX_CELLS: " << INTERNAL_NODE_MAX_CELLS << '\n';
    return os.str();
}
Cursor::Cursor(BTree* tree, const TableSchema* schema, std::uint32_t page_num, std::uint32_t cell_num, bool end) : tree_(tree), schema_(schema), page_num_(page_num), cell_num_(cell_num), end_(end) {}
bool Cursor::end() const { return end_; }
std::uint32_t Cursor::page_num() const { return page_num_; }
std::uint32_t Cursor::cell_num() const { return cell_num_; }
void Cursor::set_position(std::uint32_t page, std::uint32_t cell) { page_num_ = page; cell_num_ = cell; end_ = false; }
std::uint32_t Cursor::key() const {
    if (end_ || !tree_ || !schema_) throw RuntimeError("cursor at end");
    std::uint8_t* node = tree_->pager_.get_page(page_num_);
    return tree_->leaf_node_key(*schema_, node, cell_num_);
}
RowBytes Cursor::value() const {
    if (end_ || !tree_ || !schema_) throw RuntimeError("cursor at end");
    std::uint8_t* node = tree_->pager_.get_page(page_num_);
    const std::uint8_t* ptr = tree_->leaf_node_value(*schema_, node, cell_num_);
    return RowBytes(ptr, ptr + schema_->row_size);
}
void Cursor::advance() {
    if (end_ || !tree_ || !schema_) return;
    std::uint8_t* node = tree_->pager_.get_page(page_num_);
    cell_num_ += 1;
    if (cell_num_ >= tree_->leaf_node_num_cells(node)) {
        std::uint32_t next = tree_->leaf_node_next_leaf(node);
        if (next == 0) end_ = true;
        else { page_num_ = next; cell_num_ = 0; std::uint8_t* n = tree_->pager_.get_page(page_num_); if (tree_->leaf_node_num_cells(n) == 0) advance(); }
    }
}
}
