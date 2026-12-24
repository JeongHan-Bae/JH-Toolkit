#include "jh/pods/bits.h"

#include <cstdint>
#include <type_traits>
#include <utility>

using oversized_bytes = jh::pod::array<std::uint8_t, 8193>;
static_assert(std::is_same_v<
        decltype(jh::pod::bytes_to_uint<8193>(std::declval<const oversized_bytes &>())),
        std::uint64_t>);
