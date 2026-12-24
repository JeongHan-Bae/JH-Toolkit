#include "jh/ranges/views/flatten.h"

struct nonmovable_range {
    int values[1]{1};

    nonmovable_range() = default;

    nonmovable_range(const nonmovable_range &) = delete;

    nonmovable_range(nonmovable_range &&) = delete;

    const int *begin() const { return values; }

    const int *end() const { return values + 1; }
};

auto invalid = nonmovable_range{} | jh::ranges::views::flatten();
