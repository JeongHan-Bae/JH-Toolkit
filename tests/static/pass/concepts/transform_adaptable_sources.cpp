#include "jh/ranges/views/transform.h"

#include <ranges>

struct transform_duck_iterator {
    using value_type = int;
    const int *current = nullptr;

    const int &operator*() const { return *current; }

    transform_duck_iterator &operator++() {
        ++current;
        return *this;
    }

    transform_duck_iterator operator++(int) {
        auto previous = *this;
        ++*this;
        return previous;
    }

    friend bool operator==(transform_duck_iterator lhs, transform_duck_iterator rhs) {
        return lhs.current == rhs.current;
    }
};

struct transform_duck_sequence {
    int values[2]{1, 2};

    transform_duck_iterator begin() const { return {values}; }

    transform_duck_iterator end() const { return {values + 2}; }
};

struct transform_nonmovable_range {
    int values[2]{3, 4};

    transform_nonmovable_range() = default;

    transform_nonmovable_range(const transform_nonmovable_range &) = delete;

    transform_nonmovable_range(transform_nonmovable_range &&) = delete;

    const int *begin() const { return values; }

    const int *end() const { return values + 2; }
};

static_assert(jh::concepts::sequence<transform_duck_sequence>);
static_assert(!std::ranges::range<transform_duck_sequence>);
static_assert(jh::ranges::views::detail::transform_source<transform_duck_sequence &>);
static_assert(jh::ranges::views::detail::transform_source<transform_duck_sequence>);
static_assert(jh::ranges::views::detail::transform_source<transform_nonmovable_range &>);
static_assert(!jh::ranges::views::detail::transform_source<transform_nonmovable_range>);

auto transform_duck_direct(transform_duck_sequence &source) {
    return jh::ranges::views::transform(source, [](const int &value) { return value + 1; });
}

auto transform_duck_pipe(transform_duck_sequence &source) {
    return source | jh::ranges::views::transform([](const int &value) { return value + 1; });
}

auto transform_duck_temporary() {
    return jh::ranges::views::transform(
            transform_duck_sequence{}, [](const int &value) { return value + 1; });
}

auto transform_nonmovable_lvalue(transform_nonmovable_range &source) {
    return source | jh::ranges::views::transform([](const int &value) { return value + 1; });
}
