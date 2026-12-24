#include "jh/ranges/views/flatten.h"

#include <ranges>
#include <tuple>

struct duck_iterator {
    using value_type = int;
    const int *current = nullptr;

    const int &operator*() const { return *current; }
    duck_iterator &operator++() {
        ++current;
        return *this;
    }
    duck_iterator operator++(int) {
        auto previous = *this;
        ++*this;
        return previous;
    }
    friend bool operator==(duck_iterator lhs, duck_iterator rhs) { return lhs.current == rhs.current; }
};

struct duck_sequence {
    int values[2]{1, 2};

    duck_iterator begin() const { return {values}; }
    duck_iterator end() const { return {values + 2}; }
};

struct nonmovable_range {
    int values[2]{1, 2};
    nonmovable_range() = default;
    nonmovable_range(const nonmovable_range &) = delete;
    nonmovable_range(nonmovable_range &&) = delete;
    const int *begin() const { return values; }
    const int *end() const { return values + 2; }
};

static_assert(jh::concepts::sequence<duck_sequence>);
static_assert(!std::ranges::range<duck_sequence>);
static_assert(jh::ranges::views::detail::flatten_source<duck_sequence &>);
static_assert(jh::ranges::views::detail::flatten_source<duck_sequence>);
static_assert(jh::ranges::views::detail::flatten_source<nonmovable_range &>);
static_assert(!jh::ranges::views::detail::flatten_source<nonmovable_range>);

auto flatten_duck_lvalue(duck_sequence &source) {
    return jh::ranges::views::flatten(source);
}

auto flatten_duck_pipe(duck_sequence &source) {
    return source | jh::ranges::views::flatten();
}

auto flatten_duck_temporary() {
    return jh::ranges::views::flatten(duck_sequence{});
}

auto flatten_nonmovable_lvalue(nonmovable_range &source) {
    return source | jh::ranges::views::flatten();
}
