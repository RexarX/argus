#include <nostd/mem/offset.hpp>

#include <nostd/assert.hpp>
#include <nostd/bit.hpp>
#include <nostd/checked.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/panic.hpp>
#include <nostd/types.hpp>

namespace nostd {

namespace {

struct Node {
    u32 data_offset   = 0;
    u32 size          = 0;
    u32 bin_prev      = OFFSET_NO_SPACE;
    u32 bin_next      = OFFSET_NO_SPACE;
    u32 neighbor_prev = OFFSET_NO_SPACE;
    u32 neighbor_next = OFFSET_NO_SPACE;
};

[[nodiscard]] inline u32 find_lowest_set_bit_after(u32 bit_mask, u32 start_bit) noexcept {
    if (start_bit >= 32) return OFFSET_NO_SPACE;
    const u32 bits_after = bit_mask & (~0u << start_bit);
    if (bits_after == 0) return OFFSET_NO_SPACE;
    return count_trailing_zeros(bits_after);
}

constexpr u32 MANTISSA_BITS  = 3;
constexpr u32 MANTISSA_VALUE = 1u << MANTISSA_BITS;
constexpr u32 MANTISSA_MASK  = MANTISSA_VALUE - 1;

[[nodiscard]] constexpr u32 uint_to_float_round_up(u32 size) noexcept {
    if (size < MANTISSA_VALUE) return size;

    const u32 leading_zeros      = count_leading_zeros(size);
    const u32 highest_set_bit    = 31u - leading_zeros;
    const u32 mantissa_start_bit = highest_set_bit - MANTISSA_BITS;
    u32 mantissa                 = (size >> mantissa_start_bit) & MANTISSA_MASK;
    const u32 low_bits_mask      = (1u << mantissa_start_bit) - 1u;
    if ((size & low_bits_mask) != 0) mantissa += 1;
    const u32 exponent = mantissa_start_bit + 1u;
    return (exponent << MANTISSA_BITS) + mantissa;
}

[[nodiscard]] constexpr u32 uint_to_float_round_down(u32 size) noexcept {
    if (size < MANTISSA_VALUE) return size;

    const u32 leading_zeros      = count_leading_zeros(size);
    const u32 highest_set_bit    = 31u - leading_zeros;
    const u32 mantissa_start_bit = highest_set_bit - MANTISSA_BITS;
    const u32 mantissa           = (size >> mantissa_start_bit) & MANTISSA_MASK;
    const u32 exponent           = mantissa_start_bit + 1u;
    return (exponent << MANTISSA_BITS) | mantissa;
}

[[nodiscard]] constexpr u32 float_to_uint(u32 float_value) noexcept {
    const u32 exponent = float_value >> MANTISSA_BITS;
    const u32 mantissa = float_value & MANTISSA_MASK;
    if (exponent == 0) return mantissa;
    return (mantissa | MANTISSA_VALUE) << (exponent - 1u);
}

[[nodiscard]] Node *get_nodes(Offset *offset) noexcept {
    return reinterpret_cast<Node *>(offset->storage);
}

[[nodiscard]] const Node *get_nodes(const Offset *offset) noexcept {
    return reinterpret_cast<const Node *>(offset->storage);
}

[[nodiscard]] u8 *get_used_bits(Offset *offset) noexcept {
    return offset->storage + (sizeof(Node) * offset->max_allocations);
}

[[nodiscard]] const u8 *get_used_bits(const Offset *offset) noexcept {
    return offset->storage + (sizeof(Node) * offset->max_allocations);
}

[[nodiscard]] bool is_used(const Offset *offset, u32 index) noexcept {
    return (get_used_bits(offset)[index >> 3u] & static_cast<u8>(1u << (index & 7u))) != 0;
}

void set_used(Offset *offset, u32 index, bool used) noexcept {
    u8 *byte            = &get_used_bits(offset)[index >> 3u];
    const u8 mask       = static_cast<u8>(1u << (index & 7u));
    const bool was_used = (*byte & mask) != 0;
    if (used) {
        *byte = static_cast<u8>(*byte | mask);
        if (!was_used) offset->used_count += 1;
    } else {
        *byte = static_cast<u8>(*byte & static_cast<u8>(~mask));
        if (was_used) offset->used_count -= 1;
    }
}

[[nodiscard]] constexpr usize storage_bytes(u32 max_allocations) noexcept {
    usize nodes = 0;
    if (!try_multiply(&nodes, static_cast<usize>(max_allocations), sizeof(Node))) [[unlikely]] {
        return 0;
    }
    const auto bits = (static_cast<usize>(max_allocations) + 7u) / 8u;
    usize total     = 0;
    if (!try_add(&total, nodes, bits)) [[unlikely]] {
        return 0;
    }
    return total;
}

[[nodiscard]] u32 insert_node_into_bin(Offset *offset, u32 size, u32 data_offset) noexcept {
    NOSTD_ASSERT(offset->free_offset != 0, "Offset allocator is out of nodes!");
    const u32 bin_index = uint_to_float_round_down(size);
    const u32 top_bin   = bin_index >> OFFSET_TOP_BIN_SHIFT;
    const u32 leaf_bin  = bin_index & OFFSET_LEAF_BIN_MASK;
    NOSTD_ASSERT(bin_index < OFFSET_LEAF_BIN_COUNT);

    if (offset->bin_indices[bin_index] == OFFSET_NO_SPACE) {
        offset->used_bins[top_bin] = static_cast<u8>(offset->used_bins[top_bin] | static_cast<u8>(1u << leaf_bin));
        offset->used_bins_top |= 1u << top_bin;
    }

    Node *nodes              = get_nodes(offset);
    const u32 top_node_index = offset->bin_indices[bin_index];
    const u32 node_index     = offset->free_nodes[offset->free_offset];
    offset->free_offset -= 1;

    Node *node             = &nodes[node_index];
    node->data_offset      = data_offset;
    node->size             = size;
    node->bin_prev         = OFFSET_NO_SPACE;
    node->bin_next         = top_node_index;
    node->neighbor_prev    = OFFSET_NO_SPACE;
    node->neighbor_next    = OFFSET_NO_SPACE;
    set_used(offset, node_index, false);
    if (top_node_index != OFFSET_NO_SPACE) nodes[top_node_index].bin_prev = node_index;
    offset->bin_indices[bin_index] = node_index;
    offset->free_bytes += size;
    return node_index;
}

void remove_node_from_bin(Offset *offset, u32 node_index) noexcept {
    Node *nodes = get_nodes(offset);
    Node *node  = &nodes[node_index];
    if (node->bin_prev != OFFSET_NO_SPACE) {
        nodes[node->bin_prev].bin_next = node->bin_next;
        if (node->bin_next != OFFSET_NO_SPACE) nodes[node->bin_next].bin_prev = node->bin_prev;
    } else {
        const u32 bin_index = uint_to_float_round_down(node->size);
        const u32 top_bin   = bin_index >> OFFSET_TOP_BIN_SHIFT;
        const u32 leaf_bin  = bin_index & OFFSET_LEAF_BIN_MASK;
        offset->bin_indices[bin_index] = node->bin_next;
        if (node->bin_next != OFFSET_NO_SPACE) nodes[node->bin_next].bin_prev = OFFSET_NO_SPACE;
        if (offset->bin_indices[bin_index] == OFFSET_NO_SPACE) {
            const u8 mask = static_cast<u8>(1u << leaf_bin);
            offset->used_bins[top_bin] = static_cast<u8>(offset->used_bins[top_bin] & static_cast<u8>(~mask));
            if (offset->used_bins[top_bin] == 0) offset->used_bins_top &= ~(1u << top_bin);
        }
    }

    offset->free_offset += 1;
    offset->free_nodes[offset->free_offset] = node_index;
    offset->free_bytes -= node->size;
}

} // namespace

void init(Offset *offset, u32 size, u32 max_allocations, Allocator backing) noexcept {
    NOSTD_ASSERT(offset != nullptr);
    NOSTD_ASSERT(offset->storage == nullptr, "Offset allocator is already initialized!");
    NOSTD_ASSERT(size != 0);
    NOSTD_ASSERT(max_allocations >= 2, "Offset allocator needs at least two nodes, got '%'!", max_allocations);

    if (!is_valid(backing)) backing = HEAP_ALLOCATOR;

    const usize bytes    = storage_bytes(max_allocations);
    usize nodes_bytes    = 0;
    const bool nodes_fit = try_multiply(&nodes_bytes, static_cast<usize>(max_allocations), sizeof(u32));
    void *storage_memory = nullptr;
    void *free_memory    = nullptr;
    if (bytes != 0 && nodes_fit) {
        storage_memory = allocate_uninitialized(backing, bytes, alignof(Node));
        free_memory    = allocate_uninitialized(backing, nodes_bytes, alignof(u32));
    }
    if (storage_memory != nullptr && free_memory != nullptr) [[likely]] {
        offset->storage         = static_cast<u8 *>(storage_memory);
        offset->free_nodes      = static_cast<u32 *>(free_memory);
        offset->size            = size;
        offset->max_allocations = max_allocations;
        offset->backing         = backing;
        reset(offset);
        return;
    }

    free(backing, storage_memory);
    free(backing, free_memory);
    NOSTD_PANIC("Failed to allocate offset allocator!");
}

void destroy(Offset *offset) noexcept {
    NOSTD_ASSERT(offset != nullptr);

    Allocator backing = offset->backing;
    if (!is_valid(backing)) backing = HEAP_ALLOCATOR;
    free(backing, offset->storage);
    free(backing, offset->free_nodes);
    offset->storage         = nullptr;
    offset->free_nodes      = nullptr;
    offset->size            = 0;
    offset->max_allocations = 0;
    offset->free_bytes      = 0;
    offset->used_count      = 0;
    offset->free_offset     = 0;
    offset->used_bins_top   = 0;
}

void reset(Offset *offset) noexcept {
    NOSTD_ASSERT(offset != nullptr);
    NOSTD_ASSERT(offset->storage != nullptr, "Offset allocator is not initialized!");
    NOSTD_ASSERT(offset->size != 0);
    NOSTD_ASSERT(offset->max_allocations != 0);

    offset->free_bytes    = 0;
    offset->used_bins_top = 0;
    offset->free_offset   = offset->max_allocations - 1;
    offset->used_count    = 0;
    for (u32 index = 0; index < OFFSET_TOP_BIN_COUNT; index += 1) {
        offset->used_bins[index] = 0;
    }
    for (u32 index = 0; index < OFFSET_LEAF_BIN_COUNT; index += 1) {
        offset->bin_indices[index] = OFFSET_NO_SPACE;
    }
    fill_memory(get_used_bits(offset), 0, (static_cast<usize>(offset->max_allocations) + 7u) / 8u);

    for (u32 index = 0; index < offset->max_allocations; index += 1) {
        offset->free_nodes[index] = offset->max_allocations - index - 1;
    }

    (void)insert_node_into_bin(offset, offset->size, 0);
}

Offset_Allocation allocate(Offset *offset, u32 size) noexcept {
    NOSTD_ASSERT(offset != nullptr);
    NOSTD_ASSERT(offset->storage != nullptr, "Offset allocator is not initialized!");
    NOSTD_ASSERT(size != 0);
    if (offset->free_offset == 0) [[unlikely]] {
        return {};
    }

    const u32 min_bin_index = uint_to_float_round_up(size);
    const u32 min_top_bin   = min_bin_index >> OFFSET_TOP_BIN_SHIFT;
    const u32 min_leaf_bin  = min_bin_index & OFFSET_LEAF_BIN_MASK;
    NOSTD_ASSERT(min_bin_index < OFFSET_LEAF_BIN_COUNT);

    u32 top_bin  = min_top_bin;
    u32 leaf_bin = OFFSET_NO_SPACE;
    if ((offset->used_bins_top & (1u << top_bin)) != 0) {
        leaf_bin = find_lowest_set_bit_after(offset->used_bins[top_bin], min_leaf_bin);
    }
    if (leaf_bin == OFFSET_NO_SPACE) {
        top_bin = find_lowest_set_bit_after(offset->used_bins_top, min_top_bin + 1);
        if (top_bin == OFFSET_NO_SPACE) {
            return {};
        }
        leaf_bin = count_trailing_zeros(static_cast<u32>(offset->used_bins[top_bin]));
    }

    Node *nodes             = get_nodes(offset);
    const u32 bin_index     = (top_bin << OFFSET_TOP_BIN_SHIFT) | leaf_bin;
    const u32 node_index    = offset->bin_indices[bin_index];
    NOSTD_ASSERT(node_index < offset->max_allocations);
    Node *node              = &nodes[node_index];
    const u32 node_total_size = node->size;
    NOSTD_ASSERT(node_total_size >= size);
    node->size = size;
    set_used(offset, node_index, true);
    offset->bin_indices[bin_index] = node->bin_next;
    if (node->bin_next != OFFSET_NO_SPACE) {
        nodes[node->bin_next].bin_prev = OFFSET_NO_SPACE;
    }
    offset->free_bytes -= node_total_size;

    if (offset->bin_indices[bin_index] == OFFSET_NO_SPACE) {
        const u8 mask = static_cast<u8>(1u << leaf_bin);
        offset->used_bins[top_bin] = static_cast<u8>(offset->used_bins[top_bin] & static_cast<u8>(~mask));
        if (offset->used_bins[top_bin] == 0) {
            offset->used_bins_top &= ~(1u << top_bin);
        }
    }

    const u32 remainder = node_total_size - size;
    if (remainder > 0) {
        const u32 new_index = insert_node_into_bin(offset, remainder, node->data_offset + size);
        if (node->neighbor_next != OFFSET_NO_SPACE) {
            nodes[node->neighbor_next].neighbor_prev = new_index;
        }
        nodes[new_index].neighbor_prev = node_index;
        nodes[new_index].neighbor_next = node->neighbor_next;
        node->neighbor_next            = new_index;
    }

    return {.offset = node->data_offset, .metadata = node_index};
}

void free(Offset *offset, Offset_Allocation allocation) noexcept {
    NOSTD_ASSERT(offset != nullptr);
    if (!is_valid(allocation)) [[unlikely]] {
        return;
    }
    NOSTD_ASSERT(offset->storage != nullptr, "Offset allocator is not initialized!");
    NOSTD_ASSERT(allocation.metadata < offset->max_allocations, "Allocation was not taken from an offset allocator!");

    Node *nodes          = get_nodes(offset);
    const u32 node_index = allocation.metadata;
    Node *node           = &nodes[node_index];
    NOSTD_ASSERT(is_used(offset, node_index), "Allocation is not live in this offset allocator!");
    NOSTD_ASSERT(node->data_offset == allocation.offset, "Allocation does not match this offset allocator!");

    u32 data_offset = node->data_offset;
    u32 size        = node->size;

    if (node->neighbor_prev != OFFSET_NO_SPACE && !is_used(offset, node->neighbor_prev)) {
        Node *prev          = &nodes[node->neighbor_prev];
        const u32 prev_index = node->neighbor_prev;
        data_offset         = prev->data_offset;
        size += prev->size;
        remove_node_from_bin(offset, prev_index);
        NOSTD_ASSERT(prev->neighbor_next == node_index, "Offset neighbor list is corrupt!");
        node->neighbor_prev = prev->neighbor_prev;
    }

    if (node->neighbor_next != OFFSET_NO_SPACE && !is_used(offset, node->neighbor_next)) {
        Node *next          = &nodes[node->neighbor_next];
        const u32 next_index = node->neighbor_next;
        size += next->size;
        remove_node_from_bin(offset, next_index);
        NOSTD_ASSERT(next->neighbor_prev == node_index, "Offset neighbor list is corrupt!");
        node->neighbor_next = next->neighbor_next;
    }

    const u32 neighbor_next = node->neighbor_next;
    const u32 neighbor_prev = node->neighbor_prev;
    set_used(offset, node_index, false);
    offset->free_offset += 1;
    offset->free_nodes[offset->free_offset] = node_index;

    const u32 combined = insert_node_into_bin(offset, size, data_offset);
    if (neighbor_next != OFFSET_NO_SPACE) {
        nodes[combined].neighbor_next          = neighbor_next;
        nodes[neighbor_next].neighbor_prev     = combined;
    }
    if (neighbor_prev != OFFSET_NO_SPACE) {
        nodes[combined].neighbor_prev          = neighbor_prev;
        nodes[neighbor_prev].neighbor_next     = combined;
    }
}

u32 get_allocation_size(const Offset &offset, Offset_Allocation allocation) noexcept {
    if (!is_valid(allocation) || offset.storage == nullptr || allocation.metadata >= offset.max_allocations) [[unlikely]] {
        return 0;
    }
    return get_nodes(&offset)[allocation.metadata].size;
}

Offset_Report get_report(const Offset &offset) noexcept {
    Offset_Report report{};
    if (offset.free_offset == 0 || offset.storage == nullptr) [[unlikely]] {
        return report;
    }
    report.free_bytes = offset.free_bytes;
    if (offset.used_bins_top != 0) {
        const u32 top_bin  = 31u - count_leading_zeros(offset.used_bins_top);
        const u32 leaf_bin = 31u - count_leading_zeros(static_cast<u32>(offset.used_bins[top_bin]));
        report.largest_free_region = float_to_uint((top_bin << OFFSET_TOP_BIN_SHIFT) | leaf_bin);
    }
    return report;
}

Offset_Report_Full get_full_report(const Offset &offset) noexcept {
    Offset_Report_Full report{};
    if (offset.storage == nullptr) [[unlikely]] {
        return report;
    }
    const Node *nodes = get_nodes(&offset);
    for (u32 index = 0; index < OFFSET_LEAF_BIN_COUNT; index += 1) {
        u32 count      = 0;
        u32 node_index = offset.bin_indices[index];
        while (node_index != OFFSET_NO_SPACE) {
            node_index = nodes[node_index].bin_next;
            count += 1;
        }
        report.free_regions[index].size  = float_to_uint(index);
        report.free_regions[index].count = count;
    }
    return report;
}

} // namespace nostd
