#include <type_traits>

#include "jh/pod"

using jh::pod::get;
using jh::pod::make_tuple;
using jh::pod::tuple;

using access_tuple = tuple<int, float>;
static_assert(std::is_same_v<decltype(get<0>(std::declval<access_tuple &>())), int &>);
static_assert(std::is_same_v<decltype(get<0>(std::declval<const access_tuple &>())), const int &>);
static_assert(std::is_same_v<decltype(get<0>(std::declval<access_tuple &&>())), int &&>);
static_assert(std::is_same_v<decltype(get<0>(std::declval<const access_tuple &&>())), const int &&>);
static_assert(std::is_same_v<decltype(get<1>(std::declval<access_tuple &>())), float &>);
static_assert(std::is_same_v<decltype(get<1>(std::declval<const access_tuple &>())), const float &>);
static_assert(std::is_same_v<decltype(get<1>(std::declval<access_tuple &&>())), float &&>);
static_assert(std::is_same_v<decltype(get<1>(std::declval<const access_tuple &&>())), const float &&>);
static_assert(noexcept(get<0>(std::declval<access_tuple &>())));
static_assert(noexcept(get<0>(std::declval<const access_tuple &>())));
static_assert(noexcept(get<0>(std::declval<access_tuple &&>())));
static_assert(noexcept(get<0>(std::declval<const access_tuple &&>())));

consteval bool structured_binding_categories() {
    auto original = make_tuple(3, 5);
    auto [copy_first, copy_second] = original;
    auto &[first, second] = original;
    first = 7;
    const auto &readonly = original;
    const auto &[const_first, const_second] = readonly;
    return copy_first == 3 && copy_second == 5 && first == 7 && second == 5 &&
           const_first == 7 && const_second == 5;
}
static_assert(structured_binding_categories());

constexpr auto values = make_tuple(10, 2.5, true);
static_assert(get<0>(values) == 10);
static_assert(get<1>(values) == 2.5);
static_assert(get<2>(values));
static_assert(values == make_tuple(10, 2.5, true));
static_assert(values != make_tuple(11, 2.5, true));

consteval int tuple_sum()
{
    constexpr auto value = make_tuple(1, 2, 3);
    return get<0>(value) + get<1>(value) + get<2>(value);
}
static_assert(tuple_sum() == 6);

constexpr auto nested = make_tuple(make_tuple(1, 2), 3);
static_assert(get<0>(nested) == make_tuple(1, 2));
static_assert(get<1>(nested) == 3);
static_assert(get<1>(get<0>(nested)) == 2);

constexpr tuple<int, float> aggregate_tuple{7, 3.14f};
static_assert(aggregate_tuple == make_tuple(7, 3.14f));
constexpr tuple deduced_tuple{7, 3.14f};
constexpr auto deduced_auto_tuple = tuple{7, 3.14f};
static_assert(std::is_same_v<std::remove_cvref_t<decltype(deduced_tuple)>, tuple<int, float>>);
static_assert(std::is_same_v<std::remove_cvref_t<decltype(deduced_auto_tuple)>, tuple<int, float>>);
static_assert(deduced_tuple == aggregate_tuple && deduced_auto_tuple == aggregate_tuple);
static_assert(std::is_same_v<decltype(tuple{"pod"}), tuple<const char *>>);
static_assert(std::is_same_v<decltype(make_tuple("pod")), tuple<const char *>>);
static_assert(std::is_trivial_v<tuple<int, double>>);
static_assert(std::is_standard_layout_v<tuple<int, double>>);
static_assert(jh::pod::pod_like<tuple<int, double>>);

