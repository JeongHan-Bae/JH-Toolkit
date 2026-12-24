#include "jh/pods/array.h"

#include <cstdint>
#include <limits>

constexpr std::size_t overflowing_extent =
        std::numeric_limits<std::size_t>::max() / sizeof(std::uint16_t) + 1;
using oversized_array = jh::pod::array<std::uint16_t, overflowing_extent>;
static_assert(sizeof(oversized_array) > 0);
