#include "jh/pods/bits.h"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>

using maximum_internal_byte_flags = jh::pod::detail::bitflags_bytes<
        std::numeric_limits<std::uint16_t>::max()>;
using maximum_public_byte_flags = jh::pod::bitflags<8 * jh::pod::max_pod_bitflags_bytes>;

static_assert(maximum_internal_byte_flags::size() == 524280);
static_assert(std::same_as<decltype(maximum_internal_byte_flags::size()), std::size_t>);
static_assert(maximum_public_byte_flags::size() == 8 * jh::pod::max_pod_bitflags_bytes);
static_assert(std::same_as<decltype(maximum_public_byte_flags::size()), std::size_t>);
