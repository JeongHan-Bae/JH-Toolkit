#include "jh/pods/bits.h"

using zero_extent = jh::pod::bitflags<0>;
static_assert(sizeof(zero_extent) > 0);
