#include "jh/ranges/adapt.h"

#include <ranges>
#include <type_traits>
#include <utility>

struct adl_iterator {
    using value_type = int;
    const int *current = nullptr;

    const int &operator*() const { return *current; }

    adl_iterator operator++(int) {
        auto previous = *this;
        ++*this;
        return previous;
    }

    friend adl_iterator &operator++(adl_iterator &it) {
        ++it.current;
        return it;
    }

    friend bool operator==(adl_iterator lhs, adl_iterator rhs) { return lhs.current == rhs.current; }
};

struct adl_sequence {
    int values[2]{1, 2};

    adl_iterator begin() const { return {values}; }

    adl_iterator end() const { return {values + 2}; }
};

struct move_only_iterator {
    using value_type = int;
    const int *current = nullptr;

    move_only_iterator() = default;

    explicit move_only_iterator(const int *value) : current(value) {}

    move_only_iterator(const move_only_iterator &) = delete;

    move_only_iterator &operator=(const move_only_iterator &) = delete;

    move_only_iterator(move_only_iterator &&) noexcept = default;

    move_only_iterator &operator=(move_only_iterator &&) noexcept = default;

    const int &operator*() const { return *current; }

    move_only_iterator &operator++() {
        ++current;
        return *this;
    }

    move_only_iterator operator++(int) {
        move_only_iterator previous(std::move(*this));
        ++current;
        return previous;
    }

    friend bool operator==(const move_only_iterator &lhs, const move_only_iterator &rhs) {
        return lhs.current == rhs.current;
    }
};

struct move_only_sentinel {
    const int *last = nullptr;

    friend bool operator==(const move_only_iterator &it, move_only_sentinel end) {
        return it.current == end.last;
    }

    friend bool operator==(move_only_sentinel end, const move_only_iterator &it) { return it == end; }
};

struct move_only_sequence {
    int values[2]{3, 4};

    move_only_iterator begin() const { return move_only_iterator{values}; }

    move_only_sentinel end() const { return {values + 2}; }
};

static_assert(jh::concepts::sequence<adl_sequence>);
static_assert(jh::concepts::sequence<move_only_sequence>);
static_assert(!std::ranges::range<adl_sequence>);
static_assert(!std::ranges::range<move_only_sequence>);
static_assert(std::ranges::input_range<decltype(jh::ranges::adapt(std::declval<adl_sequence &>()))>);
static_assert(std::ranges::input_range<decltype(jh::ranges::adapt(std::declval<move_only_sequence &>()))>);
