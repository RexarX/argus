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

template <Is_Trivial_Value K>
struct Hash_Set_Entry {
    u32 hash = 0;
    u32 slot = 0;
    K key    = {};
};

// Open-addressed set of unique keys. Entries stay in insertion order until sort.
// `slots` is the probe table: 0 is empty, 1 is removed, and any other value is
// entry_index + 2. Hash and Equal are stateless function objects; the defaults
// call hash() and ==. find, contains, and remove accept any query type that Hash
// and Equal accept. add stores a K.
// Add, remove, and sort invalidate pointers from find. None of them are safe
// during iteration: add can reallocate, remove moves the last entry into the hole,
// and sort reorders the entries.
template <Is_Trivial_Value K, typename Hash = Default_Hash, typename Equal = Default_Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
struct Hash_Set {
    Array<Hash_Set_Entry<K>> entries;
    Array<u32> slots;
    usize slots_filled = 0;
};

template <typename Entry>
struct Hash_Set_Iterator {
    const Entry *current = nullptr;
};

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr void init(
        Hash_Set<K, Hash, Equal> *set,
        usize capacity = 0,
        Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(set != nullptr);

    init(&set->entries, capacity, allocator);
    init(&set->slots, 0, allocator);
    set->slots_filled = 0;

    const usize slot_count = detail::get_slot_count_for(capacity);
    if (slot_count > 0) detail::rehash(&set->entries, &set->slots, &set->slots_filled, slot_count);
}

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr void init_with_allocator(
        Hash_Set<K, Hash, Equal> *set,
        Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(set != nullptr);
    init(set, 0, allocator);
}

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr void destroy(Hash_Set<K, Hash, Equal> *set) noexcept {
    NOSTD_ASSERT(set != nullptr);

    destroy(&set->entries);
    destroy(&set->slots);
    set->slots_filled = 0;
}

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr void clear(Hash_Set<K, Hash, Equal> *set) noexcept {
    NOSTD_ASSERT(set != nullptr);

    clear(&set->entries);
    if (set->slots.size > 0) fill(set->slots.data, HASH_SLOT_EMPTY, set->slots.size);
    set->slots_filled = 0;
}

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr void reserve(Hash_Set<K, Hash, Equal> *set, usize count) noexcept {
    NOSTD_ASSERT(set != nullptr);
    detail::reserve_hash_storage(&set->entries, &set->slots, &set->slots_filled, count);
}

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr void shrink_to_fit(Hash_Set<K, Hash, Equal> *set) noexcept {
    NOSTD_ASSERT(set != nullptr);
    detail::shrink_hash_storage(&set->entries, &set->slots, &set->slots_filled);
}

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr bool add(Hash_Set<K, Hash, Equal> *set, const K &key) noexcept {
    NOSTD_ASSERT(set != nullptr);

    const K saved_key = key;
    const auto spot = detail::find_write_spot(
            &set->entries, &set->slots, &set->slots_filled, saved_key, Hash{}, Equal{});
    if (spot.found) return false;

    Hash_Set_Entry<K> entry{};
    entry.hash = spot.hash;
    entry.slot = spot.slot;
    entry.key  = saved_key;
    detail::place_entry(&set->entries, &set->slots, &set->slots_filled, entry, spot.reused_tombstone);
    return true;
}

template <Is_Trivial_Value K, typename Hash, typename Equal, typename U>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K> && Is_Hash_Function<Hash, U> &&
             Is_Equal_Function<Equal, K, U>
[[nodiscard]] constexpr bool remove(Hash_Set<K, Hash, Equal> *set, const U &key) noexcept {
    NOSTD_ASSERT(set != nullptr);
    if (set->slots.size == 0) return false;

    const auto found = detail::find_slot(
            to_slice(set->entries),
            to_slice(set->slots),
            detail::get_slot_hash(Hash{}, key),
            key,
            Equal{});
    if (!found.found) return false;
    detail::remove_entry_at(&set->entries, &set->slots, found.entry);
    return true;
}

template <Is_Trivial_Value K, typename Hash, typename Equal, typename Less>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K> && Is_Less_Function<Less, K>
constexpr void sort(
        Hash_Set<K, Hash, Equal> *set,
        const Less &less,
        Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(set != nullptr);
    if (set->entries.size <= 1) return;

    const detail::Hash_Entry_Less<Less> by_key{.less = less};
    sort(&set->entries, by_key, allocator);
    detail::rehash(&set->entries, &set->slots, &set->slots_filled, set->slots.size);
}

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr void sort(Hash_Set<K, Hash, Equal> *set, Allocator allocator = get_allocator()) noexcept {
    static_assert(Is_Less_Comparable<K>, "sort() expects the key type to support <!");
    sort(set, detail::Hash_Key_Less{}, allocator);
}

template <Is_Trivial_Value K, typename Hash, typename Equal, typename Less>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K> && Is_Less_Function<Less, K>
constexpr void stable_sort(
        Hash_Set<K, Hash, Equal> *set,
        const Less &less,
        Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(set != nullptr);
    if (set->entries.size <= 1) return;

    const detail::Hash_Entry_Less<Less> by_key{.less = less};
    stable_sort(&set->entries, by_key, allocator);
    detail::rehash(&set->entries, &set->slots, &set->slots_filled, set->slots.size);
}

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr void stable_sort(Hash_Set<K, Hash, Equal> *set, Allocator allocator = get_allocator()) noexcept {
    static_assert(Is_Less_Comparable<K>, "stable_sort() expects the key type to support <!");
    stable_sort(set, detail::Hash_Key_Less{}, allocator);
}

template <typename Entry>
constexpr Hash_Set_Iterator<Entry> &operator++(Hash_Set_Iterator<Entry> &iterator) noexcept {
    iterator.current += 1;
    return iterator;
}

template <typename Entry>
[[nodiscard]] constexpr Hash_Set_Iterator<Entry> operator++(Hash_Set_Iterator<Entry> &iterator, int) noexcept {
    const Hash_Set_Iterator<Entry> previous = iterator;
    ++iterator;
    return previous;
}

template <typename Entry>
[[nodiscard]] constexpr Hash_Set_Iterator<Entry> operator+(Hash_Set_Iterator<Entry> iterator, ssize offset) noexcept {
    if (iterator.current != nullptr) iterator.current += offset;
    else NOSTD_ASSERT(offset == 0);
    return iterator;
}

template <typename Entry>
[[nodiscard]] constexpr Hash_Set_Iterator<Entry> operator-(Hash_Set_Iterator<Entry> iterator, ssize offset) noexcept {
    if (iterator.current != nullptr) iterator.current -= offset;
    else NOSTD_ASSERT(offset == 0);
    return iterator;
}

template <typename Entry>
[[nodiscard]] constexpr auto operator*(const Hash_Set_Iterator<Entry> &iterator) noexcept
        -> const decltype(iterator.current->key) & {
    return iterator.current->key;
}

template <typename Entry>
[[nodiscard]] constexpr bool operator!=(
        const Hash_Set_Iterator<Entry> &left,
        const Hash_Set_Iterator<Entry> &right) noexcept {
    return left.current != right.current;
}

template <Is_Trivial_Value K, typename Left_Hash, typename Left_Equal, typename Right_Hash, typename Right_Equal>
[[nodiscard]] constexpr bool operator==(
        const Hash_Set<K, Left_Hash, Left_Equal> &left,
        const Hash_Set<K, Right_Hash, Right_Equal> &right) noexcept {
    if (left.entries.size != right.entries.size) return false;

    for (usize index = 0; index < left.entries.size; index += 1) {
        const K &key = left.entries.data[index].key;
        const auto found = detail::find_slot(
                to_slice(right.entries),
                to_slice(right.slots),
                detail::get_slot_hash(Right_Hash{}, key),
                key,
                Right_Equal{});
        if (!found.found) return false;
    }
    return true;
}

template <Is_Trivial_Value K, typename Left_Hash, typename Left_Equal, typename Right_Hash, typename Right_Equal>
[[nodiscard]] constexpr bool operator!=(
        const Hash_Set<K, Left_Hash, Left_Equal> &left,
        const Hash_Set<K, Right_Hash, Right_Equal> &right) noexcept {
    return !(left == right);
}

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr bool is_empty(const Hash_Set<K, Hash, Equal> &set) noexcept {
    return set.entries.size == 0;
}

template <Is_Trivial_Value K, typename Hash, typename Equal, typename U>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K> && Is_Hash_Function<Hash, U> &&
             Is_Equal_Function<Equal, K, U>
[[nodiscard]] constexpr bool contains(const Hash_Set<K, Hash, Equal> &set, const U &key) noexcept {
    if (set.slots.size == 0) return false;
    return detail::find_slot(
                   to_slice(set.entries),
                   to_slice(set.slots),
                   detail::get_slot_hash(Hash{}, key),
                   key,
                   Equal{})
            .found;
}

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr bool is_valid(const Hash_Set<K, Hash, Equal> &set) noexcept {
    return detail::are_slots_valid(set.entries, set.slots, set.slots_filled, Hash{}, Equal{});
}

template <Is_Trivial_Value K, typename Hash, typename Equal, typename Less>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K> && Is_Less_Function<Less, K>
[[nodiscard]] constexpr bool is_sorted(const Hash_Set<K, Hash, Equal> &set, const Less &less) noexcept {
    NOSTD_ASSERT(set.entries.data != nullptr || set.entries.size == 0);

    for (usize index = 1; index < set.entries.size; index += 1) {
        if (less(set.entries.data[index].key, set.entries.data[index - 1].key)) return false;
    }
    return true;
}

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr bool is_sorted(const Hash_Set<K, Hash, Equal> &set) noexcept {
    static_assert(Is_Less_Comparable<K>, "is_sorted() expects the key type to support <!");
    return is_sorted(set, detail::Hash_Key_Less{});
}

template <Is_Trivial_Value K, typename Hash, typename Equal, typename U>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K> && Is_Hash_Function<Hash, U> &&
             Is_Equal_Function<Equal, K, U>
[[nodiscard]] constexpr const K *find(Hash_Set<K, Hash, Equal> *set, const U &key) noexcept {
    NOSTD_ASSERT(set != nullptr);
    return find(static_cast<const Hash_Set<K, Hash, Equal> &>(*set), key);
}

template <Is_Trivial_Value K, typename Hash, typename Equal, typename U>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K> && Is_Hash_Function<Hash, U> &&
             Is_Equal_Function<Equal, K, U>
[[nodiscard]] constexpr const K *find(const Hash_Set<K, Hash, Equal> &set, const U &key) noexcept {
    if (set.slots.size == 0) return nullptr;

    const auto found = detail::find_slot(
            to_slice(set.entries),
            to_slice(set.slots),
            detail::get_slot_hash(Hash{}, key),
            key,
            Equal{});
    if (!found.found) return nullptr;
    return &set.entries.data[found.entry].key;
}

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr auto begin(Hash_Set<K, Hash, Equal> &set) noexcept -> Hash_Set_Iterator<Hash_Set_Entry<K>> {
    NOSTD_ASSERT(set.entries.data != nullptr || set.entries.size == 0);
    return {.current = set.entries.data};
}

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr auto begin(const Hash_Set<K, Hash, Equal> &set) noexcept
        -> Hash_Set_Iterator<Hash_Set_Entry<K>> {
    NOSTD_ASSERT(set.entries.data != nullptr || set.entries.size == 0);
    return {.current = set.entries.data};
}

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr auto end(Hash_Set<K, Hash, Equal> &set) noexcept -> Hash_Set_Iterator<Hash_Set_Entry<K>> {
    NOSTD_ASSERT(set.entries.data != nullptr || set.entries.size == 0);
    if (set.entries.data == nullptr) return {};
    return {.current = set.entries.data + set.entries.size};
}

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr auto end(const Hash_Set<K, Hash, Equal> &set) noexcept
        -> Hash_Set_Iterator<Hash_Set_Entry<K>> {
    NOSTD_ASSERT(set.entries.data != nullptr || set.entries.size == 0);
    if (set.entries.data == nullptr) return {};
    return {.current = set.entries.data + set.entries.size};
}

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr const K &min(const Hash_Set<K, Hash, Equal> &set) noexcept {
    static_assert(Is_Less_Comparable<K>, "min() expects the key type to support <!");
    if (set.entries.size == 0) [[unlikely]] {
        NOSTD_ASSERT(false, "min() expects a non-empty range (size: %)!", set.entries.size);
        NOSTD_PANIC("min() expects a non-empty range!");
    }

    usize best = 0;
    for (usize index = 1; index < set.entries.size; index += 1) {
        if (set.entries.data[index].key < set.entries.data[best].key) best = index;
    }
    return set.entries.data[best].key;
}

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr const K &max(const Hash_Set<K, Hash, Equal> &set) noexcept {
    static_assert(Is_Less_Comparable<K>, "max() expects the key type to support <!");
    if (set.entries.size == 0) [[unlikely]] {
        NOSTD_ASSERT(false, "max() expects a non-empty range (size: %)!", set.entries.size);
        NOSTD_PANIC("max() expects a non-empty range!");
    }

    usize best = 0;
    for (usize index = 1; index < set.entries.size; index += 1) {
        if (set.entries.data[best].key < set.entries.data[index].key) best = index;
    }
    return set.entries.data[best].key;
}

template <Is_Trivial_Value K, typename Hash, typename Equal, typename U>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr usize count(const Hash_Set<K, Hash, Equal> &set, const U &key) noexcept {
    static_assert(Is_Equal_Comparable<K, U>, "count() expects the key type to support ==!");
    NOSTD_ASSERT(set.entries.data != nullptr || set.entries.size == 0);

    usize found = 0;
    for (usize index = 0; index < set.entries.size; index += 1) {
        if (Default_Equal{}(set.entries.data[index].key, key)) found += 1;
    }
    return found;
}

template <Is_Character Char, Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, const Hash_Set<K, Hash, Equal> &value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    append(buffer, static_cast<Char>('{'));
    for (usize index = 0; index < value.entries.size; index += 1) {
        if (index > 0) append_ascii(buffer, ", ");
        format_argument(buffer, value.entries.data[index].key);
    }
    append(buffer, static_cast<Char>('}'));
}

template <Is_Trivial_Value K, typename Hash, typename Equal>
    requires Is_Hash_Function<Hash, K> && Is_Equal_Function<Equal, K>
[[nodiscard]] constexpr u64 hash(const Hash_Set<K, Hash, Equal> &set) noexcept {
    u64 result = knuth_hash(static_cast<u64>(set.entries.size));
    for (usize index = 0; index < set.entries.size; index += 1) {
        result += static_cast<u64>(Hash{}(set.entries.data[index].key));
    }
    return result;
}

} // namespace nostd
