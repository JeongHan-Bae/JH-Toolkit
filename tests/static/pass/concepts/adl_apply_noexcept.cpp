#include "jh/metax/adl_apply.h"
#include "jh/pods/tuple.h"

#include <tuple>
#include <type_traits>
#include <utility>

namespace test {
    struct tuple_like { int value; };

    template<std::size_t I, typename T>
    requires std::is_same_v<std::remove_cvref_t<T>, tuple_like>
    constexpr decltype(auto) get(T &&source)
    noexcept(std::is_same_v<T, tuple_like &>) {
        static_assert(I == 0);
        return (std::forward<T>(source).value);
    }

    struct no_throw_call {
        template<typename T>
        constexpr int operator()(T &&) const noexcept { return 0; }
    };

    struct throwing_call {
        constexpr int operator()(int &) const noexcept(false) { return 0; }
    };
} // namespace test

template<>
struct std::tuple_size<test::tuple_like> : std::integral_constant<std::size_t, 1> {};

template<>
struct std::tuple_element<0, test::tuple_like> { using type = int; };

static_assert(noexcept(jh::meta::adl_apply(test::no_throw_call{},
                                           std::declval<test::tuple_like &>())));
static_assert(!noexcept(jh::meta::adl_apply(test::no_throw_call{},
                                            std::declval<const test::tuple_like &>())));
static_assert(!noexcept(jh::meta::adl_apply(test::no_throw_call{},
                                            std::declval<test::tuple_like &&>())));
static_assert(!noexcept(jh::meta::adl_apply(test::no_throw_call{},
                                            std::declval<const test::tuple_like &&>())));
static_assert(!noexcept(jh::meta::adl_apply(test::throwing_call{},
                                            std::declval<test::tuple_like &>())));

using standard_tuple = std::tuple<int>;
using pod_tuple = jh::pod::tuple<int>;
static_assert(noexcept(jh::meta::adl_apply(test::no_throw_call{},
                                           std::declval<standard_tuple &>())));
static_assert(noexcept(jh::meta::adl_apply(test::no_throw_call{},
                                           std::declval<pod_tuple &>())));
static_assert(noexcept(jh::meta::adl_apply(test::no_throw_call{},
                                           std::declval<const pod_tuple &&>())));
