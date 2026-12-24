#include "jh/metax/char.h"

#include <concepts>

using unsigned_char = unsigned char;
using signed_char = signed char;

static_assert(std::same_as<decltype(jh::meta::to_upper(unsigned_char{})), unsigned_char>);
static_assert(std::same_as<decltype(jh::meta::to_lower(unsigned_char{})), unsigned_char>);
static_assert(std::same_as<decltype(jh::meta::flip_case(unsigned_char{})), unsigned_char>);

constexpr unsigned_char unsigned_high_byte = 0xE9;
constexpr signed_char signed_high_byte = -23;

static_assert(jh::meta::to_upper(unsigned_high_byte) == unsigned_high_byte);
static_assert(jh::meta::to_lower(unsigned_high_byte) == unsigned_high_byte);
static_assert(jh::meta::flip_case(unsigned_high_byte) == unsigned_high_byte);
static_assert(jh::meta::to_upper(signed_high_byte) == signed_high_byte);
static_assert(jh::meta::to_lower(signed_high_byte) == signed_high_byte);
static_assert(jh::meta::flip_case(signed_high_byte) == signed_high_byte);
