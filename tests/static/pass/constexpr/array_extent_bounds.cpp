#include "jh/pods/array.h"

#include <cstdint>

using maximum_byte_array = jh::pod::array<std::uint8_t, jh::pod::max_pod_array_bytes>;
static_assert(sizeof(maximum_byte_array) == jh::pod::max_pod_array_bytes);
static_assert(sizeof(jh::pod::array<std::uint32_t,
        jh::pod::max_pod_array_bytes / sizeof(std::uint32_t)>) <=
              jh::pod::max_pod_array_bytes);
