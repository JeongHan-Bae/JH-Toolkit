#include "jh/ranges/vis_transform_view.h"

#include <iterator>
#include <ranges>
#include <type_traits>

struct move_only_vis_iterator {
    using value_type = int;
    using difference_type = std::ptrdiff_t;
    using iterator_concept = std::input_iterator_tag;
    const int *current = nullptr;

    move_only_vis_iterator() = default;

    explicit move_only_vis_iterator(const int *value) : current(value) {}

    move_only_vis_iterator(const move_only_vis_iterator &) = delete;

    move_only_vis_iterator &operator=(const move_only_vis_iterator &) = delete;

    move_only_vis_iterator(move_only_vis_iterator &&) noexcept = default;

    move_only_vis_iterator &operator=(move_only_vis_iterator &&) noexcept = default;

    const int &operator*() const { return *current; }

    move_only_vis_iterator &operator++() {
        ++current;
        return *this;
    }

    move_only_vis_iterator operator++(int) {
        move_only_vis_iterator previous(std::move(*this));
        ++current;
        return previous;
    }

    friend bool operator==(const move_only_vis_iterator &lhs, const move_only_vis_iterator &rhs) {
        return lhs.current == rhs.current;
    }
};

struct move_only_vis_sentinel {
    const int *last = nullptr;

    friend bool operator==(const move_only_vis_iterator &it, move_only_vis_sentinel end) {
        return it.current == end.last;
    }

    friend bool operator==(move_only_vis_sentinel end, const move_only_vis_iterator &it) {
        return it == end;
    }
};

struct move_only_vis_range {
    const int *first = nullptr;
    const int *last = nullptr;

    move_only_vis_iterator begin() const { return move_only_vis_iterator{first}; }

    move_only_vis_sentinel end() const { return {last}; }
};

struct integer_identity {
    int operator()(const int &value) const { return value; }
};

using view_type = jh::ranges::vis_transform_view<move_only_vis_range, integer_identity>;
static_assert(std::ranges::input_range<move_only_vis_range>);
static_assert(std::ranges::input_range<view_type>);
static_assert(!std::copy_constructible<std::ranges::iterator_t<view_type>>);
