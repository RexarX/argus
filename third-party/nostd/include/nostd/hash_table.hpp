#pragma once

#include <nostd/algorithm.hpp>
#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/detail/hash_slots.hpp>
#include <nostd/format.hpp>
#include <nostd/hash.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/meta.hpp>
#include <nostd/panic.hpp>
#include <nostd/sort.hpp>
#include <nostd/types.hpp>

namespace nostd {

template <Is_Trivial_Value K, Is_Trivial_Value V>
struct Hash_Table_Entry {
    u32 hash = 0;
    u32 slot = 0;
    K key    = {};
    V value  = {};
};

// Open-addressed map. Entries stay in insertion order until sort. `slots` is the
// probe table: 0 is empty, 1 is removed, and any other value is entry_index + 2.
// Hash and Equal are stateless function objects; the defaults call hash() and ==.
// find, contains, and remove accept any query type that Hash and Equal accept, so the
// query does not have to be a K. add, set, and find_or_add store a K.
// Add, remove, and sort invalidate pointers from find. None of them are safe during
// iteration: add can reallocate, remove moves the last entry into the hole, and
// sort reorders the entries. The caller must not change an entry's key, hash, or slot.
template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash = Default_Hash, typename Equal = Default_Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
struct Hash_Table {
    Array<Hash_Table_Entry<K, V>> entries;
    Array<u32> slots;
    usize slots_filled = 0;
};

template <Is_Trivial_Value V>
struct Hash_Table_Find_Or_Add {
    V *value   = nullptr;
    bool added = false;
};

template <Is_Trivial_Value V>
struct Hash_Table_Remove {
    V value      = {};
    bool removed = false;
};

template <typename Entry>
struct Hash_Table_Iterator {
    Entry *current = nullptr;
};

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr void init(
        Hash_Table<K, V, Hash, Equal> *table,
        usize capacity = 0,
        Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(table != nullptr);

    init(&table->entries, capacity, allocator);
    init(&table->slots, 0, allocator);
    table->slots_filled = 0;

    const usize slot_count = detail::get_slot_count_for(capacity);
    if (slot_count > 0) detail::rehash(&table->entries, &table->slots, &table->slots_filled, slot_count);
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr void init_with_allocator(
        Hash_Table<K, V, Hash, Equal> *table,
        Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(table != nullptr);
    init(table, 0, allocator);
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr void destroy(Hash_Table<K, V, Hash, Equal> *table) noexcept {
    NOSTD_ASSERT(table != nullptr);

    destroy(&table->entries);
    destroy(&table->slots);
    table->slots_filled = 0;
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr void clear(Hash_Table<K, V, Hash, Equal> *table) noexcept {
    NOSTD_ASSERT(table != nullptr);
    clear(&table->entries);
    if (table->slots.size > 0) fill(table->slots.data, HASH_SLOT_EMPTY, table->slots.size);
    table->slots_filled = 0;
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr void reserve(Hash_Table<K, V, Hash, Equal> *table, usize count) noexcept {
    NOSTD_ASSERT(table != nullptr);
    detail::reserve_hash_storage(&table->entries, &table->slots, &table->slots_filled, count);
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr void shrink_to_fit(Hash_Table<K, V, Hash, Equal> *table) noexcept {
    NOSTD_ASSERT(table != nullptr);
    detail::shrink_hash_storage(&table->entries, &table->slots, &table->slots_filled);
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr V *add(Hash_Table<K, V, Hash, Equal> *table, const K &key, const V &value) noexcept {
    NOSTD_ASSERT(table != nullptr);
    const K saved_key   = key;
    const V saved_value = value;
    const detail::Hash_Write_Spot<Hash_Table_Entry<K, V>> spot = detail::find_write_spot(
            &table->entries, &table->slots, &table->slots_filled, saved_key, Hash{}, Equal{});
    NOSTD_ASSERT(!spot.found, "Hash table already contains the key!");
    if (spot.found) [[unlikely]] {
        NOSTD_PANIC("Hash table already contains the key!");
    }

    Hash_Table_Entry<K, V> entry{};
    entry.hash  = spot.hash;
    entry.slot  = spot.slot;
    entry.key   = saved_key;
    entry.value = saved_value;
    const u32 index = detail::place_entry(
            &table->entries, &table->slots, &table->slots_filled, entry, spot.reused_tombstone);
    return &table->entries.data[index].value;
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr V *set(Hash_Table<K, V, Hash, Equal> *table, const K &key, const V &value) noexcept {
    NOSTD_ASSERT(table != nullptr);

    const K saved_key   = key;
    const V saved_value = value;
    const detail::Hash_Write_Spot<Hash_Table_Entry<K, V>> spot = detail::find_write_spot(
            &table->entries, &table->slots, &table->slots_filled, saved_key, Hash{}, Equal{});
    if (spot.found) {
        table->entries.data[spot.entry].value = saved_value;
        return &table->entries.data[spot.entry].value;
    }

    Hash_Table_Entry<K, V> entry{};
    entry.hash  = spot.hash;
    entry.slot  = spot.slot;
    entry.key   = saved_key;
    entry.value = saved_value;
    const u32 index = detail::place_entry(
            &table->entries, &table->slots, &table->slots_filled, entry, spot.reused_tombstone);
    return &table->entries.data[index].value;
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr auto find_or_add(Hash_Table<K, V, Hash, Equal> *table, const K &key) noexcept
        -> Hash_Table_Find_Or_Add<V> {
    NOSTD_ASSERT(table != nullptr);

    const K saved_key = key;
    const detail::Hash_Write_Spot<Hash_Table_Entry<K, V>> spot = detail::find_write_spot(
            &table->entries, &table->slots, &table->slots_filled, saved_key, Hash{}, Equal{});
    if (spot.found) return {.value = &table->entries.data[spot.entry].value, .added = false};

    Hash_Table_Entry<K, V> entry{};
    entry.hash = spot.hash;
    entry.slot = spot.slot;
    entry.key  = saved_key;
    const u32 index = detail::place_entry(
            &table->entries, &table->slots, &table->slots_filled, entry, spot.reused_tombstone);
    return {.value = &table->entries.data[index].value, .added = true};
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal, typename U>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K> && Is_Hash_Function<Hash, U> &&
             Is_Equal_Function<Equal, K, U>
constexpr auto remove(Hash_Table<K, V, Hash, Equal> *table, const U &key) noexcept
        -> Hash_Table_Remove<V> {
    NOSTD_ASSERT(table != nullptr);
    if (table->slots.size == 0) return {};

    const auto found = detail::find_slot(
            to_slice(table->entries),
            to_slice(table->slots),
            detail::get_slot_hash(Hash{}, key),
            key,
            Equal{});
    if (!found.found) return {};

    const V removed_value = table->entries.data[found.entry].value;
    detail::remove_entry_at(&table->entries, &table->slots, found.entry);
    return {.value = removed_value, .removed = true};
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal, typename Less>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K> && Is_Less_Function<Less, K>
constexpr void sort(
        Hash_Table<K, V, Hash, Equal> *table,
        const Less &less,
        Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(table != nullptr);
    if (table->entries.size <= 1) return;

    const detail::Hash_Entry_Less<Less> by_key{.less = less};
    sort(&table->entries, by_key, allocator);
    detail::rehash(&table->entries, &table->slots, &table->slots_filled, table->slots.size);
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr void sort(Hash_Table<K, V, Hash, Equal> *table, Allocator allocator = get_allocator()) noexcept {
    static_assert(Is_Less_Comparable<K>, "sort() expects the key type to support <!");
    sort(table, detail::Hash_Key_Less{}, allocator);
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal, typename Less>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K> && Is_Less_Function<Less, K>
constexpr void stable_sort(
        Hash_Table<K, V, Hash, Equal> *table,
        const Less &less,
        Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(table != nullptr);
    if (table->entries.size <= 1) return;

    const detail::Hash_Entry_Less<Less> by_key{.less = less};
    stable_sort(&table->entries, by_key, allocator);
    detail::rehash(&table->entries, &table->slots, &table->slots_filled, table->slots.size);
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr void stable_sort(Hash_Table<K, V, Hash, Equal> *table, Allocator allocator = get_allocator()) noexcept {
    static_assert(Is_Less_Comparable<K>, "stable_sort() expects the key type to support <!");
    stable_sort(table, detail::Hash_Key_Less{}, allocator);
}

template <typename Entry>
constexpr Hash_Table_Iterator<Entry> &operator++(Hash_Table_Iterator<Entry> &iterator) noexcept {
    iterator.current += 1;
    return iterator;
}

template <typename Entry>
[[nodiscard]] constexpr Hash_Table_Iterator<Entry> operator++(Hash_Table_Iterator<Entry> &iterator, int) noexcept {
    const Hash_Table_Iterator<Entry> previous = iterator;
    ++iterator;
    return previous;
}

template <typename Entry>
[[nodiscard]] constexpr Hash_Table_Iterator<Entry> operator+(Hash_Table_Iterator<Entry> iterator, ssize offset) noexcept {
    if (iterator.current != nullptr) iterator.current += offset;
    else NOSTD_ASSERT(offset == 0);
    return iterator;
}

template <typename Entry>
[[nodiscard]] constexpr Hash_Table_Iterator<Entry> operator-(Hash_Table_Iterator<Entry> iterator, ssize offset) noexcept {
    if (iterator.current != nullptr) iterator.current -= offset;
    else NOSTD_ASSERT(offset == 0);
    return iterator;
}

template <typename Entry>
[[nodiscard]] constexpr Entry &operator*(const Hash_Table_Iterator<Entry> &iterator) noexcept {
    return *iterator.current;
}

template <typename Entry>
[[nodiscard]] constexpr bool operator!=(
        const Hash_Table_Iterator<Entry> &left,
        const Hash_Table_Iterator<Entry> &right) noexcept {
    return left.current != right.current;
}

template <
        Is_Trivial_Value K,
        Is_Trivial_Value V,
        typename Left_Hash,
        typename Left_Equal,
        Is_Trivial_Value U,
        typename Right_Hash,
        typename Right_Equal>
[[nodiscard]] constexpr bool operator==(
        const Hash_Table<K, V, Left_Hash, Left_Equal> &left,
        const Hash_Table<K, U, Right_Hash, Right_Equal> &right) noexcept {
    static_assert(Is_Equal_Comparable<V, U>, "operator==() expects the value types to support ==!");
    if (left.entries.size != right.entries.size) return false;

    for (usize index = 0; index < left.entries.size; index += 1) {
        const Hash_Table_Entry<K, V> &entry = left.entries.data[index];
        const auto found = detail::find_slot(
                to_slice(right.entries),
                to_slice(right.slots),
                detail::get_slot_hash(Right_Hash{}, entry.key),
                entry.key,
                Right_Equal{});
        if (!found.found || !Default_Equal{}(entry.value, right.entries.data[found.entry].value)) return false;
    }
    return true;
}

template <
        Is_Trivial_Value K,
        Is_Trivial_Value V,
        typename Left_Hash,
        typename Left_Equal,
        Is_Trivial_Value U,
        typename Right_Hash,
        typename Right_Equal>
[[nodiscard]] constexpr bool operator!=(
        const Hash_Table<K, V, Left_Hash, Left_Equal> &left,
        const Hash_Table<K, U, Right_Hash, Right_Equal> &right) noexcept {
    return !(left == right);
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr bool is_empty(const Hash_Table<K, V, Hash, Equal> &table) noexcept {
    return table.entries.size == 0;
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal, typename U>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K> && Is_Hash_Function<Hash, U> &&
             Is_Equal_Function<Equal, K, U>
[[nodiscard]] constexpr bool contains(const Hash_Table<K, V, Hash, Equal> &table, const U &key) noexcept {
    if (table.slots.size == 0) return false;
    return detail::find_slot(
                   to_slice(table.entries),
                   to_slice(table.slots),
                   detail::get_slot_hash(Hash{}, key),
                   key,
                   Equal{})
            .found;
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr bool is_valid(const Hash_Table<K, V, Hash, Equal> &table) noexcept {
    return detail::are_slots_valid(table.entries, table.slots, table.slots_filled, Hash{}, Equal{});
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal, typename Less>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K> && Is_Less_Function<Less, K>
[[nodiscard]] constexpr bool is_sorted(const Hash_Table<K, V, Hash, Equal> &table, const Less &less) noexcept {
    NOSTD_ASSERT(table.entries.data != nullptr || table.entries.size == 0);

    for (usize index = 1; index < table.entries.size; index += 1) {
        if (less(table.entries.data[index].key, table.entries.data[index - 1].key)) return false;
    }
    return true;
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr bool is_sorted(const Hash_Table<K, V, Hash, Equal> &table) noexcept {
    static_assert(Is_Less_Comparable<K>, "is_sorted() expects the key type to support <!");
    return is_sorted(table, detail::Hash_Key_Less{});
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal, typename U>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K> && Is_Hash_Function<Hash, U> &&
             Is_Equal_Function<Equal, K, U>
[[nodiscard]] constexpr V *find(Hash_Table<K, V, Hash, Equal> *table, const U &key) noexcept {
    NOSTD_ASSERT(table != nullptr);
    if (table->slots.size == 0) return nullptr;

    const auto found = detail::find_slot(
            to_slice(table->entries),
            to_slice(table->slots),
            detail::get_slot_hash(Hash{}, key),
            key,
            Equal{});
    if (!found.found) return nullptr;
    return &table->entries.data[found.entry].value;
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal, typename U>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K> && Is_Hash_Function<Hash, U> &&
             Is_Equal_Function<Equal, K, U>
[[nodiscard]] constexpr const V *find(const Hash_Table<K, V, Hash, Equal> &table, const U &key) noexcept {
    if (table.slots.size == 0) return nullptr;

    const auto found = detail::find_slot(
            to_slice(table.entries),
            to_slice(table.slots),
            detail::get_slot_hash(Hash{}, key),
            key,
            Equal{});
    if (!found.found) return nullptr;
    return &table.entries.data[found.entry].value;
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr auto begin(Hash_Table<K, V, Hash, Equal> &table) noexcept
        -> Hash_Table_Iterator<Hash_Table_Entry<K, V>> {
    NOSTD_ASSERT(table.entries.data != nullptr || table.entries.size == 0);
    return {.current = table.entries.data};
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr auto begin(const Hash_Table<K, V, Hash, Equal> &table) noexcept
        -> Hash_Table_Iterator<const Hash_Table_Entry<K, V>> {
    NOSTD_ASSERT(table.entries.data != nullptr || table.entries.size == 0);
    return {.current = table.entries.data};
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr auto end(Hash_Table<K, V, Hash, Equal> &table) noexcept
        -> Hash_Table_Iterator<Hash_Table_Entry<K, V>> {
    NOSTD_ASSERT(table.entries.data != nullptr || table.entries.size == 0);
    if (table.entries.data == nullptr) return {};
    return {.current = table.entries.data + table.entries.size};
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr auto end(const Hash_Table<K, V, Hash, Equal> &table) noexcept
        -> Hash_Table_Iterator<const Hash_Table_Entry<K, V>> {
    NOSTD_ASSERT(table.entries.data != nullptr || table.entries.size == 0);
    if (table.entries.data == nullptr) return {};
    return {.current = table.entries.data + table.entries.size};
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr const K &min(const Hash_Table<K, V, Hash, Equal> &table) noexcept {
    static_assert(Is_Less_Comparable<K>, "min() expects the key type to support <!");
    if (table.entries.size == 0) [[unlikely]] {
        NOSTD_ASSERT(false, "min() expects a non-empty range (size: %)!", table.entries.size);
        NOSTD_PANIC("min() expects a non-empty range!");
    }

    usize best = 0;
    for (usize index = 1; index < table.entries.size; index += 1) {
        if (table.entries.data[index].key < table.entries.data[best].key) best = index;
    }
    return table.entries.data[best].key;
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr const K &max(const Hash_Table<K, V, Hash, Equal> &table) noexcept {
    static_assert(Is_Less_Comparable<K>, "max() expects the key type to support <!");
    if (table.entries.size == 0) [[unlikely]] {
        NOSTD_ASSERT(false, "max() expects a non-empty range (size: %)!", table.entries.size);
        NOSTD_PANIC("max() expects a non-empty range!");
    }

    usize best = 0;
    for (usize index = 1; index < table.entries.size; index += 1) {
        if (table.entries.data[best].key < table.entries.data[index].key) best = index;
    }
    return table.entries.data[best].key;
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal, typename U>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr usize count(const Hash_Table<K, V, Hash, Equal> &table, const U &key) noexcept {
    static_assert(Is_Equal_Comparable<K, U>, "count() expects the key type to support ==!");
    NOSTD_ASSERT(table.entries.data != nullptr || table.entries.size == 0);

    usize found = 0;
    for (usize index = 0; index < table.entries.size; index += 1) {
        if (Default_Equal{}(table.entries.data[index].key, key)) found += 1;
    }
    return found;
}

template <Is_Character Char, Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr void format_one(
        Basic_Format_Buffer<Char> *buffer,
        const Hash_Table<K, V, Hash, Equal> &value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    append(buffer, static_cast<Char>('{'));
    for (usize index = 0; index < value.entries.size; index += 1) {
        if (index > 0) append_ascii(buffer, ", ");
        format_argument(buffer, value.entries.data[index].key);
        append_ascii(buffer, ": ");
        format_argument(buffer, value.entries.data[index].value);
    }
    append(buffer, static_cast<Char>('}'));
}

template <Is_Trivial_Value K, Is_Trivial_Value V, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K> && Is_Hashable<V>
[[nodiscard]] constexpr u64 hash(const Hash_Table<K, V, Hash, Equal> &table) noexcept {
    u64 result = knuth_hash(static_cast<u64>(table.entries.size));
    for (usize index = 0; index < table.entries.size; index += 1) {
        const Hash_Table_Entry<K, V> &entry = table.entries.data[index];
        result += combine_hashes(static_cast<u64>(Hash{}(entry.key)), hash(entry.value));
    }
    return result;
}

} // namespace nostd
