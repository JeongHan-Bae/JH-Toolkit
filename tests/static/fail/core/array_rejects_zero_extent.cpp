#include "jh/pods/array.h"

using zero_extent = jh::pod::array<std::uint8_t, 0>;
static_assert(sizeof(zero_extent) > 0);
