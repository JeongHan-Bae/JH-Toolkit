#include "jh/ranges/views/transform.h"

struct nonmovable_range {
    int values[1]{1};

    nonmovable_range() = default;

    nonmovable_range(const nonmovable_range &) = delete;

    nonmovable_range(nonmovable_range &&) = delete;

    const int *begin() const { return values; }

    const int *end() const { return values + 1; }
};

auto invalid = jh::ranges::views::transform(
        nonmovable_range{}, [](const int &value) { return value; });
