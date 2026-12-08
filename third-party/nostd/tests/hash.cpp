#include <nostd/array.hpp>
#include <nostd/hash.hpp>
#include <nostd/slice.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>

#include "check.hpp"

using namespace nostd;

enum class Sample_Kind : u16 {
    NONE = 0,
    FILE = 4,
};

constexpr char16 wide_a[]        = {char16{'a'}, char16{0}};
constexpr u8 wide_a_bytes[]      = {u8{'a'}, 0};
constexpr u8 wide_a_swapped[]    = {0, u8{'a'}};
constexpr char32 code_a[]        = {char32{'a'}, char32{0}};
constexpr u8 code_a_bytes[]      = {u8{'a'}, 0, 0, 0};
constexpr char foobar_chars[]    = {'f', 'o', 'o', 'b', 'a', 'r'};
constexpr s8 negative_byte[]     = {-1};
constexpr u8 negative_bits[]     = {0xFF};
constexpr u8 word_zeros[8]       = {};
constexpr u32 pair[]             = {1u, 2u};
constexpr u32 swapped[]          = {2u, 1u};
constexpr u32 just_zero[]        = {0u};
constexpr u32 prefix[]           = {1u};
constexpr f32 positive_zeros[]   = {0.0f, 0.0f};
constexpr f32 mixed_zeros[]      = {0.0f, -0.0f};
constexpr u8 byte_pair[]         = {1, 2};

struct Point {
    s32 x;
    s32 y;
};

struct Pair {
    Point left;
    Point right;
};

struct Secret {
    s32 visible;
    s32 hidden;
};

struct Unhashed {
    s32 value;
};

[[nodiscard]] constexpr u64 hash(const Point &value) noexcept {
    return hash_fields(value.x, value.y);
}

[[nodiscard]] constexpr u64 hash(const Pair &value) noexcept {
    return hash_fields(value.left, value.right);
}

[[nodiscard]] constexpr u64 hash(const Secret &value) noexcept {
    return hash(value.visible);
}

constexpr Point point_pair[] = {{1, 2}, {3, 4}};

constexpr bool hashes_work() noexcept {
    if (fnv1a_hash("", 0) != FNV_64_OFFSET_BIAS) return false;
    if (fnv1a_hash("a", 1) != 0xaf63dc4c8601ec8cull) return false;
    if (fnv1a_hash("foobar", 6) != 0x85944171f73967e8ull) return false;
    if (fnv1a_hash("bar", 3, fnv1a_hash("foo", 3)) != fnv1a_hash("foobar", 6)) return false;
    if (fnv1a_hash(u64{0}) != 0xaf63bd4c8601b7dfull) return false;

    if (fnv1a_hash32("", 0) != FNV_32_OFFSET_BIAS) return false;
    if (fnv1a_hash32("a", 1) != 0xe40c292cu) return false;
    if (fnv1a_hash32("foobar", 6) != 0xbf9cf968u) return false;

    if (djb2_hash("", 0) != HASH_INIT) return false;
    if (djb2_hash("hello", 5) != 0x0f923099u) return false;
    if (djb2_hash("foobar", 6) != 0xfde460beu) return false;
    if (djb2_hash("foo2", 4) - djb2_hash("foo1", 4) != 1) return false;
    if (djb2_hash("bar", 3, djb2_hash("foo", 3)) != djb2_hash("foobar", 6)) return false;

    if (sdbm_hash("", 0) != HASH_INIT) return false;
    if (sdbm_hash("a", 1) != 0x150a2c9cu) return false;
    if (sdbm_hash("foobar", 6) != 0x5aaab892u) return false;
    if (sdbm_hash("foo2", 4) - sdbm_hash("foo1", 4) != 1) return false;

    if (knuth_hash(0) != 0) return false;
    if (knuth_hash(1) != KNUTH_GOLDEN_RATIO_64) return false;
    if (combine_hashes(1, 2) != 0x9e3779b97f4a7c17ull) return false;
    if (combine_hashes(1, 2) == combine_hashes(2, 1)) return false;
    if (fold_hash(0x85944171f73967e8ull) != (0x85944171u ^ 0xf73967e8u)) return false;

    if (hash(u64{0}) != 0) return false;
    if (hash(u32{1}) != KNUTH_GOLDEN_RATIO_64) return false;
    if (hash(1L) != KNUTH_GOLDEN_RATIO_64) return false;
    if (hash(1UL) != KNUTH_GOLDEN_RATIO_64) return false;
    if (hash(s8{-1}) != knuth_hash(0xFFull)) return false;
    if (hash(s32{-1}) != knuth_hash(0xFFFFFFFFull)) return false;
    if (hash(s8{-1}) == hash(s32{-1})) return false;
    if (hash(false) != 0) return false;
    if (hash(true) != KNUTH_GOLDEN_RATIO_64) return false;
    if (hash('A') != knuth_hash(u8{'A'})) return false;
    if (hash(static_cast<char>(0xFF)) != knuth_hash(0xFFull)) return false;

    if (hash(Sample_Kind::FILE) != hash(u16{4})) return false;
    if (hash(Sample_Kind::NONE) != 0) return false;

    if (hash(nullptr) != 0) return false;
    if (hash(static_cast<int *>(nullptr)) != 0) return false;

    if (hash(0.0f) != 0) return false;
    if (hash(-0.0f) != hash(0.0f)) return false;
    if (hash(-0.0) != hash(0.0)) return false;
    if (hash(1.0f) != knuth_hash(0x3F800000ull)) return false;
    if (hash(1.0) != knuth_hash(0x3FF0000000000000ull)) return false;
    if (hash(bit_cast<f32>(0x7FC00000u)) == hash(bit_cast<f32>(0x7FC00001u))) return false;
    if (hash(bit_cast<f32>(0x7F800000u)) == hash(bit_cast<f32>(0xFF800000u))) return false;

    if (hash("") != FNV_64_OFFSET_BIAS) return false;
    if (hash(String_View{}) != FNV_64_OFFSET_BIAS) return false;
    if (hash("a") != 0xaf63dc4c8601ec8cull) return false;
    if (hash("foobar") != 0x85944171f73967e8ull) return false;
    if (hash(String_View{"foobar"}) != hash("foobar")) return false;
    if (hash("foo2") - hash("foo1") == 1) return false;
    if (fnv1a_hash(String_View{"foobar"}) != hash("foobar")) return false;

    if (hash(String_View16{wide_a}) != fnv1a_hash(wide_a_bytes, 2)) return false;
    if (hash(String_View16{wide_a}) == fnv1a_hash(wide_a_swapped, 2)) return false;
    if (hash(String_View32{code_a}) != fnv1a_hash(code_a_bytes, 4)) return false;
    if (hash(create_slice(foobar_chars, 6)) != hash("foobar")) return false;

    if (hash(negative_byte) != hash(negative_bits)) return false;
    if (hash(negative_byte) != fnv1a_hash(negative_bits, 1)) return false;
    if (hash(s8{-1}) == hash(negative_byte)) return false;
    if (fnv1a_hash(u64{0}) == fnv1a_hash(word_zeros, 8)) return false;

    if (hash(pair) != combine_hashes(combine_hashes(knuth_hash(2), hash(1u)), hash(2u))) return false;
    if (hash(pair) == hash(swapped)) return false;
    if (hash(prefix) == hash(pair)) return false;
    if (hash(just_zero) == 0) return false;
    if (hash(create_slice(static_cast<const u32 *>(nullptr), 0)) != 0) return false;
    if (hash_range(pair, 2) != hash(pair)) return false;
    if (hash(positive_zeros) != hash(mixed_zeros)) return false;
    if (hash(byte_pair) != fnv1a_hash(byte_pair, 2)) return false;

    if (!Is_Struct<Point>) return false;
    if (!Is_Hashable<s32>) return false;
    if (!Is_Hashable<const s32 &>) return false;
    if (!Is_Hashable<Sample_Kind>) return false;
    if (!Is_Hashable<f64>) return false;
    if (!Is_Hashable<int *>) return false;
    if (!Is_Hashable<String_View>) return false;
    if (!Is_Hashable<Point>) return false;
    if (!Is_Hashable<Pair>) return false;
    if (!Is_Hashable<Secret>) return false;
    if (Is_Hashable<Unhashed>) return false;
    if (hash(Point{1, 2}) != hash_fields(s32{1}, s32{2})) return false;
    if (hash(Point{1, 2}) == hash(Point{2, 1})) return false;
    if (hash(Point{0, 0}) == hash(s32{0})) return false;
    if (hash(Pair{Point{1, 2}, Point{3, 4}}) != hash_fields(Point{1, 2}, Point{3, 4})) return false;
    if (hash(point_pair) != combine_hashes(combine_hashes(knuth_hash(2), hash(Point{1, 2})), hash(Point{3, 4}))) {
        return false;
    }
    if (hash(Secret{1, 2}) != hash(s32{1})) return false;
    if (hash(Secret{1, 9}) != hash(Secret{1, 8})) return false;
    return true;
}

void test_hash() {
    CHECK(hashes_work());

    int left  = 0;
    int right = 0;
    CHECK(hash(&left) != hash(&right));
    CHECK(hash(&left) == knuth_hash(bit_cast<uptr>(&left)));

    Static_String<4> text{};
    append(&text, "ab");
    CHECK(hash(text) == hash("ab"));

    Static_Array<u32, 4> numbers{};
    append(&numbers, u32{1});
    append(&numbers, u32{2});
    CHECK(hash(numbers) == hash(pair));

    String owned = create_string("ab");
    CHECK(hash(owned) == hash("ab"));
    destroy(&owned);
}
