#include <nostd/slice.hpp>

#include <nostd/types.hpp>
#include <nostd/meta.hpp>

#include "check.hpp"

using namespace nostd;

void test_slice() {
    constexpr int data[]   = {1, 2, 3, 2, 3};
    constexpr int suffix[] = {2, 3};
    auto view              = create_slice(data, 5);
    advance(&view, 1);
    CHECK(view.size == 4 && view.data[0] == 2);
    retract(&view, 1);
    CHECK(view.size == 3 && view.data == data + 1);

    auto full = create_slice(data, 5);
    CHECK(try_get(full, 0) != nullptr && *try_get(full, 0) == 1);
    CHECK(try_get(full, full.size) == nullptr);
    auto part = slice(full, 1, 2);
    CHECK(part.size == 2 && part.data[0] == 2 && part.data[1] == 3);
    const Find_Index two = find_index(full, 2);
    CHECK(two.found && two.index == 1);
    const Find_Index suffix_at = find_index(full, create_slice(suffix, 2));
    CHECK(suffix_at.found && suffix_at.index == 1);
    const int *no_data = nullptr;
    const Find_Index empty_needle = find_index(full, create_slice(no_data, 0));
    CHECK(empty_needle.found && empty_needle.index == 0);
    CHECK(begins_with(slice(full, 1), create_slice(suffix, 2)));
    CHECK(ends_with(full, create_slice(suffix, 2)));
    CHECK(compare(create_slice(suffix, 2), create_slice(data + 3, 2)) == 0);
    CHECK(compare(create_slice(data, 2), create_slice(suffix, 2)) < 0);
    CHECK(min(full) == 1);
    CHECK(max(full) == 3);
    CHECK(count(full, 2) == 2);

    constexpr int same[]  = {1, 2, 3, 2, 3};
    constexpr int other[] = {1, 2, 3, 2, 4};
    CHECK(full == create_slice(same, 5));
    CHECK(full != create_slice(other, 5));
    CHECK(create_slice(data, 1) != create_slice(data, 2));

    int dest[] = {1, 2, 3, 4};
    copy(create_slice(dest, 4), create_slice(suffix, 2));
    CHECK(dest[0] == 2 && dest[1] == 3 && dest[2] == 3);

    fill(create_slice(dest, 3), 7);
    CHECK(dest[0] == 7 && dest[1] == 7 && dest[2] == 7 && dest[3] == 4);

    constexpr u32 value = 0xA1B2C3D4u;
    u32 restored        = 0;
    auto encoded        = as_bytes(create_slice(&value, 1));
    auto decoded        = as_bytes(create_slice(&restored, 1));
    CHECK(encoded.size == sizeof(u32));
    copy(decoded, encoded);
    CHECK(restored == value);

    constexpr u32 frozen  = 1;
    auto frozen_bytes     = as_bytes(create_slice(&frozen, 1));
    constexpr bool byte_view_is_const = Is_Same<decltype(frozen_bytes), Slice<const u8>>;
    CHECK(byte_view_is_const);
    CHECK(frozen_bytes.size == sizeof(frozen));

    CHECK(full[0] == 1);
    CHECK(full[4] == 3);
    constexpr  int frozen_items[] = {4, 5};
    CHECK(create_slice(frozen_items, 2)[1] == 5);

    int sum = 0;
    for (int item : create_slice(data, 3)) {
        sum += item;
    }
    CHECK(sum == 6);

    int mutable_items[]          = {1, 2, 3};
    Slice<int> mutable_view      = create_slice(mutable_items, 3);
    Slice<const int> const_view  = mutable_view;
    CHECK(const_view.size == 3 && const_view[0] == 1 && const_view.data == mutable_view.data);
}
