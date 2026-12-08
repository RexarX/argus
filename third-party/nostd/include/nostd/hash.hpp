#pragma once

#include <nostd/assert.hpp>
#include <nostd/bit.hpp>
#include <nostd/meta.hpp>
#include <nostd/types.hpp>

namespace nostd {

// djb2's usual start. sdbm uses it too.
inline constexpr u32 HASH_INIT             = 5381;
inline constexpr u32 FNV_32_PRIME          = 0x01000193u;
inline constexpr u32 FNV_32_OFFSET_BIAS    = 0x811c9dc5u;
inline constexpr u64 FNV_64_PRIME          = 0x100000001b3ull;
inline constexpr u64 FNV_64_OFFSET_BIAS    = 0xcbf29ce484222325ull;
inline constexpr u64 KNUTH_GOLDEN_RATIO_64 = 11400714819323198485ull;

namespace detail {

enum class Byte_Hash_Kind : u8 {
    FNV1A_64,
    FNV1A_32,
    DJB2,
    SDBM,
};

// Zero-extends the object bits. An enum converts to the unsigned integer of
// its width, which keeps a negative underlying value intact.
template <typename T>
[[nodiscard]] constexpr u64 unsigned_bits(T value) noexcept {
    using Value = Remove_CVRef_Type<T>;
    static_assert(
            Is_Integer<Value> || Is_Bool<Value> || Is_Character<Value> || Is_Enum<Value>,
            "unsigned_bits expects an integer, bool, character, or enum!");

    if constexpr (sizeof(Value) == 1) {
        return static_cast<u8>(value);
    } else if constexpr (sizeof(Value) == 2) {
        return static_cast<u16>(value);
    } else if constexpr (sizeof(Value) == 4) {
        return static_cast<u32>(value);
    } else {
        static_assert(sizeof(Value) == 8, "Hash values wider than 64 bits are not supported!");
        return static_cast<u64>(value);
    }
}

// Code units are fed little-endian, one byte at a time, so a char16/char32
// hash does not depend on the machine's endianness.
template <Byte_Hash_Kind Kind, typename Unit, typename Hash>
[[nodiscard]] constexpr Hash hash_units(const Unit *data, usize count, Hash hash) noexcept {
    static_assert(sizeof(Remove_CVRef_Type<Unit>) <= 8, "Hash values wider than 64 bits are not supported!");
    NOSTD_ASSERT(data != nullptr || count == 0);

    for (usize index = 0; index < count; index += 1) {
        const u64 bits          = unsigned_bits(data[index]);
        constexpr u32 bit_count = sizeof(Remove_CVRef_Type<Unit>) * 8;
        for (u32 shift = 0; shift < bit_count; shift += 8) {
            const u8 byte = static_cast<u8>(bits >> shift);
            if constexpr (Kind == Byte_Hash_Kind::FNV1A_64) {
                hash ^= byte;
                hash *= FNV_64_PRIME;
            } else if constexpr (Kind == Byte_Hash_Kind::FNV1A_32) {
                hash ^= byte;
                hash *= FNV_32_PRIME;
            } else if constexpr (Kind == Byte_Hash_Kind::DJB2) {
                // hash * 33 + byte
                hash = static_cast<Hash>(((hash << 5) + hash) + byte);
            } else {
                static_assert(Kind == Byte_Hash_Kind::SDBM);
                // hash * 65599 + byte, and 65599 = 2^16 + 2^6 - 1.
                hash = static_cast<Hash>(((hash << 16) + (hash << 6) - hash) + byte);
            }
        }
    }
    return hash;
}

} // namespace detail

// hash = hash * 65599 + byte. Sequential trailing bytes stay sequential.
// fnv1a_hash is the better default for a byte string.
template <typename T>
    requires (sizeof(Remove_CVRef_Type<T>) == 1)
[[nodiscard]] constexpr u32 sdbm_hash(const T *data, usize size, u32 hash = HASH_INIT) noexcept {
    return detail::hash_units<detail::Byte_Hash_Kind::SDBM>(data, size, hash);
}

// hash = hash * 33 + byte. Same sequential-tail behavior as sdbm_hash.
template <typename T>
    requires (sizeof(Remove_CVRef_Type<T>) == 1)
[[nodiscard]] constexpr u32 djb2_hash(const T *data, usize size, u32 hash = HASH_INIT) noexcept {
    return detail::hash_units<detail::Byte_Hash_Kind::DJB2>(data, size, hash);
}

// Mixes one word. This is not the hash of that word's bytes.
[[nodiscard]] constexpr u64 fnv1a_hash(u64 value, u64 hash = FNV_64_OFFSET_BIAS) noexcept {
    hash ^= value;
    return hash * FNV_64_PRIME;
}

// FNV-1a over bytes. `T` is one byte so a wider pointer cannot silently hash
// the wrong number of bytes; cast a raw buffer to const u8 *. Pass the previous
// result as `hash` to continue the same byte string.
template <typename T>
    requires (sizeof(Remove_CVRef_Type<T>) == 1)
[[nodiscard]] constexpr u64 fnv1a_hash(const T *data, usize size, u64 hash = FNV_64_OFFSET_BIAS) noexcept {
    return detail::hash_units<detail::Byte_Hash_Kind::FNV1A_64>(data, size, hash);
}

template <typename T>
    requires (sizeof(Remove_CVRef_Type<T>) == 1)
[[nodiscard]] constexpr u32 fnv1a_hash32(const T *data, usize size, u32 hash = FNV_32_OFFSET_BIAS) noexcept {
    return detail::hash_units<detail::Byte_Hash_Kind::FNV1A_32>(data, size, hash);
}

// Multiplicative hash. Shift the result down to the width you need.
// Masking keeps the low bits, which are a worse mix than the high bits.
[[nodiscard]] constexpr u64 knuth_hash(u64 value) noexcept {
    return KNUTH_GOLDEN_RATIO_64 * value;
}

// Folds `right` into `left`. hash() does not take a running hash: a seed
// argument would have to be understood by every algorithm, and bolting one
// onto an existing hash mixes poorly.
[[nodiscard]] constexpr u64 combine_hashes(u64 left, u64 right) noexcept {
    return left * KNUTH_GOLDEN_RATIO_64 + right;
}

// Xor-fold to 32 bits. Prefer this over keeping the low half of an FNV hash.
[[nodiscard]] constexpr u32 fold_hash(u64 value) noexcept {
    return static_cast<u32>(value ^ (value >> 32));
}

template <typename T>
    requires (Is_Integer<T> || Is_Bool<T> || Is_Character<T> || Is_Enum<T>)
[[nodiscard]] constexpr u64 hash(T value) noexcept {
    return knuth_hash(detail::unsigned_bits(value));
}

namespace detail {

[[nodiscard]] inline u64 hash_pointer(const void *value) noexcept {
    return knuth_hash(static_cast<u64>(reinterpret_cast<uptr>(value)));
}

} // namespace detail

// The address, not the bytes it points at. Not a template: MSVC ranks a
// pointer template as ambiguous with the character-array overload, so a
// string literal would not reliably hash its characters.
// A const char * without a length is still an address. A character array
// hashes its code units.
[[nodiscard]] constexpr u64 hash(const void *value) noexcept {
    if consteval {
        if (value == nullptr) return 0;
    }
    return detail::hash_pointer(value);
}

[[nodiscard]] constexpr u64 hash(decltype(nullptr)) noexcept {
    return knuth_hash(0);
}

// -0 compares equal to +0, so they share a hash. NaN payloads stay distinct.
[[nodiscard]] constexpr u64 hash(f32 value) noexcept {
    u32 bits = bit_cast<u32>(value);
    if (bits == 0x80000000u) bits = 0;
    return knuth_hash(bits);
}

[[nodiscard]] constexpr u64 hash(f64 value) noexcept {
    u64 bits = bit_cast<u64>(value);
    if (bits == 0x8000000000000000ull) bits = 0;
    return knuth_hash(bits);
}

// One-byte values use FNV-1a. Wider values mix hash() of each element, seeded
// with the count. `data` may be null only when `count` is 0.
template <typename T>
[[nodiscard]] constexpr u64 hash_range(const T *data, usize count) noexcept;

// One trailing NUL is dropped.
template <Is_Character T, usize N>
[[nodiscard]] constexpr u64 hash(const T (&literal)[N]) noexcept {
    const usize size = literal[N - 1] == T{} ? N - 1 : N;
    return detail::hash_units<detail::Byte_Hash_Kind::FNV1A_64>(literal, size, FNV_64_OFFSET_BIAS);
}

template <typename T, usize N>
    requires (!Is_Character<T>)
[[nodiscard]] constexpr u64 hash(const T (&values)[N]) noexcept {
    return hash_range(static_cast<const T *>(values), N);
}

// Seeded with the field count, then each hash() result. A custom struct is
// hashed by hash(const Type &) that the user writes; call this from there.
template <typename... Fields>
[[nodiscard]] constexpr u64 hash_fields(const Fields &...fields) noexcept {
    u64 result = knuth_hash(sizeof...(Fields));
    ((result = combine_hashes(result, hash(fields))), ...);
    return result;
}

template <typename T>
[[nodiscard]] constexpr u64 hash_range(const T *data, usize count) noexcept {
    using Value = Remove_CV_Type<T>;
    if constexpr (Is_Character<Value> || (sizeof(Value) == 1 && (Is_Integer<Value> || Is_Bool<Value>))) {
        return detail::hash_units<detail::Byte_Hash_Kind::FNV1A_64>(data, count, FNV_64_OFFSET_BIAS);
    } else {
        NOSTD_ASSERT(data != nullptr || count == 0);
        u64 result = knuth_hash(static_cast<u64>(count));
        for (usize index = 0; index < count; index += 1) {
            result = combine_hashes(result, hash(data[index]));
        }
        return result;
    }
}

// True when hash(value) can be called.
template <typename T>
concept Is_Hashable = requires(const Remove_CVRef_Type<T> &value) {
    hash(value);
};

// Hash_Table constructs Hasher{} and calls it. The result is stored as a folded u32.
template <typename Hasher, typename T>
concept Is_Hash_Function =
        Is_Default_Constructible<Hasher> &&
        requires(const Hasher &hasher, const Remove_CVRef_Type<T> &value) {
            static_cast<u64>(hasher(value));
        };

// Calls hash(value). Hash_Table uses this when no hash function is named.
struct Default_Hash {
    template <typename T>
    [[nodiscard]] constexpr u64 operator()(const T &value) const noexcept {
        return hash(value);
    }
};

} // namespace nostd
