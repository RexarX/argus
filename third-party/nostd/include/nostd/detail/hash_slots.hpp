#pragma once

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/bit.hpp>
#include <nostd/checked.hpp>
#include <nostd/hash.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/panic.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

namespace nostd {

// Slot index 0 is empty and 1 is a tombstone. A live slot stores entry_index + 2.
// The entry's own hash is a folded u32, bumped into the same range so it can
// never be confused with those two sentinels.
inline constexpr u32 HASH_SLOT_EMPTY      = 0;
inline constexpr u32 HASH_SLOT_REMOVED    = 1;
inline constexpr u32 HASH_SLOT_FIRST_LIVE = 2;

// First allocation. Growth doubles. The table stays under HASH_TABLE_LOAD_PERCENT.
inline constexpr usize HASH_TABLE_MIN_SLOTS    = 16;
inline constexpr usize HASH_TABLE_LOAD_PERCENT = 70;

namespace detail {

template <typename T>
struct Hash_Less_Storage {
    using Type = T;
};

template <typename Return, typename... Args>
struct Hash_Less_Storage<Return(Args...)> {
    using Type = Return (*)(Args...);
};

template <typename Return, typename... Args>
struct Hash_Less_Storage<Return(Args...) noexcept> {
    using Type = Return (*)(Args...) noexcept;
};

// Compares keys while sort permutes whole entries. A function decays to a pointer
// so the comparator can be copied into the sort.
template <typename Less>
struct Hash_Entry_Less {
    typename Hash_Less_Storage<Less>::Type less;

    template <typename Entry>
    [[nodiscard]] constexpr bool operator()(const Entry &left, const Entry &right) const noexcept {
        return less(left.key, right.key);
    }
};

struct Hash_Key_Less {
    template <typename T>
    [[nodiscard]] constexpr bool operator()(const T &left, const T &right) const noexcept {
        return left < right;
    }
};

template <typename Entry>
struct Hash_Slot_Found {
    u32 entry  = 0;
    bool found = false;
};

template <typename Entry>
struct Hash_Insert_Slot {
    u32 slot              = 0;
    u32 entry             = 0;
    bool found            = false;
    bool reused_tombstone = false;
};

template <typename Entry>
struct Hash_Write_Spot {
    u32 hash              = 0;
    u32 slot              = 0;
    u32 entry             = 0;
    bool found            = false;
    bool reused_tombstone = false;
};

[[nodiscard]] constexpr usize round_up_to_power_of_two(usize value) noexcept {
    NOSTD_ASSERT(value != 0, "Hash table slot count is zero!");
    if (value <= 1) return 1;
    if (is_power_of_two(value)) return value;

    const u32 width   = sizeof(usize) * 8u;
    const u32 leading = count_leading_zeros(value);
    const u32 shift   = width - leading;
    if (shift >= width) [[unlikely]] {
        NOSTD_ASSERT(false, "Hash table slot count (%) is out of range!", value);
        NOSTD_PANIC("Hash table slot count is out of range!");
    }
    return usize{1} << shift;
}

// Smallest power of two that can hold `count` live entries under the load limit.
// Zero means "do not allocate".
[[nodiscard]] constexpr usize get_slot_count_for(usize count) noexcept {
    if (count == 0) return 0;

    if (count > U32_MAX) [[unlikely]] {
        NOSTD_ASSERT(false, "Hash table count (%) is too large!", count);
        NOSTD_PANIC("Hash table count is too large!");
    }

    u64 needed = static_cast<u64>(count) * 100 / HASH_TABLE_LOAD_PERCENT + 1;
    if (needed > USIZE_MAX) [[unlikely]] {
        NOSTD_ASSERT(false, "Hash table slot count (%) is out of range!", needed);
        NOSTD_PANIC("Hash table slot count is out of range!");
    }
    if (needed < HASH_TABLE_MIN_SLOTS) needed = HASH_TABLE_MIN_SLOTS;

    const usize slots = round_up_to_power_of_two(static_cast<usize>(needed));
    // The mask has to fit in the u32 probe index. 2^32 is the last legal size.
    if (slots < HASH_TABLE_MIN_SLOTS || !is_power_of_two(slots) || slots - 1 > U32_MAX) [[unlikely]] {
        NOSTD_ASSERT(false, "Hash table slot count (%) is out of range!", slots);
        NOSTD_PANIC("Hash table slot count is out of range!");
    }
    return slots;
}

template <typename Hasher, typename Key>
[[nodiscard]] constexpr u32 get_slot_hash(const Hasher &hasher, const Key &key) noexcept {
    const u32 folded = fold_hash(static_cast<u64>(hasher(key)));
    if (folded < HASH_SLOT_FIRST_LIVE) return folded + HASH_SLOT_FIRST_LIVE;
    return folded;
}

// True when inserting one more occupied slot would cross the load limit.
// A zero slot count has no room.
[[nodiscard]] constexpr bool load_exceeded(usize occupied, usize slot_count) noexcept {
    if (occupied >= slot_count) return true;

    // Live slot counts are at most 2^32.
    const u64 left  = (static_cast<u64>(occupied) + 1) * 100;
    const u64 right = static_cast<u64>(slot_count) * HASH_TABLE_LOAD_PERCENT;
    return left >= right;
}

constexpr void advance_probe(u32 *index, u32 *step, u32 mask) noexcept {
    *index = (*index + *step) & mask;
    *step += 1;
}

template <typename Entry, typename Key, typename Equal>
[[nodiscard]] constexpr auto find_slot(
        Slice<const Entry> entries,
        Slice<const u32> slots,
        u32 hashed,
        const Key &key,
        const Equal &equal) noexcept -> Hash_Slot_Found<Entry> {
    if (slots.size == 0) return {};

    const u32 mask = static_cast<u32>(slots.size - 1);
    u32 index = hashed & mask;
    u32 step = 1;
    for (usize probes = 0; probes < slots.size; probes += 1) {
        const u32 slot = slots.data[index];
        if (slot == HASH_SLOT_EMPTY) return {};
        if (slot != HASH_SLOT_REMOVED) {
            const u32 entry_index = slot - HASH_SLOT_FIRST_LIVE;
            if (entry_index >= entries.size) [[unlikely]] {
                NOSTD_ASSERT(false, "Hash table slot (%) is out of range (entries: %)!", slot, entries.size);
                NOSTD_PANIC("Hash table slot is out of range!");
            }
            const Entry &entry = entries.data[entry_index];
            if (entry.hash == hashed && equal(entry.key, key)) [[likely]] {
                return {.entry = entry_index, .found = true};
            }
        }
        advance_probe(&index, &step, mask);
    }
    return {};
}

template <typename Entry, typename Key, typename Equal>
[[nodiscard]] constexpr auto find_insert_slot(
        Slice<const Entry> entries,
        Slice<const u32> slots,
        u32 hashed,
        const Key &key,
        const Equal &equal) noexcept -> Hash_Insert_Slot<Entry> {
    NOSTD_ASSERT(slots.size != 0, "Hash table has no slots!");
    if (slots.size == 0) [[unlikely]] {
        NOSTD_PANIC("Hash table has no slots!");
    }

    const u32 mask = static_cast<u32>(slots.size - 1);
    u32 index = hashed & mask;
    u32 step = 1;
    u32 tombstone       = 0;
    bool have_tombstone = false;
    for (usize probes = 0; probes < slots.size; probes += 1) {
        const u32 slot = slots.data[index];
        if (slot == HASH_SLOT_EMPTY) {
            if (have_tombstone) return {.slot = tombstone, .reused_tombstone = true};
            return {.slot = index};
        }
        if (slot == HASH_SLOT_REMOVED) {
            if (!have_tombstone) {
                have_tombstone = true;
                tombstone      = index;
            }
        } else {
            const u32 entry_index = slot - HASH_SLOT_FIRST_LIVE;
            if (entry_index >= entries.size) [[unlikely]] {
                NOSTD_ASSERT(false, "Hash table slot (%) is out of range (entries: %)!", slot, entries.size);
                NOSTD_PANIC("Hash table slot is out of range!");
            }
            const Entry &entry = entries.data[entry_index];
            if (entry.hash == hashed && equal(entry.key, key)) {
                return {.slot = index, .entry = entry_index, .found = true};
            }
        }
        advance_probe(&index, &step, mask);
    }

    if (have_tombstone) return {.slot = tombstone, .reused_tombstone = true};
    NOSTD_ASSERT(false, "Hash table probe did not finish (slots: %)!", slots.size);
    NOSTD_PANIC("Hash table probe did not finish!");
    return {};
}

template <typename Entry, typename Key, typename Equal>
[[nodiscard]] constexpr auto find_insert_slot(
        const nostd::Array<Entry> &entries,
        const nostd::Array<u32> &slots,
        u32 hashed,
        const Key &key,
        const Equal &equal) noexcept -> Hash_Insert_Slot<Entry> {
    return find_insert_slot(
            static_cast<Slice<const Entry>>(entries),
            static_cast<Slice<const u32>>(slots),
            hashed,
            key,
            equal);
}

template <typename Entry>
constexpr void rehash(
        nostd::Array<Entry> *entries,
        nostd::Array<u32> *slots,
        usize *slots_filled,
        usize new_slot_count) noexcept {
    NOSTD_ASSERT(entries != nullptr);
    NOSTD_ASSERT(slots != nullptr);
    NOSTD_ASSERT(slots_filled != nullptr);
    NOSTD_ASSERT(entries->data != nullptr || entries->size == 0);
    if (new_slot_count < HASH_TABLE_MIN_SLOTS ||
             !is_power_of_two(new_slot_count) ||
             new_slot_count - 1 > U32_MAX) [[unlikely]] {
        NOSTD_ASSERT(false, "Hash table slot count (%) is out of range!", new_slot_count);
        NOSTD_PANIC("Hash table slot count is out of range!");
    }
    if (entries->size > static_cast<usize>(U32_MAX) - 1) [[unlikely]] {
        NOSTD_ASSERT(false, "Hash table entry index exceeds u32 (size: %)!", entries->size);
        NOSTD_PANIC("Hash table entry index exceeds u32!");
    }

    Allocator allocator = get_allocator();
    if (is_valid(slots->allocator))        allocator = slots->allocator;
    else if (is_valid(entries->allocator)) allocator = entries->allocator;

    nostd::Array<u32> fresh{};
    init(&fresh, new_slot_count, allocator);
    resize(&fresh, new_slot_count);

    const u32 mask = static_cast<u32>(new_slot_count - 1);
    Entry *data    = entries->data;
    for (usize entry_index = 0; entry_index < entries->size; entry_index += 1) {
        const u32 hashed = data[entry_index].hash;
        u32 index = hashed & mask;
        u32 step = 1;
        bool placed = false;
        for (usize probes = 0; probes < new_slot_count; probes += 1) {
            if (fresh.data[index] == HASH_SLOT_EMPTY) {
                fresh.data[index] = static_cast<u32>(entry_index) + HASH_SLOT_FIRST_LIVE;
                data[entry_index].slot = index;
                placed = true;
                break;
            }
            advance_probe(&index, &step, mask);
        }
        if (!placed) [[unlikely]] {
            destroy(&fresh);
            NOSTD_ASSERT(false, "Hash table probe did not finish (slots: %)!", new_slot_count);
            NOSTD_PANIC("Hash table probe did not finish!");
        }
    }

    nostd::Array<u32> previous = *slots;
    *slots = fresh;
    fresh.data      = nullptr;
    fresh.size      = 0;
    fresh.capacity  = 0;
    fresh.allocator = {};
    destroy(&previous);
    *slots_filled = entries->size;
}

template <typename Entry>
constexpr void ensure_space_for_one(nostd::Array<Entry> *entries, nostd::Array<u32> *slots, usize *slots_filled) noexcept {
    NOSTD_ASSERT(entries != nullptr);
    NOSTD_ASSERT(slots != nullptr);
    NOSTD_ASSERT(slots_filled != nullptr);
    if (!load_exceeded(*slots_filled, slots->size)) [[likely]] {
        return;
    }

    usize new_count = HASH_TABLE_MIN_SLOTS;
    if (slots->size > 0) {
        usize doubled_count = 0;
        if (!try_multiply(&doubled_count, entries->size, usize{2})) [[unlikely]] {
            NOSTD_ASSERT(false, "Hash table count (%) is too large!", entries->size);
            NOSTD_PANIC("Hash table count is too large!");
        }
        // Same size drops tombstones when the live entries would still fit after a doubling.
        if (!load_exceeded(doubled_count, slots->size)) {
            new_count = slots->size;
        } else {
            usize doubled_slots = 0;
            if (!try_multiply(&doubled_slots, slots->size, usize{2})) [[unlikely]] {
                NOSTD_ASSERT(false, "Hash table slot count (%) exceeds u32!", slots->size);
                NOSTD_PANIC("Hash table slot count exceeds u32!");
            }
            new_count = doubled_slots;
        }
    }
    if (new_count < HASH_TABLE_MIN_SLOTS) new_count = HASH_TABLE_MIN_SLOTS;
    rehash(entries, slots, slots_filled, new_count);
}

// One probe when the key is present or the table has room. A new key in a full
// table probes, rebuilds, then probes again.
template <typename Entry, typename Key, typename Hasher, typename Equal>
[[nodiscard]] constexpr auto find_write_spot(
        nostd::Array<Entry> *entries,
        nostd::Array<u32> *slots,
        usize *slots_filled,
        const Key &key,
        const Hasher &hasher,
        const Equal &equal) noexcept -> Hash_Write_Spot<Entry> {
    NOSTD_ASSERT(entries != nullptr);
    NOSTD_ASSERT(slots != nullptr);
    NOSTD_ASSERT(slots_filled != nullptr);

    const u32 hashed = get_slot_hash(hasher, key);
    if (slots->size > 0 && !load_exceeded(*slots_filled, slots->size)) [[likely]] {
        const auto place = find_insert_slot(*entries, *slots, hashed, key, equal);
        return {
            .hash             = hashed,
            .slot             = place.slot,
            .entry            = place.entry,
            .found            = place.found,
            .reused_tombstone = place.reused_tombstone,
        };
    }

    if (slots->size > 0) {
        const auto found = find_slot(to_slice(*entries), to_slice(*slots), hashed, key, equal);
        if (found.found) return {.hash = hashed, .entry = found.entry, .found = true};
    }

    ensure_space_for_one(entries, slots, slots_filled);
    const auto place = find_insert_slot(*entries, *slots, hashed, key, equal);
    return {
        .hash             = hashed,
        .slot             = place.slot,
        .entry            = place.entry,
        .found            = place.found,
        .reused_tombstone = place.reused_tombstone,
    };
}

template <typename Entry>
constexpr u32 place_entry(
        nostd::Array<Entry> *entries,
        nostd::Array<u32> *slots,
        usize *slots_filled,
        const Entry &entry,
        bool reused_tombstone) noexcept {
    NOSTD_ASSERT(entries != nullptr);
    NOSTD_ASSERT(slots != nullptr);
    NOSTD_ASSERT(slots_filled != nullptr);
    if (entries->size > static_cast<usize>(U32_MAX) - 2) [[unlikely]] {
        NOSTD_ASSERT(false, "Hash table entry index exceeds u32 (size: %)!", entries->size);
        NOSTD_PANIC("Hash table entry index exceeds u32!");
    }

    const Entry saved = entry;
    if (saved.slot >= slots->size) [[unlikely]] {
        NOSTD_ASSERT(false, "Hash table slot (%) is out of range (slots: %)!", saved.slot, slots->size);
        NOSTD_PANIC("Hash table slot is out of range!");
    }

    const u32 occupied = slots->data[saved.slot];
    if (reused_tombstone) {
        if (occupied != HASH_SLOT_REMOVED) [[unlikely]] {
            NOSTD_ASSERT(false, "Hash table slot (%) is not removed!", saved.slot);
            NOSTD_PANIC("Hash table slot is not removed!");
        }
    } else if (occupied != HASH_SLOT_EMPTY) [[unlikely]] {
        NOSTD_ASSERT(false, "Hash table slot (%) is not empty!", saved.slot);
        NOSTD_PANIC("Hash table slot is not empty!");
    }

    append(entries, saved);
    const u32 index         = static_cast<u32>(entries->size - 1);
    slots->data[saved.slot] = index + HASH_SLOT_FIRST_LIVE;
    if (!reused_tombstone) *slots_filled += 1;
    return index;
}

template <typename Entry>
constexpr void remove_entry_at(nostd::Array<Entry> *entries, nostd::Array<u32> *slots, u32 entry_index) noexcept {
    NOSTD_ASSERT(entries != nullptr);
    NOSTD_ASSERT(slots != nullptr);
    if (entry_index >= entries->size) [[unlikely]] {
        NOSTD_ASSERT(false, "Hash table entry (%) is out of range (size: %)!", entry_index, entries->size);
        NOSTD_PANIC("Hash table entry is out of range!");
    }

    const u32 last       = static_cast<u32>(entries->size - 1);
    const u32 slot_index = entries->data[entry_index].slot;
    if (slot_index >= slots->size) [[unlikely]] {
        NOSTD_ASSERT(false, "Hash table slot (%) is out of range (slots: %)!", slot_index, slots->size);
        NOSTD_PANIC("Hash table slot is out of range!");
    }

    slots->data[slot_index] = HASH_SLOT_REMOVED;
    if (entry_index != last) {
        entries->data[entry_index] = entries->data[last];
        const u32 moved_slot       = entries->data[entry_index].slot;
        if (moved_slot >= slots->size) [[unlikely]] {
            NOSTD_ASSERT(false, "Hash table slot (%) is out of range (slots: %)!", moved_slot, slots->size);
            NOSTD_PANIC("Hash table slot is out of range!");
        }
        slots->data[moved_slot] = entry_index + HASH_SLOT_FIRST_LIVE;
    }
    entries->size -= 1;
}

template <typename Entry>
constexpr void reserve_hash_storage(
        nostd::Array<Entry> *entries,
        nostd::Array<u32> *slots,
        usize *slots_filled,
        usize count) noexcept {
    NOSTD_ASSERT(entries != nullptr);
    NOSTD_ASSERT(slots != nullptr);
    NOSTD_ASSERT(slots_filled != nullptr);
    if (count <= entries->size) return;

    reserve(entries, count);
    // count is greater than size, so the difference cannot overflow.
    const usize additional = subtract(count, entries->size);
    usize worst = 0;
    if (!try_add(&worst, *slots_filled, additional)) [[unlikely]] {
        NOSTD_ASSERT(false, "Hash table slot count exceeds u32 (filled: %, extra: %)!", *slots_filled, additional);
        NOSTD_PANIC("Hash table slot count exceeds u32!");
    }

    // worst is at least 1 here. The last insert checks the filled count before it lands.
    if (slots->size > 0 && !load_exceeded(worst - 1, slots->size)) return;

    usize needed = get_slot_count_for(count);
    if (needed < slots->size) needed = slots->size;
    rehash(entries, slots, slots_filled, needed);
}

template <typename Entry>
constexpr void shrink_hash_storage(nostd::Array<Entry> *entries, nostd::Array<u32> *slots, usize *slots_filled) noexcept {
    NOSTD_ASSERT(entries != nullptr);
    NOSTD_ASSERT(slots != nullptr);
    NOSTD_ASSERT(slots_filled != nullptr);

    shrink_to_fit(entries);
    if (entries->size == 0) {
        clear(slots);
        shrink_to_fit(slots);
        *slots_filled = 0;
        return;
    }

    const usize needed = get_slot_count_for(entries->size);
    if (needed != slots->size) rehash(entries, slots, slots_filled, needed);
    shrink_to_fit(slots);
}

template <typename Entry, typename Hasher, typename Equal>
[[nodiscard]] constexpr bool are_slots_valid(
        Slice<const Entry> entries,
        Slice<const u32> slots,
        usize slots_filled,
        const Hasher &hasher,
        const Equal &equal) noexcept {
    if (slots.size == 0) return entries.size == 0 && slots_filled == 0;
    if (slots.data == nullptr || !is_power_of_two(slots.size) || slots.size < HASH_TABLE_MIN_SLOTS) return false;
    if (slots.size - 1 > U32_MAX) return false;
    if (entries.size > slots.size || entries.size > static_cast<usize>(U32_MAX) - 1) return false;
    if (entries.size > 0 && entries.data == nullptr) return false;
    if (slots_filled > slots.size) return false;

    if (slots_filled > 0 && load_exceeded(slots_filled - 1, slots.size)) return false;

    usize live    = 0;
    usize removed = 0;
    for (usize index = 0; index < slots.size; index += 1) {
        const u32 slot = slots.data[index];
        if (slot == HASH_SLOT_EMPTY) continue;
        if (slot == HASH_SLOT_REMOVED) {
            removed += 1;
            continue;
        }
        if (slot < HASH_SLOT_FIRST_LIVE) return false;
        const u32 entry_index = slot - HASH_SLOT_FIRST_LIVE;
        if (entry_index >= entries.size) return false;
        if (entries.data[entry_index].slot != index) return false;
        live += 1;
    }
    if (live != entries.size || live + removed != slots_filled) return false;

    for (usize index = 0; index < entries.size; index += 1) {
        const Entry &entry = entries.data[index];
        if (entry.hash != get_slot_hash(hasher, entry.key)) return false;
        if (entry.slot >= slots.size) return false;
        if (slots.data[entry.slot] != static_cast<u32>(index) + HASH_SLOT_FIRST_LIVE) return false;

        const auto found = find_slot(entries, slots, entry.hash, entry.key, equal);
        if (!found.found || found.entry != index) return false;
    }
    return true;
}

template <typename Entry, typename Hasher, typename Equal>
[[nodiscard]] constexpr bool are_slots_valid(
        const nostd::Array<Entry> &entries,
        const nostd::Array<u32> &slots,
        usize slots_filled,
        const Hasher &hasher,
        const Equal &equal) noexcept {
    return are_slots_valid(
            static_cast<Slice<const Entry>>(entries),
            static_cast<Slice<const u32>>(slots),
            slots_filled,
            hasher,
            equal);
}

} // namespace detail

} // namespace nostd
