#include "jh/concurrent/occ_box.h"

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

static_assert(std::same_as<decltype(jh::conc::detail::get_box<0>(
        std::declval<box_reference_tuple>())), enabled_box &>);
static_assert(std::same_as<decltype(jh::conc::detail::get_box<0>(
        std::declval<box_wrapper_pair &>())), enabled_box &>);

struct read_value {
    int operator()(const int &) const;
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
static_assert(can_read<std::tuple<const enabled_box &>, read_value>);
static_assert(!can_read<std::tuple<enabled_box &>, read_reference>);
static_assert(!can_read<std::tuple<enabled_box &>, read_void>);
static_assert(!can_read<std::tuple<enabled_box &>, read_nullopt>);
static_assert(!can_read<std::tuple<enabled_box &>, read_in_place>);
static_assert(!can_read<std::tuple<disabled_box &>, read_value>);
static_assert(!can_read<std::tuple<>, read_value>);
static_assert(!can_read<std::tuple<enabled_box> &, read_value>);

static_assert(can_read_write<std::tuple<enabled_box &>, std::tuple<enabled_box &>, write_value>);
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

static_assert(requires(enabled_box &box) {
    jh::conc::try_read_from(std::tie(box), read_value{}, 2);
    jh::conc::try_apply_from_to(std::tie(box), std::tie(box), write_value{}, 2);
});
static_assert(!jh::conc::detail::valid_retry_hook<bad_hook>);
