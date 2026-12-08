#pragma once

#include <nostd/types.hpp>
#include <nostd/assert.hpp>
#include <nostd/panic.hpp>
#include <nostd/hash.hpp>

namespace nostd {

template <usize N>
struct Bit_Set {
    static_assert(N > 0, "Bit_Set size must be greater than 0!");

    static constexpr usize BIT_COUNT   = N;
    static constexpr usize BYTE_COUNT  = N / 8 + (N % 8 != 0);
    static constexpr u8 LAST_BYTE_MASK = static_cast<u8>(0xFFu >> ((8 - N % 8) % 8));

    u8 bytes[BYTE_COUNT] = {};

    [[nodiscard]] constexpr bool operator[](usize index) const noexcept;
};

template <usize N>
struct Bit_Set_Iterator {
    const Bit_Set<N> *set = nullptr;
    usize index           = 0;
};

template <usize N>
constexpr void clear(Bit_Set<N> *set) noexcept {
    NOSTD_ASSERT(set != nullptr);
    *set = {};
}

template <usize N>
[[nodiscard]] constexpr bool Bit_Set<N>::operator[](usize index) const noexcept {
    if (index >= N) [[unlikely]] {
        NOSTD_ASSERT(false, "Bit_Set index (%) is out of bounds (size: %)!", index, N);
        NOSTD_PANIC("Bit_Set index is out of bounds!");
    }
    return (bytes[index / 8] & (1u << (index % 8))) != 0;
}

template <usize N>
[[nodiscard]] constexpr bool operator==(const Bit_Set<N> &left, const Bit_Set<N> &right) noexcept {
    constexpr usize last_byte = Bit_Set<N>::BYTE_COUNT - 1;
    for (usize index = 0; index < last_byte; index += 1) {
        if (left.bytes[index] != right.bytes[index]) return false;
    }
    return ((left.bytes[last_byte] ^ right.bytes[last_byte]) & Bit_Set<N>::LAST_BYTE_MASK) == 0;
}

template <usize N>
constexpr void set_bit(Bit_Set<N> *set, usize index, bool value = true) noexcept {
    NOSTD_ASSERT(set != nullptr);
    if (index >= N) [[unlikely]] {
        NOSTD_ASSERT(false, "Bit_Set index (%) is out of bounds (size: %)!", index, N);
        NOSTD_PANIC("Bit_Set index is out of bounds!");
    }
    const usize byte_index = index / 8;
    const u32 mask         = 1u << (index % 8);
    set->bytes[byte_index] = static_cast<u8>((set->bytes[byte_index] & ~mask) | (value ? mask : 0u));
}

template <usize N>
constexpr auto operator++(Bit_Set_Iterator<N> &iterator) noexcept -> Bit_Set_Iterator<N> & {
    iterator.index += 1;
    return iterator;
}

template <usize N>
[[nodiscard]] constexpr auto operator++(
        Bit_Set_Iterator<N> &iterator,
        int) noexcept -> Bit_Set_Iterator<N> {
    const Bit_Set_Iterator<N> previous = iterator;
    ++iterator;
    return previous;
}

template <usize N>
[[nodiscard]] constexpr auto operator+(
        Bit_Set_Iterator<N> iterator,
        ssize offset) noexcept -> Bit_Set_Iterator<N> {
    NOSTD_ASSERT(offset >= -static_cast<ssize>(iterator.index));
    NOSTD_ASSERT(offset <= static_cast<ssize>(N - iterator.index));
    if (offset >= 0) iterator.index += static_cast<usize>(offset);
    else             iterator.index -= static_cast<usize>(-(offset + 1)) + 1;
    return iterator;
}

template <usize N>
[[nodiscard]] constexpr auto operator-(
        Bit_Set_Iterator<N> iterator,
        ssize offset) noexcept -> Bit_Set_Iterator<N> {
    NOSTD_ASSERT(offset <= static_cast<ssize>(iterator.index));
    NOSTD_ASSERT(offset >= -static_cast<ssize>(N - iterator.index));
    if (offset >= 0) iterator.index -= static_cast<usize>(offset);
    else             iterator.index += static_cast<usize>(-(offset + 1)) + 1;
    return iterator;
}

template <usize N>
[[nodiscard]] constexpr bool operator*(const Bit_Set_Iterator<N> &iterator) noexcept {
    return (*iterator.set)[iterator.index];
}

template <usize N>
[[nodiscard]] constexpr bool operator==(
        const Bit_Set_Iterator<N> &left,
        const Bit_Set_Iterator<N> &right) noexcept {
    return left.set == right.set && left.index == right.index;
}

template <usize N>
[[nodiscard]] constexpr auto begin(const Bit_Set<N> &set) noexcept -> Bit_Set_Iterator<N> {
    return {.set = &set, .index = 0};
}

template <usize N>
[[nodiscard]] constexpr auto end(const Bit_Set<N> &set) noexcept -> Bit_Set_Iterator<N> {
    return {.set = &set, .index = N};
}

template <usize N>
[[nodiscard]] constexpr u64 hash(const Bit_Set<N> &set) noexcept {
    constexpr usize last_byte = Bit_Set<N>::BYTE_COUNT - 1;
    u64 result = fnv1a_hash(static_cast<u64>(N));
    for (usize index = 0; index < last_byte; index += 1) {
        result = fnv1a_hash(set.bytes[index], result);
    }
    return fnv1a_hash(static_cast<u64>(set.bytes[last_byte] & Bit_Set<N>::LAST_BYTE_MASK), result);
}

} // namespace nostd
