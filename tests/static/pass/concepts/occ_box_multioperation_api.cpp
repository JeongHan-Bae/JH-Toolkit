#include "jh/concurrent/occ_box.h"
#include "jh/metax/flatten_proxy.h"
#include "jh/ranges/zip_view.h"

#include <array>
#include <functional>
#include <memory>
#include <tuple>
#include <type_traits>
#include <utility>

using enabled_box = jh::conc::occ_box<int, true>;
using disabled_box = jh::conc::occ_box<int, false>;
using box_reference_tuple = std::tuple<enabled_box &>;
using box_wrapper_pair = std::pair<std::reference_wrapper<enabled_box>,
                                   std::reference_wrapper<enabled_box>>;
using box_wrapper_array = std::array<std::reference_wrapper<enabled_box>, 1>;
using zip_box_set = jh::ranges::zip_reference_proxy<enabled_box &>;

namespace throwing_access {
    template<typename T>
    struct one { T value; };

    template<std::size_t I, typename T>
    decltype(auto) get(one<T> &source) noexcept(false) {
        static_assert(I == 0);
        return (source.value);
    }

    template<std::size_t I, typename T>
    decltype(auto) get(one<T> &&source) noexcept(false) {
        static_assert(I == 0);
        return std::forward<T>(source.value);
    }
} // namespace throwing_access

namespace category_access {
    template<typename T>
    struct one { T value; };

    template<std::size_t I, typename T>
    decltype(auto) get(one<T> &source) noexcept {
        static_assert(I == 0);
        return (source.value);
    }

    template<std::size_t I, typename T>
    decltype(auto) get(one<T> &&source) noexcept(false) {
        static_assert(I == 0);
        return std::forward<T>(source.value);
    }
} // namespace category_access

template<typename T>
struct std::tuple_size<throwing_access::one<T>> : std::integral_constant<std::size_t, 1> {};

template<typename T>
struct std::tuple_element<0, throwing_access::one<T>> { using type = T; };

template<typename T>
struct std::tuple_size<category_access::one<T>> : std::integral_constant<std::size_t, 1> {};

template<typename T>
struct std::tuple_element<0, category_access::one<T>> { using type = T; };

static_assert(std::same_as<decltype(jh::conc::detail::get_box<0>(
        std::declval<box_reference_tuple>())), enabled_box &>);
static_assert(std::same_as<decltype(jh::conc::detail::get_box<0>(
        std::declval<box_wrapper_pair &>())), enabled_box &>);

struct read_value {
    int operator()(const int &) const;
};
struct read_pair {
    int operator()(const int &, const int &) const;
};
struct value_operation {
    void operator()(int &) const;
};
struct throwing_copy_operation {
    throwing_copy_operation() = default;
    throwing_copy_operation(const throwing_copy_operation &) noexcept(false);
    void operator()(int &) const;
};
struct write_throwing_access {
    throwing_access::one<int> operator()(const int &) const;
};
struct read_reference {
    const int &operator()(const int &) const;
};
struct read_void {
    void operator()(const int &) const;
};
struct read_nullopt {
    std::nullopt_t operator()(const int &) const;
};
struct read_in_place {
    std::in_place_t operator()(const int &) const;
};
struct write_value {
    std::tuple<int> operator()(const int &) const;
};
struct write_pointer {
    std::tuple<std::shared_ptr<const int>> operator()(const int &) const;
};
struct write_reference {
    std::tuple<int &> operator()(const int &) const;
};
struct write_wrong_count {
    std::tuple<int, int> operator()(const int &) const;
};
struct throwing_result_element {
    operator int() &&;
    ~throwing_result_element() noexcept(false);
};
struct write_throwing_result {
    std::tuple<throwing_result_element> operator()(const int &) const;
};
struct mutable_value {
    int number;
    void advance();
};
using mutable_box = jh::conc::occ_box<mutable_value>;
using member_update = decltype(&mutable_value::advance);
struct rvalue_only {
    std::tuple<int> operator()(const int &) &&;
};
struct bad_hook {
    int operator()();
};

template<typename Set, typename F>
concept can_read = requires(Set &&set, F &&function) {
    jh::conc::read_from(std::forward<Set>(set), std::forward<F>(function));
};

template<typename ReadSet, typename WriteSet, typename F>
concept can_read_write = requires(ReadSet &&reads, WriteSet &&writes, F &&function) {
    jh::conc::apply_from_to(std::forward<ReadSet>(reads), std::forward<WriteSet>(writes),
                             std::forward<F>(function));
};

template<typename WriteSet, typename Operations>
concept can_apply = requires(WriteSet &&writes, Operations &&operations) {
    jh::conc::apply_to(std::forward<WriteSet>(writes), std::forward<Operations>(operations));
};

static_assert(can_read<std::tuple<enabled_box &>, read_value>);
static_assert(can_read<box_wrapper_pair, read_pair>);
static_assert(can_read<box_wrapper_array, read_value>);
static_assert(can_read<zip_box_set, read_value>);
static_assert(!can_read<throwing_access::one<enabled_box &>, read_value>);
static_assert(can_read<category_access::one<enabled_box &> &, read_value>);
static_assert(!can_read<category_access::one<enabled_box &>, read_value>);
static_assert(can_read<std::tuple<const enabled_box &>, read_value>);
static_assert(!can_read<std::tuple<enabled_box &>, read_reference>);
static_assert(!can_read<std::tuple<enabled_box &>, read_void>);
static_assert(!can_read<std::tuple<enabled_box &>, read_nullopt>);
static_assert(!can_read<std::tuple<enabled_box &>, read_in_place>);
static_assert(!can_read<std::tuple<disabled_box &>, read_value>);
static_assert(!can_read<std::tuple<>, read_value>);
static_assert(!can_read<std::tuple<enabled_box> &, read_value>);

static_assert(can_read_write<std::tuple<enabled_box &>, std::tuple<enabled_box &>, write_value>);
static_assert(!can_read_write<std::tuple<enabled_box &>, std::tuple<enabled_box &>, write_throwing_access>);
static_assert(can_read_write<std::tuple<enabled_box &>, std::tuple<enabled_box &>, write_pointer>);
static_assert(can_read_write<std::tuple<enabled_box &>, std::tuple<enabled_box &>, rvalue_only>);
static_assert(!can_read_write<std::tuple<enabled_box &>, std::tuple<enabled_box &>, rvalue_only &>);
static_assert(!can_read_write<std::tuple<enabled_box &>, std::tuple<enabled_box &>, write_reference>);
static_assert(!can_read_write<std::tuple<enabled_box &>, std::tuple<enabled_box &>, write_wrong_count>);
static_assert(!can_read_write<std::tuple<enabled_box &>, std::tuple<enabled_box &>, write_throwing_result>);
static_assert(!can_read_write<std::tuple<enabled_box &>, std::tuple<>, write_value>);
static_assert(!can_read_write<std::tuple<>, std::tuple<enabled_box &>, write_value>);
static_assert(!can_read_write<std::tuple<enabled_box &>, std::tuple<const enabled_box &>, write_value>);
static_assert(!can_read_write<std::tuple<disabled_box &>, std::tuple<enabled_box &>, write_value>);
static_assert(!can_apply<std::tuple<mutable_box &>, std::tuple<member_update>>);
static_assert(!can_apply<std::tuple<enabled_box &>, throwing_access::one<value_operation>>);
static_assert(can_apply<std::tuple<enabled_box &>, category_access::one<value_operation> &>);
static_assert(!can_apply<std::tuple<enabled_box &>, category_access::one<value_operation>>);

using no_throw_flatten = jh::meta::flatten_proxy<std::tuple<value_operation>>;
using throwing_flatten = jh::meta::flatten_proxy<std::tuple<throwing_copy_operation>>;
static_assert(noexcept(jh::ranges::get<0>(std::declval<const zip_box_set &>())));
static_assert(noexcept(jh::meta::get<0>(std::declval<const no_throw_flatten &>())));
static_assert(!noexcept(jh::meta::get<0>(std::declval<const throwing_flatten &>())));
static_assert(can_apply<std::tuple<enabled_box &>, no_throw_flatten>);
static_assert(!can_apply<std::tuple<enabled_box &>, throwing_flatten>);

static_assert(requires(enabled_box &box) {
    jh::conc::try_read_from(std::tie(box), read_value{}, 2);
    jh::conc::try_apply_from_to(std::tie(box), std::tie(box), write_value{}, 2);
});
static_assert(!jh::conc::detail::valid_retry_hook<bad_hook>);
