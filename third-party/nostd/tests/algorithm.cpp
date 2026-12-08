#include <nostd/algorithm.hpp>
#include <nostd/types.hpp>

#include "check.hpp"

using namespace nostd;

namespace {

constexpr bool algorithms_work() noexcept {
    constexpr int source[4] = {1, 2, 3, 4};
    int destination[4]      = {};
    copy(destination, source, 4);
    if (destination[0] != 1 || destination[3] != 4) return false;

    int separate[3] = {};
    move(separate, source, 3);
    if (separate[0] != 1 || separate[2] != 3) return false;

    int forward[6] = {1, 2, 3, 4, 5, 6};
    move(forward, forward + 2, 3);
    if (forward[0] != 3 || forward[1] != 4 || forward[2] != 5 || forward[3] != 4) return false;

    int backward[6] = {1, 2, 3, 4, 5, 6};
    move(backward + 2, backward, 3);
    if (backward[2] != 1 || backward[3] != 2 || backward[4] != 3 || backward[5] != 6) return false;

    fill(destination, 0, 4);
    if (destination[0] != 0 || destination[3] != 0) return false;
    fill(destination, 7, 4);
    if (destination[0] != 7 || destination[3] != 7) return false;

    int aliased[3] = {4, 5, 6};
    fill(aliased, aliased[0], 3);
    if (aliased[0] != 4 || aliased[1] != 4 || aliased[2] != 4) return false;

    int slide[5] = {1, 2, 3, 4, 0};
    shift(slide, 4, 1);
    if (slide[0] != 1 || slide[1] != 1 || slide[2] != 2 || slide[3] != 3 || slide[4] != 4) return false;

    int slide_left[5] = {0, 1, 2, 3, 4};
    shift(slide_left + 1, 4, -1);
    if (slide_left[0] != 1 || slide_left[1] != 2 || slide_left[2] != 3 || slide_left[3] != 4) return false;

    int pair_left  = 1;
    int pair_right = 2;
    swap(&pair_left, &pair_right);
    if (pair_left != 2 || pair_right != 1) return false;
    swap(&pair_left, &pair_left);
    if (pair_left != 2) return false;

    int left_range[3]  = {1, 2, 3};
    int right_range[3] = {4, 5, 6};
    swap(left_range, right_range, 3);
    if (left_range[0] != 4 || left_range[2] != 6 || right_range[0] != 1 || right_range[2] != 3) return false;
    swap(left_range, right_range, 0);
    if (left_range[0] != 4 || right_range[0] != 1) return false;

    int turned[4] = {1, 2, 3, 4};
    reverse(turned, 4);
    if (turned[0] != 4 || turned[1] != 3 || turned[2] != 2 || turned[3] != 1) return false;

    const int values[]  = {4, 1, 7, 1};
    const int same[]    = {4, 1, 7, 1};
    const int shorter[] = {4, 1};
    const int lesser[]  = {4, 0, 7, 1};
    if (&min(values, 4) != &values[1] || &max(values, 4) != &values[2]) return false;
    if (count(values, 4, 1) != 2 || count(values, 0, 1) != 0) return false;
    if (compare(values, same, 4) != 0 || compare(values, lesser, 4) <= 0) return false;
    if (compare(values, 4, shorter, 2) <= 0) return false;
    if (!ranges_equal(values, same, 4) || !ranges_equal(values, 2, shorter, 2)) return false;
    if (ranges_equal(values, 4, shorter, 2) || ranges_equal(values, lesser, 4)) return false;
    return true;
}

} // namespace

void test_algorithm() {
    CHECK(algorithms_work());
}
