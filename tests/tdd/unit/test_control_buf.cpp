#define TINY_TEST_MAIN

#include "jh/test/tiny_test/tiny_test.hpp"
#include "jh/synchronous/control_buf.h"

#include <cstddef>
#include <memory>

namespace test::tiny_test {
    using namespace jh::test::tiny_test;
} // namespace test::tiny_test

namespace test {
    struct immovable_control final {
        immovable_control() = default;

        immovable_control(const immovable_control &) = delete;

        immovable_control &operator=(const immovable_control &) = delete;

        immovable_control(immovable_control &&) = delete;

        immovable_control &operator=(immovable_control &&) = delete;
    };

    template<typename T>
    struct block_counting_allocator final {
        using value_type = T;
        static inline std::size_t allocations = 0;

        block_counting_allocator() = default;

        template<typename U>
        block_counting_allocator(const block_counting_allocator<U> &) noexcept {}

        T *allocate(std::size_t count) {
            ++allocations;
            return std::allocator<T>{}.allocate(count);
        }

        void deallocate(T *memory, std::size_t count) noexcept {
            std::allocator<T>{}.deallocate(memory, count);
        }

        template<typename U>
        struct rebind {
            using other = block_counting_allocator<U>;
        };

        template<typename U>
        friend bool operator==(const block_counting_allocator &, const block_counting_allocator<U> &) noexcept {
            return true;
        }
    };

    void verify_control_buf_logical_size() {
        using allocator_type = block_counting_allocator<immovable_control>;
        using buffer_type = jh::sync::control_buf<immovable_control, allocator_type>;
        constexpr std::size_t block_size = buffer_type::BLOCK_SIZE;
        constexpr std::size_t requested_sizes[]{1, block_size, block_size + 1, 2 * block_size};

        for (const std::size_t requested: requested_sizes) {
            allocator_type::allocations = 0;
            buffer_type constructed(requested, allocator_type{});
            jh::test::tiny_test::expect(constructed.size() == requested,
                                        "size constructor preserves the requested logical size");
            jh::test::tiny_test::expect(allocator_type::allocations == (requested + block_size - 1) / block_size,
                                        "size constructor allocates only the required blocks");
        }

        for (const std::size_t requested: requested_sizes) {
            allocator_type::allocations = 0;
            buffer_type resized(allocator_type{});
            resized.resize(requested);
            jh::test::tiny_test::expect(resized.size() == requested,
                                        "resize preserves the requested logical size");
            jh::test::tiny_test::expect(allocator_type::allocations == (requested + block_size - 1) / block_size,
                                        "resize allocates only the required blocks");
        }

        allocator_type::allocations = 0;
        buffer_type appended(allocator_type{});
        for (std::size_t count = 1; count <= 2 * block_size; ++count) {
            static_cast<void>(appended.emplace_back());
            jh::test::tiny_test::expect(appended.size() == count,
                                        "size equals the number of successful append calls");
            jh::test::tiny_test::expect(allocator_type::allocations == (count + block_size - 1) / block_size,
                                        "append allocates one block at each block boundary");
        }
    }
} // namespace test

template<>
struct jh::test::tiny_test::test<"control_buf size matches logical append count">
        : jh::test::tiny_test::test_definition<
                "control_buf size matches logical append count", &::test::verify_control_buf_logical_size
        > {
};
template<>
struct jh::test::tiny_test::session<"test module test_control_buf">
        : jh::test::tiny_test::session_definition<
                "test module test_control_buf",
                jh::test::tiny_test::test<"control_buf size matches logical append count">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_control_buf"> registration{};
} // namespace test
