#include "jh/detail/checked_arithmetic.h"

#include <limits>

static_assert(jh::detail::addition_lt(1, 2, 10, 4));
static_assert(!jh::detail::addition_lt(1, 2, 10, 3));
static_assert(jh::detail::addition_le(1, 2, 10, 3));
static_assert(!jh::detail::addition_le(1, 2, 10, 2));
static_assert(jh::detail::addition_lt(1.0L, 2.0L, 10.0L, 4.0L));
static_assert(!jh::detail::addition_le(0.0L,
                                       std::numeric_limits<long double>::infinity(),
                                       std::numeric_limits<long double>::max(), 10.0L));
static_assert(jh::detail::multiplication_lt(2, 3, 16, 7));
static_assert(!jh::detail::multiplication_lt(2, 3, 16, 6));
static_assert(jh::detail::multiplication_le(2, 3, 16, 6));
static_assert(jh::detail::multiplication_le(4, 4, 16, 16));
static_assert(!jh::detail::multiplication_le(3, 4, 10, 20));
