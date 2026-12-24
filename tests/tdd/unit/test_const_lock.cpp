#define TINY_TEST_MAIN

#include "jh/test/tiny_test/tiny_test.hpp"
#include "jh/synchronous/const_lock.h"

#include <mutex>
#include <shared_mutex>
#include <stdexcept>
#include <string_view>
#include <type_traits>
#include <utility>

namespace test::tiny_test {
    using namespace jh::test::tiny_test;
} // namespace test::tiny_test

namespace test {
    struct throwing_exclusive_mutex final {
        bool unlocked = false;

        void lock() { throw std::runtime_error("exclusive lock failed"); }

        void unlock() noexcept { unlocked = true; }

        bool try_lock() noexcept { return false; }
    };

    struct throwing_shared_mutex final {
        bool unlocked = false;

        void lock_shared() { throw std::runtime_error("shared lock failed"); }

        void unlock_shared() noexcept { unlocked = true; }

        bool try_lock_shared() noexcept { return false; }
    };

    using std_mutex_guard = jh::sync::const_lock<std::mutex>;
    using std_shared_mutex_guard = jh::sync::const_lock<std::shared_mutex>;
    using throwing_exclusive_guard = jh::sync::const_lock<throwing_exclusive_mutex>;
    using throwing_shared_guard = jh::sync::const_lock<throwing_shared_mutex>;

    static_assert(jh::concepts::mutex_like<std::mutex>);
    static_assert(jh::concepts::shared_lockable<std::shared_mutex>);
    static_assert(!noexcept(std_mutex_guard{std::declval<std::mutex &>()}));
    static_assert(!noexcept(std_shared_mutex_guard{std::declval<std::shared_mutex &>()}));
    static_assert(!noexcept(throwing_exclusive_guard{std::declval<throwing_exclusive_mutex &>()}));
    static_assert(!noexcept(throwing_shared_guard{std::declval<throwing_shared_mutex &>()}));
    static_assert(std::is_nothrow_destructible_v<std_mutex_guard>);
    static_assert(std::is_nothrow_destructible_v<std_shared_mutex_guard>);
    static_assert(std::is_nothrow_destructible_v<throwing_exclusive_guard>);
    static_assert(std::is_nothrow_destructible_v<throwing_shared_guard>);

    void lock_exceptions_propagate() {
        throwing_exclusive_mutex exclusive;
        bool exclusive_exception_propagated = false;
        try {
            throwing_exclusive_guard guard{exclusive};
        } catch (const std::runtime_error &error) {
            exclusive_exception_propagated = std::string_view{error.what()} == "exclusive lock failed";
        }
        jh::test::tiny_test::expect(exclusive_exception_propagated,
                                    "exclusive lock acquisition exception propagates");
        jh::test::tiny_test::expect_not(exclusive.unlocked,
                                        "failed exclusive acquisition does not call unlock");

        throwing_shared_mutex shared;
        bool shared_exception_propagated = false;
        try {
            throwing_shared_guard guard{shared};
        } catch (const std::runtime_error &error) {
            shared_exception_propagated = std::string_view{error.what()} == "shared lock failed";
        }
        jh::test::tiny_test::expect(shared_exception_propagated,
                                    "shared lock acquisition exception propagates");
        jh::test::tiny_test::expect_not(shared.unlocked,
                                        "failed shared acquisition does not call unlock");
    }
} // namespace test

template<>
struct jh::test::tiny_test::test<"const_lock propagates lock acquisition exceptions">
        : jh::test::tiny_test::test_definition<
                "const_lock propagates lock acquisition exceptions", &::test::lock_exceptions_propagate
        > {
};
template<>
struct jh::test::tiny_test::session<"test module test_const_lock">
        : jh::test::tiny_test::session_definition<
                "test module test_const_lock",
                jh::test::tiny_test::test<"const_lock propagates lock acquisition exceptions">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_const_lock"> registration{};
} // namespace test
