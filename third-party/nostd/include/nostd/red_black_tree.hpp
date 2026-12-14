#pragma once

#include <nostd/algorithm.hpp>
#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/checked.hpp>
#include <nostd/format.hpp>
#include <nostd/hash.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/meta.hpp>
#include <nostd/panic.hpp>
#include <nostd/sort.hpp>
#include <nostd/types.hpp>

namespace nostd {

// Black is the zero value, so the sentinel at slot 0 is black without being written.
enum class Red_Black_Color : u8 {
    BLACK,
    RED,
};

// Balanced search tree of unique values. Slot 0 is the nil sentinel and a node
// handle of 0 means "none". Ordering uses `less`, or `<` when it is omitted.
// The same `less` has to be used for every call on one tree. format_one, hash,
// and operator== walk in order, so shape does not matter. min and max are the
// in-order ends of that order.
template <Is_Trivial_Value T>
struct Red_Black_Tree_Node {
    T value               = {};
    u32 left              = 0;
    u32 right             = 0;
    u32 parent            = 0;
    Red_Black_Color color = Red_Black_Color::BLACK;
};

template <Is_Trivial_Value T>
struct Red_Black_Tree {
    Array<Red_Black_Tree_Node<T>> nodes;
    usize size    = 0;
    u32 root      = 0;
    u32 free_head = 0;
};

struct Red_Black_Tree_Insert {
    u32 node      = 0;
    bool inserted = false;
};

template <Is_Trivial_Value T>
struct Red_Black_Tree_Iterator {
    const Red_Black_Tree<T> *tree = nullptr;
    u32 index                     = 0;
};

namespace detail {

struct Red_Black_Less_Than {
    template <typename T>
    [[nodiscard]] constexpr bool operator()(const T &left, const T &right) const noexcept {
        return left < right;
    }
};

template <Is_Trivial_Value T>
[[nodiscard]] constexpr Red_Black_Color get_color(const Red_Black_Tree<T> &tree, u32 node) noexcept {
    if (node == 0) return Red_Black_Color::BLACK;
    return tree.nodes.data[node].color;
}

template <Is_Trivial_Value T>
constexpr void rotate_left(Red_Black_Tree<T> *tree, u32 node) noexcept {
    Red_Black_Tree_Node<T> *nodes = tree->nodes.data;
    const u32 right               = nodes[node].right;
    NOSTD_ASSERT(right != 0, "Red-black rotation requires a child!");
    if (right == 0) [[unlikely]] {
        NOSTD_PANIC("Red-black rotation requires a child!");
    }

    const u32 right_left = nodes[right].left;
    nodes[node].right    = right_left;
    if (right_left != 0) nodes[right_left].parent = node;

    const u32 parent    = nodes[node].parent;
    nodes[right].parent = parent;
    if (parent == 0) tree->root = right;
    else if (nodes[parent].left == node) nodes[parent].left = right;
    else nodes[parent].right = right;

    nodes[right].left  = node;
    nodes[node].parent = right;
}

template <Is_Trivial_Value T>
constexpr void rotate_right(Red_Black_Tree<T> *tree, u32 node) noexcept {
    Red_Black_Tree_Node<T> *nodes = tree->nodes.data;
    const u32 left                = nodes[node].left;
    NOSTD_ASSERT(left != 0, "Red-black rotation requires a child!");
    if (left == 0) [[unlikely]] {
        NOSTD_PANIC("Red-black rotation requires a child!");
    }

    const u32 left_right = nodes[left].right;
    nodes[node].left     = left_right;
    if (left_right != 0) nodes[left_right].parent = node;

    const u32 parent   = nodes[node].parent;
    nodes[left].parent = parent;
    if (parent == 0)                      tree->root = left;
    else if (nodes[parent].right == node) nodes[parent].right = left;
    else                                  nodes[parent].left = left;

    nodes[left].right  = node;
    nodes[node].parent = left;
}

template <Is_Trivial_Value T>
constexpr void insert_fixup(Red_Black_Tree<T> *tree, u32 node) noexcept {
    usize steps = 0;
    while (get_color(*tree, tree->nodes.data[node].parent) == Red_Black_Color::RED) {
        steps += 1;
        if (steps > tree->nodes.size) [[unlikely]] {
            NOSTD_PANIC("Red-black insert did not finish!");
        }

        Red_Black_Tree_Node<T> *nodes = tree->nodes.data;
        const u32 parent              = nodes[node].parent;
        const u32 grand               = nodes[parent].parent;
        if (grand == 0) break;

        if (parent == nodes[grand].left) {
            const u32 uncle = nodes[grand].right;
            if (get_color(*tree, uncle) == Red_Black_Color::RED) {
                nodes[parent].color = Red_Black_Color::BLACK;
                nodes[uncle].color  = Red_Black_Color::BLACK;
                nodes[grand].color  = Red_Black_Color::RED;
                node                = grand;
            } else {
                if (node == nodes[parent].right) {
                    node = parent;
                    rotate_left(tree, node);
                    nodes = tree->nodes.data;
                }
                const u32 fixed_parent    = nodes[node].parent;
                const u32 fixed_grand     = nodes[fixed_parent].parent;
                nodes[fixed_parent].color = Red_Black_Color::BLACK;
                nodes[fixed_grand].color  = Red_Black_Color::RED;
                rotate_right(tree, fixed_grand);
            }
        } else {
            const u32 uncle = nodes[grand].left;
            if (get_color(*tree, uncle) == Red_Black_Color::RED) {
                nodes[parent].color = Red_Black_Color::BLACK;
                nodes[uncle].color  = Red_Black_Color::BLACK;
                nodes[grand].color  = Red_Black_Color::RED;
                node                = grand;
            } else {
                if (node == nodes[parent].left) {
                    node = parent;
                    rotate_right(tree, node);
                    nodes = tree->nodes.data;
                }
                const u32 fixed_parent    = nodes[node].parent;
                const u32 fixed_grand     = nodes[fixed_parent].parent;
                nodes[fixed_parent].color = Red_Black_Color::BLACK;
                nodes[fixed_grand].color  = Red_Black_Color::RED;
                rotate_left(tree, fixed_grand);
            }
        }
    }
    if (tree->root != 0) tree->nodes.data[tree->root].color = Red_Black_Color::BLACK;
}

template <Is_Trivial_Value T>
constexpr void delete_fixup(Red_Black_Tree<T> *tree, u32 node) noexcept {
    usize steps = 0;
    while (node != tree->root && get_color(*tree, node) == Red_Black_Color::BLACK) {
        steps += 1;
        if (steps > tree->nodes.size) [[unlikely]] {
            NOSTD_PANIC("Red-black delete did not finish!");
        }

        Red_Black_Tree_Node<T> *nodes = tree->nodes.data;
        const u32 parent              = nodes[node].parent;
        if (node == nodes[parent].left) {
            u32 sibling = nodes[parent].right;
            if (sibling != 0 && nodes[sibling].color == Red_Black_Color::RED) {
                nodes[sibling].color = Red_Black_Color::BLACK;
                nodes[parent].color  = Red_Black_Color::RED;
                rotate_left(tree, parent);
                nodes   = tree->nodes.data;
                sibling = nodes[nodes[node].parent].right;
            }
            if (sibling == 0 ||
                (get_color(*tree, nodes[sibling].left) == Red_Black_Color::BLACK &&
                    get_color(*tree, nodes[sibling].right) == Red_Black_Color::BLACK)) {
                if (sibling != 0) nodes[sibling].color = Red_Black_Color::RED;
                node = nodes[node].parent;
            } else {
                if (get_color(*tree, nodes[sibling].right) == Red_Black_Color::BLACK) {
                    nodes[nodes[sibling].left].color = Red_Black_Color::BLACK;
                    nodes[sibling].color             = Red_Black_Color::RED;
                    rotate_right(tree, sibling);
                    nodes   = tree->nodes.data;
                    sibling = nodes[nodes[node].parent].right;
                }
                const u32 node_parent             = nodes[node].parent;
                nodes[sibling].color              = nodes[node_parent].color;
                nodes[node_parent].color          = Red_Black_Color::BLACK;
                nodes[nodes[sibling].right].color = Red_Black_Color::BLACK;
                rotate_left(tree, node_parent);
                node = tree->root;
            }
        } else {
            u32 sibling = nodes[parent].left;
            if (sibling != 0 && nodes[sibling].color == Red_Black_Color::RED) {
                nodes[sibling].color = Red_Black_Color::BLACK;
                nodes[parent].color  = Red_Black_Color::RED;
                rotate_right(tree, parent);
                nodes   = tree->nodes.data;
                sibling = nodes[nodes[node].parent].left;
            }
            if (sibling == 0 ||
                (get_color(*tree, nodes[sibling].left) == Red_Black_Color::BLACK &&
                    get_color(*tree, nodes[sibling].right) == Red_Black_Color::BLACK)) {
                if (sibling != 0) nodes[sibling].color = Red_Black_Color::RED;
                node = nodes[node].parent;
            } else {
                if (get_color(*tree, nodes[sibling].left) == Red_Black_Color::BLACK) {
                    nodes[nodes[sibling].right].color = Red_Black_Color::BLACK;
                    nodes[sibling].color              = Red_Black_Color::RED;
                    rotate_left(tree, sibling);
                    nodes   = tree->nodes.data;
                    sibling = nodes[nodes[node].parent].left;
                }
                const u32 node_parent            = nodes[node].parent;
                nodes[sibling].color             = nodes[node_parent].color;
                nodes[node_parent].color         = Red_Black_Color::BLACK;
                nodes[nodes[sibling].left].color = Red_Black_Color::BLACK;
                rotate_right(tree, node_parent);
                node = tree->root;
            }
        }
    }
    if (tree->nodes.size != 0) tree->nodes.data[node].color = Red_Black_Color::BLACK;
}

template <Is_Trivial_Value T>
constexpr void reset_sentinel(Red_Black_Tree<T> *tree) noexcept {
    if (tree->nodes.size == 0) return;
    Red_Black_Tree_Node<T> *sentinel = &tree->nodes.data[0];
    sentinel->left                   = 0;
    sentinel->right                  = 0;
    sentinel->parent                 = 0;
    sentinel->color                  = Red_Black_Color::BLACK;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr u32 acquire(Red_Black_Tree<T> *tree) noexcept {
    if (tree->free_head != 0) {
        const u32 index = tree->free_head;
        tree->free_head = tree->nodes.data[index].left;
        tree->nodes.data[index].left   = 0;
        tree->nodes.data[index].right  = 0;
        tree->nodes.data[index].parent = 0;
        tree->nodes.data[index].color  = Red_Black_Color::BLACK;
        return index;
    }

    if (tree->nodes.size == 0) {
        Red_Black_Tree_Node<T> sentinel;
        append(&tree->nodes, sentinel);
    }
    if (tree->nodes.size > U32_MAX) [[unlikely]] {
        NOSTD_ASSERT(false, "Red-black tree node index exceeds u32 (size: %)!", tree->nodes.size);
        NOSTD_PANIC("Red-black tree node index exceeds u32!");
    }

    Red_Black_Tree_Node<T> node;
    append(&tree->nodes, node);
    return static_cast<u32>(tree->nodes.size - 1);
}

template <Is_Trivial_Value T>
constexpr void release(Red_Black_Tree<T> *tree, u32 node) noexcept {
    Red_Black_Tree_Node<T> *nodes = tree->nodes.data;
    nodes[node].left              = tree->free_head;
    nodes[node].right             = 0;
    nodes[node].parent            = 0;
    nodes[node].color             = Red_Black_Color::BLACK;
    tree->free_head               = node;
    tree->size -= 1;
}

template <Is_Trivial_Value T>
constexpr void transplant(Red_Black_Tree<T> *tree, u32 from, u32 to) noexcept {
    Red_Black_Tree_Node<T> *nodes = tree->nodes.data;
    const u32 parent              = nodes[from].parent;
    if (parent == 0) tree->root = to;
    else if (nodes[parent].left == from) nodes[parent].left = to;
    else nodes[parent].right = to;
    nodes[to].parent = parent;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr u32 get_leftmost(const Red_Black_Tree<T> &tree, u32 node) noexcept {
    usize steps = 0;
    while (node != 0 && tree.nodes.data[node].left != 0) {
        node = tree.nodes.data[node].left;
        steps += 1;
        if (steps > tree.nodes.size) return node;
    }
    return node;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr u32 get_rightmost(const Red_Black_Tree<T> &tree, u32 node) noexcept {
    usize steps = 0;
    while (node != 0 && tree.nodes.data[node].right != 0) {
        node = tree.nodes.data[node].right;
        steps += 1;
        if (steps > tree.nodes.size) return node;
    }
    return node;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr u32 get_successor(const Red_Black_Tree<T> &tree, u32 node) noexcept {
    const Red_Black_Tree_Node<T> *nodes = tree.nodes.data;
    if (nodes[node].right != 0) return get_leftmost(tree, nodes[node].right);

    u32 current = node;
    u32 parent  = nodes[current].parent;
    usize steps = 0;
    while (parent != 0 && nodes[parent].right == current) {
        current = parent;
        parent  = nodes[current].parent;
        steps += 1;
        if (steps > tree.nodes.size) return 0;
    }
    return parent;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr u32 get_predecessor(const Red_Black_Tree<T> &tree, u32 node) noexcept {
    const Red_Black_Tree_Node<T> *nodes = tree.nodes.data;
    if (nodes[node].left != 0) return get_rightmost(tree, nodes[node].left);

    u32 current = node;
    u32 parent  = nodes[current].parent;
    usize steps = 0;
    while (parent != 0 && nodes[parent].left == current) {
        current = parent;
        parent  = nodes[current].parent;
        steps += 1;
        if (steps > tree.nodes.size) return 0;
    }
    return parent;
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
[[nodiscard]] constexpr u32 find(const Red_Black_Tree<T> &tree, const T &value, const Less &less) noexcept {
    u32 current = tree.root;
    while (current != 0) {
        const T &current_value = tree.nodes.data[current].value;
        if (less(value, current_value)) current = tree.nodes.data[current].left;
        else if (less(current_value, value)) current = tree.nodes.data[current].right;
        else return current;
    }
    return 0;
}

struct Red_Black_Check {
    bool ok            = false;
    usize black_height = 0;
};

template <Is_Trivial_Value T, typename Less>
[[nodiscard]] constexpr Red_Black_Check check(
        const Red_Black_Tree<T> &tree,
        u32 node,
        const T *low,
        bool has_low,
        const T *high,
        bool has_high,
        usize depth,
        usize *seen,
        const Less &less) noexcept {
    if (node == 0) return {.ok = true, .black_height = 0};
    if (node >= tree.nodes.size || depth > tree.nodes.size) return {};

    *seen += 1;
    if (*seen > tree.size) return {};

    const Red_Black_Tree_Node<T> &current = tree.nodes.data[node];
    if (current.left == node || current.right == node) return {};
    if (has_low && !less(*low, current.value))   return {};
    if (has_high && !less(current.value, *high)) return {};
    if (current.left != 0) {
        if (current.left >= tree.nodes.size || tree.nodes.data[current.left].parent != node) return {};
    }
    if (current.right != 0) {
        if (current.right >= tree.nodes.size || tree.nodes.data[current.right].parent != node) return {};
    }
    if (current.color == Red_Black_Color::RED) {
        if (get_color(tree, current.left) == Red_Black_Color::RED ||
            get_color(tree, current.right) == Red_Black_Color::RED) {
            return {};
        }
    }

    const Red_Black_Check left_check = check(
            tree, current.left, low, has_low, &current.value, true, depth + 1, seen, less);
    const Red_Black_Check right_check = check(
            tree, current.right, &current.value, true, high, has_high, depth + 1, seen, less);
    if (!left_check.ok || !right_check.ok || left_check.black_height != right_check.black_height) return {};

    usize height = left_check.black_height;
    if (current.color == Red_Black_Color::BLACK) height += 1;
    return {.ok = true, .black_height = height};
}

} // namespace detail

template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool is_live_node(const Red_Black_Tree<T> &tree, u32 node) noexcept;

template <Is_Trivial_Value T>
constexpr void init(Red_Black_Tree<T> *tree, usize capacity = 0, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(tree != nullptr);
    if (capacity > U32_MAX) [[unlikely]] {
        NOSTD_ASSERT(false, "Red-black tree capacity (%) exceeds u32!", capacity);
        NOSTD_PANIC("Red-black tree capacity exceeds u32!");
    }

    usize slots = 0;
    if (capacity > 0 && !try_add(&slots, capacity, usize{1})) [[unlikely]] {
        NOSTD_PANIC("Red-black tree capacity exceeds u32!");
    }
    init(&tree->nodes, slots, allocator);
    tree->size      = 0;
    tree->root      = 0;
    tree->free_head = 0;
}

template <Is_Trivial_Value T>
constexpr void init_with_allocator(Red_Black_Tree<T> *tree, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(tree != nullptr);
    init(tree, 0, allocator);
}

template <Is_Trivial_Value T>
constexpr void destroy(Red_Black_Tree<T> *tree) noexcept {
    NOSTD_ASSERT(tree != nullptr);
    destroy(&tree->nodes);
    tree->size      = 0;
    tree->root      = 0;
    tree->free_head = 0;
}

template <Is_Trivial_Value T>
constexpr void clear(Red_Black_Tree<T> *tree) noexcept {
    NOSTD_ASSERT(tree != nullptr);

    tree->size = 0;
    tree->root = 0;
    if (tree->nodes.size <= 1) {
        tree->free_head = 0;
        return;
    }

    Red_Black_Tree_Node<T> *nodes = tree->nodes.data;
    const usize last              = tree->nodes.size - 1;
    for (usize index = 1; index < last; index += 1) {
        nodes[index].left   = static_cast<u32>(index + 1);
        nodes[index].right  = 0;
        nodes[index].parent = 0;
        nodes[index].color  = Red_Black_Color::BLACK;
    }
    nodes[last].left   = 0;
    nodes[last].right  = 0;
    nodes[last].parent = 0;
    nodes[last].color  = Red_Black_Color::BLACK;
    tree->free_head    = 1;
}

template <Is_Trivial_Value T>
constexpr void reserve(Red_Black_Tree<T> *tree, usize capacity) noexcept {
    NOSTD_ASSERT(tree != nullptr);
    if (capacity == 0) return;
    if (capacity > U32_MAX) [[unlikely]] {
        NOSTD_ASSERT(false, "Red-black tree capacity (%) exceeds u32!", capacity);
        NOSTD_PANIC("Red-black tree capacity exceeds u32!");
    }

    usize slots = 0;
    if (!try_add(&slots, capacity, usize{1})) [[unlikely]] {
        NOSTD_PANIC("Red-black tree capacity exceeds u32!");
    }
    reserve(&tree->nodes, slots);
}

// Drops spare slot storage. Live and free indices stay valid.
template <Is_Trivial_Value T>
constexpr void shrink_to_fit(Red_Black_Tree<T> *tree) noexcept {
    NOSTD_ASSERT(tree != nullptr);
    shrink_to_fit(&tree->nodes);
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
[[nodiscard]] constexpr Red_Black_Tree_Insert insert(
        Red_Black_Tree<T> *tree,
        const T &value,
        const Less &less) noexcept {
    NOSTD_ASSERT(tree != nullptr);

    const T saved = value;
    if (tree->root == 0) {
        const u32 index                  = detail::acquire(tree);
        Red_Black_Tree_Node<T> *nodes    = tree->nodes.data;
        nodes[index].value               = saved;
        nodes[index].left                = 0;
        nodes[index].right               = 0;
        nodes[index].parent              = 0;
        nodes[index].color               = Red_Black_Color::BLACK;
        tree->root                       = index;
        tree->size += 1;
        return {.node = index, .inserted = true};
    }

    u32 parent     = 0;
    u32 current    = tree->root;
    bool left_side = false;
    while (current != 0) {
        parent                 = current;
        const T &current_value = tree->nodes.data[current].value;
        if (less(saved, current_value)) {
            left_side = true;
            current   = tree->nodes.data[current].left;
        } else if (less(current_value, saved)) {
            left_side = false;
            current   = tree->nodes.data[current].right;
        } else {
            return {.node = current, .inserted = false};
        }
    }

    const u32 index               = detail::acquire(tree);
    Red_Black_Tree_Node<T> *nodes = tree->nodes.data;
    nodes[index].value            = saved;
    nodes[index].left             = 0;
    nodes[index].right            = 0;
    nodes[index].parent           = parent;
    nodes[index].color            = Red_Black_Color::RED;
    if (left_side) nodes[parent].left = index;
    else nodes[parent].right = index;
    tree->size += 1;
    detail::insert_fixup(tree, index);
    return {.node = index, .inserted = true};
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr Red_Black_Tree_Insert insert(Red_Black_Tree<T> *tree, const T &value) noexcept {
    return insert(tree, value, detail::Red_Black_Less_Than{});
}

template <Is_Trivial_Value T>
constexpr void remove_node(Red_Black_Tree<T> *tree, u32 node) noexcept {
    NOSTD_ASSERT(tree != nullptr);
    NOSTD_ASSERT(is_live_node(*tree, node), "Red-black tree node (%) is not in the tree!", node);
    if (node == 0 || tree->nodes.data == nullptr || node >= tree->nodes.size) [[unlikely]] {
        NOSTD_PANIC("Red-black tree node is not in the tree!");
    }

    Red_Black_Tree_Node<T> *nodes  = tree->nodes.data;
    u32 replaced                   = node;
    Red_Black_Color replaced_color = nodes[replaced].color;
    u32 child                      = 0;
    if (nodes[node].left == 0) {
        child = nodes[node].right;
        detail::transplant(tree, node, child);
    } else if (nodes[node].right == 0) {
        child = nodes[node].left;
        detail::transplant(tree, node, child);
    } else {
        replaced       = detail::get_leftmost(*tree, nodes[node].right);
        replaced_color = nodes[replaced].color;
        child          = nodes[replaced].right;
        if (nodes[replaced].parent == node) {
            nodes[child].parent = replaced;
        } else {
            detail::transplant(tree, replaced, child);
            nodes                                = tree->nodes.data;
            nodes[replaced].right                = nodes[node].right;
            nodes[nodes[replaced].right].parent  = replaced;
        }
        detail::transplant(tree, node, replaced);
        nodes                         = tree->nodes.data;
        nodes[replaced].left          = nodes[node].left;
        nodes[nodes[replaced].left].parent = replaced;
        nodes[replaced].color         = nodes[node].color;
    }

    if (replaced_color == Red_Black_Color::BLACK) detail::delete_fixup(tree, child);
    detail::release(tree, node);
    detail::reset_sentinel(tree);
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
[[nodiscard]] constexpr bool remove(Red_Black_Tree<T> *tree, const T &value, const Less &less) noexcept {
    NOSTD_ASSERT(tree != nullptr);

    const T saved  = value;
    const u32 node = detail::find(*tree, saved, less);
    if (node == 0) return false;
    remove_node(tree, node);
    return true;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool remove(Red_Black_Tree<T> *tree, const T &value) noexcept {
    return remove(tree, value, detail::Red_Black_Less_Than{});
}

template <Is_Trivial_Value T>
constexpr Red_Black_Tree_Iterator<T> &operator++(Red_Black_Tree_Iterator<T> &iterator) noexcept {
    iterator.index = detail::get_successor(*iterator.tree, iterator.index);
    return iterator;
}

template <Is_Trivial_Value T>
constexpr Red_Black_Tree_Iterator<T> &operator--(Red_Black_Tree_Iterator<T> &iterator) noexcept {
    iterator.index = iterator.index == 0 ? detail::get_rightmost(*iterator.tree, iterator.tree->root)
                                         : detail::get_predecessor(*iterator.tree, iterator.index);
    return iterator;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr Red_Black_Tree_Iterator<T> operator++(Red_Black_Tree_Iterator<T> &iterator, int) noexcept {
    const Red_Black_Tree_Iterator<T> previous = iterator;
    ++iterator;
    return previous;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr Red_Black_Tree_Iterator<T> operator+(Red_Black_Tree_Iterator<T> iterator, ssize offset) noexcept {
    if (offset >= 0) {
        for (usize index = 0; index < static_cast<usize>(offset); index += 1) ++iterator;
    } else {
        for (usize index = 0, count = static_cast<usize>(-(offset + 1)) + 1; index < count; index += 1) --iterator;
    }
    return iterator;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr Red_Black_Tree_Iterator<T> operator-(Red_Black_Tree_Iterator<T> iterator, ssize offset) noexcept {
    if (offset >= 0) {
        for (usize index = 0; index < static_cast<usize>(offset); index += 1) --iterator;
    } else {
        for (usize index = 0, count = static_cast<usize>(-(offset + 1)) + 1; index < count; index += 1) ++iterator;
    }
    return iterator;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T &operator*(const Red_Black_Tree_Iterator<T> &iterator) noexcept {
    return iterator.tree->nodes.data[iterator.index].value;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool operator!=(
        const Red_Black_Tree_Iterator<T> &left,
        const Red_Black_Tree_Iterator<T> &right) noexcept {
    return left.index != right.index;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T &min(const Red_Black_Tree<T> &tree) noexcept {
    const u32 node = get_first(tree);
    if (node == 0) [[unlikely]] {
        NOSTD_ASSERT(false, "min() expects a non-empty range (size: %)!", tree.size);
        NOSTD_PANIC("min() expects a non-empty range!");
    }
    return *get_value(tree, node);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T &max(const Red_Black_Tree<T> &tree) noexcept {
    const u32 node = get_last(tree);
    if (node == 0) [[unlikely]] {
        NOSTD_ASSERT(false, "max() expects a non-empty range (size: %)!", tree.size);
        NOSTD_PANIC("max() expects a non-empty range!");
    }

    return *get_value(tree, node);
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr bool operator==(const Red_Black_Tree<T> &left, const Red_Black_Tree<U> &right) noexcept {
    static_assert(Is_Equal_Comparable<T, U>, "operator==() expects the element types to support ==!");
    if (left.size != right.size) return false;
    if (left.size == 0)          return true;

    u32 left_node  = detail::get_leftmost(left, left.root);
    u32 right_node = detail::get_leftmost(right, right.root);
    while (left_node != 0 && right_node != 0) {
        if (!Default_Equal{}(left.nodes.data[left_node].value, right.nodes.data[right_node].value)) return false;
        left_node  = detail::get_successor(left, left_node);
        right_node = detail::get_successor(right, right_node);
    }
    return left_node == 0 && right_node == 0;
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr bool operator!=(const Red_Black_Tree<T> &left, const Red_Black_Tree<U> &right) noexcept {
    return !(left == right);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool is_empty(const Red_Black_Tree<T> &tree) noexcept {
    return tree.size == 0;
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
[[nodiscard]] constexpr bool contains(const Red_Black_Tree<T> &tree, const T &value, const Less &less) noexcept {
    return detail::find(tree, value, less) != 0;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool contains(const Red_Black_Tree<T> &tree, const T &value) noexcept {
    return contains(tree, value, detail::Red_Black_Less_Than{});
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
[[nodiscard]] constexpr bool is_valid(const Red_Black_Tree<T> &tree, const Less &less) noexcept {
    if (tree.nodes.size == 0) return tree.size == 0 && tree.root == 0 && tree.free_head == 0;
    const auto &sentinel = tree.nodes.data[0];
    if (sentinel.color != Red_Black_Color::BLACK || sentinel.parent != 0 || sentinel.left != 0 || sentinel.right != 0) {
        return false;
    }
    if ((tree.root == 0) != (tree.size == 0)) return false;
    if (tree.root != 0) {
        if (tree.nodes.data[tree.root].parent != 0)                     return false;
        if (tree.nodes.data[tree.root].color != Red_Black_Color::BLACK) return false;
    }

    usize seen = 0;
    const detail::Red_Black_Check check = detail::check(
            tree,
            tree.root,
            static_cast<const T *>(nullptr),
            false,
            static_cast<const T *>(nullptr),
            false,
            0,
            &seen,
            less);
    if (!check.ok || seen != tree.size) return false;

    usize free_count = 0;
    u32 free_node    = tree.free_head;
    while (free_node != 0) {
        if (free_node >= tree.nodes.size) return false;
        free_count += 1;
        if (free_count > tree.nodes.size) return false;
        free_node = tree.nodes.data[free_node].left;
    }
    return free_count + tree.size + 1 == tree.nodes.size;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool is_valid(const Red_Black_Tree<T> &tree) noexcept {
    return is_valid(tree, detail::Red_Black_Less_Than{});
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool is_live_node(const Red_Black_Tree<T> &tree, u32 node) noexcept {
    if (node == 0 || tree.nodes.data == nullptr || node >= tree.nodes.size || tree.root == 0) return false;

    u32 current = detail::get_leftmost(tree, tree.root);
    usize steps = 0;
    while (current != 0 && steps <= tree.size) {
        if (current == node) return true;
        current = detail::get_successor(tree, current);
        steps += 1;
    }
    return false;
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
[[nodiscard]] constexpr u32 find_node(const Red_Black_Tree<T> &tree, const T &value, const Less &less) noexcept {
    return detail::find(tree, value, less);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr u32 find_node(const Red_Black_Tree<T> &tree, const T &value) noexcept {
    return find_node(tree, value, detail::Red_Black_Less_Than{});
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T *try_get_value(const Red_Black_Tree<T> &tree, u32 node) noexcept {
    if (!is_live_node(tree, node)) return nullptr;
    return &tree.nodes.data[node].value;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T *get_value(const Red_Black_Tree<T> &tree, u32 node) noexcept {
    NOSTD_ASSERT(is_live_node(tree, node), "Red-black tree node (%) is not in the tree!", node);
    if (node == 0 || tree.nodes.data == nullptr || node >= tree.nodes.size) [[unlikely]] {
        NOSTD_PANIC("Red-black tree node is not in the tree!");
    }
    return &tree.nodes.data[node].value;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr u32 get_first(const Red_Black_Tree<T> &tree) noexcept {
    if (tree.root == 0) return 0;
    return detail::get_leftmost(tree, tree.root);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr u32 get_last(const Red_Black_Tree<T> &tree) noexcept {
    if (tree.root == 0) return 0;
    return detail::get_rightmost(tree, tree.root);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr u32 get_next(const Red_Black_Tree<T> &tree, u32 node) noexcept {
    NOSTD_ASSERT(is_live_node(tree, node), "Red-black tree node (%) is not in the tree!", node);
    if (node == 0 || tree.nodes.data == nullptr || node >= tree.nodes.size) [[unlikely]] {
        NOSTD_PANIC("Red-black tree node is not in the tree!");
    }
    return detail::get_successor(tree, node);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr u32 get_previous(const Red_Black_Tree<T> &tree, u32 node) noexcept {
    NOSTD_ASSERT(is_live_node(tree, node), "Red-black tree node (%) is not in the tree!", node);
    if (node == 0 || tree.nodes.data == nullptr || node >= tree.nodes.size) [[unlikely]] {
        NOSTD_PANIC("Red-black tree node is not in the tree!");
    }
    return detail::get_predecessor(tree, node);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr auto begin(const Red_Black_Tree<T> &tree) noexcept -> Red_Black_Tree_Iterator<T> {
    return {.tree = &tree, .index = get_first(tree)};
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr auto end(const Red_Black_Tree<T> &tree) noexcept -> Red_Black_Tree_Iterator<T> {
    return {.tree = &tree};
}

template <Is_Character Char, Is_Trivial_Value T>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, const Red_Black_Tree<T> &value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    append(buffer, static_cast<Char>('['));
    u32 node    = value.root == 0 ? 0 : detail::get_leftmost(value, value.root);
    usize index = 0;
    while (node != 0) {
        if (index > 0) append_ascii(buffer, ", ");
        format_argument(buffer, value.nodes.data[node].value);
        node = detail::get_successor(value, node);
        index += 1;
    }
    append(buffer, static_cast<Char>(']'));
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr u64 hash(const Red_Black_Tree<T> &tree) noexcept {
    if (tree.size == 0) return hash_range(static_cast<const T *>(nullptr), 0);

    u32 node = detail::get_leftmost(tree, tree.root);
    if constexpr (Is_Character<T> || (sizeof(T) == 1 && (Is_Integer<T> || Is_Bool<T>))) {
        u64 result = FNV_64_OFFSET_BIAS;
        while (node != 0) {
            result = detail::hash_units<detail::Byte_Hash_Kind::FNV1A_64>(&tree.nodes.data[node].value, 1, result);
            node   = detail::get_successor(tree, node);
        }
        return result;
    } else {
        u64 result = knuth_hash(static_cast<u64>(tree.size));
        while (node != 0) {
            result = combine_hashes(result, hash(tree.nodes.data[node].value));
            node   = detail::get_successor(tree, node);
        }
        return result;
    }
}

} // namespace nostd
