/**
 * @file pod_layout_manifest.cpp
 * @brief Emit public POD layouts for same-platform compiler comparison.
 */

#if defined(JH_POD_LAYOUT_MANIFEST)

#include <jh/pod>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <type_traits>

namespace {

    struct alignas(16) aligned_word {
        std::uint32_t value;
    };

    template<typename T>
    void emit(const char *name) {
        static_assert(std::is_standard_layout_v<T>);
        static_assert(std::is_trivially_copyable_v<T>);
        std::printf("%s size=%zu align=%zu\n", name, sizeof(T), alignof(T));
    }

} // anonymous namespace

int main() {
    std::puts(std::endian::native == std::endian::little ? "endian=little" : "endian=other");
    std::printf("pointer_size=%zu\n", sizeof(void *));

    using array_t = jh::pod::array<std::uint32_t, 3>;
    using aligned_array_t = jh::pod::array<aligned_word, 2>;
    using pair_t = jh::pod::pair<std::uint8_t, std::uint64_t>;
    using aligned_pair_t = jh::pod::pair<aligned_word, std::uint8_t>;
    using optional_t = jh::pod::optional<std::uint64_t>;
    using aligned_optional_t = jh::pod::optional<aligned_word>;
    using tuple_t = jh::pod::tuple<std::uint8_t, std::uint64_t, std::uint32_t>;
    using aligned_tuple_t = jh::pod::tuple<aligned_word, std::uint8_t>;

    emit<array_t>("array_u32_3");
    std::printf("array_u32_3 data=%zu\n", offsetof(array_t, data));
    emit<aligned_array_t>("array_aligned_2");
    std::printf("array_aligned_2 data=%zu\n", offsetof(aligned_array_t, data));
    emit<pair_t>("pair_u8_u64");
    std::printf("pair_u8_u64 first=%zu second=%zu\n", offsetof(pair_t, first), offsetof(pair_t, second));
    emit<aligned_pair_t>("pair_aligned_u8");
    std::printf("pair_aligned_u8 first=%zu second=%zu\n", offsetof(aligned_pair_t, first), offsetof(aligned_pair_t, second));
    emit<optional_t>("optional_u64");
    std::printf("optional_u64 storage=%zu flag=%zu\n", offsetof(optional_t, storage), offsetof(optional_t, has_value));
    emit<aligned_optional_t>("optional_aligned");
    std::printf("optional_aligned storage=%zu flag=%zu\n", offsetof(aligned_optional_t, storage), offsetof(aligned_optional_t, has_value));
    emit<tuple_t>("tuple_u8_u64_u32");
    emit<aligned_tuple_t>("tuple_aligned_u8");
    emit<jh::pod::bitflags<8>>("bitflags_8");
    emit<jh::pod::bitflags<16>>("bitflags_16");
    emit<jh::pod::bitflags<64>>("bitflags_64");
    emit<jh::pod::bitflags<72>>("bitflags_72");

    using span_t = jh::pod::span<std::uint32_t>;
    emit<span_t>("span_u32");
    std::printf("span_u32 data=%zu len=%zu\n", offsetof(span_t, data), offsetof(span_t, len));
    emit<jh::pod::bytes_view>("bytes_view");
    std::printf("bytes_view data=%zu len=%zu\n", offsetof(jh::pod::bytes_view, data), offsetof(jh::pod::bytes_view, len));
    emit<jh::pod::string_view>("string_view");
    std::printf("string_view data=%zu len=%zu\n", offsetof(jh::pod::string_view, data), offsetof(jh::pod::string_view, len));
}

#endif // guard: standalone POD layout manifest enabled for cross-compiler comparison
