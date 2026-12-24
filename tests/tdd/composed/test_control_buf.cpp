#define TINY_TEST_MAIN

#include "jh/test/tiny_test/tiny_test.hpp"

namespace test::tiny_test {
    using namespace jh::test::tiny_test;
} // namespace test::tiny_test

#include "jh/synchronous/control_buf.h"
#include <stdexcept>

namespace test {
    struct throwing_control final {
        static inline int attempts = 0;
        static inline int destroyed = 0;

        throwing_control() {
            if (++attempts == 3)
                throw std::runtime_error("construction stopped");
        }

        throwing_control(const throwing_control &) = delete;

        throwing_control &operator=(const throwing_control &) = delete;

        throwing_control(throwing_control &&) = delete;

        throwing_control &operator=(throwing_control &&) = delete;

        ~throwing_control() noexcept { ++destroyed; }
    };

    void tiny_test_case_1() {
        throwing_control::attempts = 0;
        throwing_control::destroyed = 0;

        bool threw = false;
        try {
            jh::sync::control_buf<throwing_control> buffer(1);
        } catch (const std::runtime_error &) {
            threw = true;
        }

        jh::test::tiny_test::expect(threw, "propagates an element construction exception");
        jh::test::tiny_test::expect(throwing_control::destroyed == 2,
                                    "destroys only elements whose construction completed");
    }
} // namespace test

template<>
struct jh::test::tiny_test::test<"control_buf cleans up partially constructed blocks">
        : jh::test::tiny_test::test_definition<
                "control_buf cleans up partially constructed blocks", &::test::tiny_test_case_1
        > {
};
template<>
struct jh::test::tiny_test::session<"test module test_control_buf case 1">
        : jh::test::tiny_test::session_definition<
                "test module test_control_buf case 1",
                jh::test::tiny_test::test<"control_buf cleans up partially constructed blocks">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_control_buf case 1"> registration_1{};
} // namespace test
