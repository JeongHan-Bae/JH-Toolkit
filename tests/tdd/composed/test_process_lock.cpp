#define TINY_TEST_MAIN

#include "jh/test/tiny_test/tiny_test.hpp"

namespace test::tiny_test {
    using namespace jh::test::tiny_test;
} // namespace test::tiny_test

#include <chrono>
#include <cstdint>
#include <atomic>
#include <limits>
#include <mutex>
#include <thread>
#include <vector>

#include "jh/macros/platform.h"

#if IS_POSIX

#include <csignal>

#endif // guard: POSIX process behavior checks

#include "jh/synchronous/ipc/process_launcher.h"
#include "support/process_test_state.hpp"

namespace {
    using try_mutex_t = jh::sync::ipc::process_mutex<"jhtdd.try", true>;
    using mutex_worker = jh::sync::ipc::process_launcher<"tdd_ipc_mutex_worker">;
    using nonzero_exit_worker = jh::sync::ipc::process_launcher<"tdd_ipc_process_exit_worker">;
    using abnormal_exit_worker = jh::sync::ipc::process_launcher<"tdd_ipc_abnormal_worker">;

    static_assert(test::ipc_state::mutex_total_t::is_lock_free()
                  == __atomic_always_lock_free(sizeof(std::uint64_t), nullptr));
    static_assert(jh::detail::addition_lt(1.0L, 2.0L, 10.0L, 4.0L));
    static_assert(!jh::detail::addition_lt(1.0L, 2.0L, 10.0L, 3.0L));
    static_assert(jh::detail::addition_le(1.0L, 2.0L, 10.0L, 3.0L));
    static_assert(!jh::detail::addition_le(1.0L, 2.0L, 10.0L, 2.0L));
    static_assert(!jh::detail::addition_le(1.0L, 2.0L, 2.0L, 4.0L));
    static_assert(jh::detail::addition_lt(1, 2, 10, 4));
    static_assert(!jh::detail::addition_le(3, 2, 4, 10));

    template<typename Object>
    void unlink_safely() noexcept {
        try {
            Object::unlink();
        } catch (...) {
        }
    }

    struct ipc_cleanup final {
        ~ipc_cleanup() {
            unlink_safely<try_mutex_t>();
            unlink_safely<test::ipc_state::mutex_t>();
            unlink_safely<test::ipc_state::mutex_total_t>();
            unlink_safely<test::ipc_state::mutex_active_t>();
            unlink_safely<test::ipc_state::mutex_overlap_t>();
        }
    };
} // anonymous namespace

namespace test {
    void process_mutex_contracts() {
        ipc_cleanup cleanup;

        auto &try_mutex = try_mutex_t::instance();
        try_mutex.lock();

        const bool immediate_relock = try_mutex.try_lock();
        jh::test::tiny_test::expect_not(immediate_relock, "process mutex rejects an immediate relock");
        if (immediate_relock) try_mutex.unlock();

        const bool timed_relock = try_mutex.try_lock_for(std::chrono::milliseconds{30});
        jh::test::tiny_test::expect_not(timed_relock, "process mutex times out while held");
        if (timed_relock) try_mutex.unlock();

        const auto nan_duration = std::chrono::duration<double>{
                std::numeric_limits<double>::quiet_NaN()};
        const bool nan_relock = try_mutex.try_lock_for(nan_duration);
        jh::test::tiny_test::expect_not(nan_relock, "NaN duration makes an immediate attempt while held");
        if (nan_relock) try_mutex.unlock();

        try_mutex.unlock();
        const bool acquired_after_unlock = try_mutex.try_lock_for(std::chrono::milliseconds{100});
        jh::test::tiny_test::expect(acquired_after_unlock, "process mutex is available after unlock");
        if (acquired_after_unlock) try_mutex.unlock();

        const bool acquired_with_max_duration = try_mutex.try_lock_for(std::chrono::hours::max());
        jh::test::tiny_test::expect(acquired_with_max_duration,
                                    "maximum duration is safely bounded before conversion");
        if (acquired_with_max_duration) try_mutex.unlock();

        const auto infinite_duration = std::chrono::duration<double>{
                std::numeric_limits<double>::infinity()};
        const bool acquired_with_infinite_duration = try_mutex.try_lock_for(infinite_duration);
        jh::test::tiny_test::expect(acquired_with_infinite_duration,
                                    "positive infinity is safely bounded before conversion");
        if (acquired_with_infinite_duration) try_mutex.unlock();

        const bool acquired_with_far_deadline =
                try_mutex.try_lock_until(std::chrono::steady_clock::time_point::max());
        jh::test::tiny_test::expect(acquired_with_far_deadline,
                                    "far-future absolute deadline is bounded before conversion");
        if (acquired_with_far_deadline) try_mutex.unlock();

        auto &total = test::ipc_state::mutex_total_t::instance();
        auto &active = test::ipc_state::mutex_active_t::instance();
        auto &overlap = test::ipc_state::mutex_overlap_t::instance();
        total.store(0);
        active.store(0);
        overlap.store(0);

        std::uint64_t unlocked_value = 0;
        std::uint64_t strong_value = 0;
        if constexpr (test::ipc_state::mutex_total_t::is_lock_free()) {
            unlocked_value = total.load();
            strong_value = total.load_strong();
        } else {
            std::lock_guard value_gate(test::ipc_state::mutex_total_lock_t::instance());
            unlocked_value = total.load();
            strong_value = total.load_strong();
        }
        jh::test::tiny_test::expect(unlocked_value == 0 && strong_value == 0,
                                    "load variants follow the reported native-atomic or mutex mode");

        std::atomic<bool> reads_ready = false;
        std::atomic<bool> workers_done = false;
        bool reads_monotonic = true;
        auto read_value = [&]() {
            if constexpr (test::ipc_state::mutex_total_t::is_lock_free()) {
                return total.load();
            } else {
                std::lock_guard value_gate(test::ipc_state::mutex_total_lock_t::instance());
                return total.load();
            }
        };
        auto read_strong_value = [&]() {
            if constexpr (test::ipc_state::mutex_total_t::is_lock_free()) {
                return total.load_strong();
            } else {
                std::lock_guard value_gate(test::ipc_state::mutex_total_lock_t::instance());
                return total.load_strong();
            }
        };
        std::thread reader([&] {
            auto previous = read_value();
            auto previous_strong = read_strong_value();
            reads_ready.store(true, std::memory_order_release);
            while (!workers_done.load(std::memory_order_acquire)) {
                const auto current = read_value();
                const auto current_strong = read_strong_value();
                if (current < previous || current_strong < previous_strong)
                    reads_monotonic = false;
                previous = current;
                previous_strong = current_strong;
                std::this_thread::yield();
            }
        });
        while (!reads_ready.load(std::memory_order_acquire)) std::this_thread::yield();

        constexpr int worker_count = 4;
        constexpr std::uint64_t operations_per_worker = 24;
        std::vector<decltype(mutex_worker::start())> workers;
        workers.reserve(worker_count);
        for (int worker = 0; worker < worker_count; ++worker) {
            workers.push_back(mutex_worker::start());
        }
        for (auto &worker: workers) {
            const auto result = worker.wait();
            jh::test::tiny_test::expect(
                    result.has_value() && result.value() == 0,
                    "critical-section worker exits normally with code zero"
            );
        }
        workers_done.store(true, std::memory_order_release);
        reader.join();
        jh::test::tiny_test::expect(reads_monotonic,
                                    "unlocked or caller-locked loads remain monotonic while processes write");

        jh::test::tiny_test::expect(
                total.load_strong() == worker_count * operations_per_worker,
                "all processes complete their protected operations"
        );
        jh::test::tiny_test::expect(active.load_strong() == 0, "no process remains in the critical section");
        jh::test::tiny_test::expect(overlap.load_strong() == 0, "critical sections never overlap across processes");

        auto nonzero_exit = nonzero_exit_worker::start();
        const auto normal_result = nonzero_exit.wait();
        jh::test::tiny_test::expect(
                normal_result.has_value() && normal_result.value() == 23,
                "a nonzero normal exit code is returned as a value"
        );

        auto abnormal_exit = abnormal_exit_worker::start();
        const auto abnormal_result = abnormal_exit.wait();
#if IS_POSIX
        jh::test::tiny_test::expect(
                abnormal_result.has_error() &&
                jh::sync::ipc::process_exit_is_signal(abnormal_result.error()) &&
                jh::sync::ipc::process_exit_signal_number(abnormal_result.error()) == SIGKILL,
                "the POSIX terminating signal is returned as unexpected"
        );
#elif IS_WINDOWS
        jh::test::tiny_test::expect(
            abnormal_result.has_error() &&
                abnormal_result.error() == jh::sync::ipc::process_exit_error::abnormal_termination,
            "a recognized Windows exception termination is returned as unexpected"
        );
#endif // guard: POSIX and Windows process-lock behavior checks

        auto after_abnormal_exit = nonzero_exit_worker::start();
        const auto after_abnormal_result = after_abnormal_exit.wait();
        jh::test::tiny_test::expect(
                after_abnormal_result.has_value() && after_abnormal_result.value() == 23,
                "the launcher remains usable after an abnormal child termination"
        );
    }
} // namespace test

template<>
struct jh::test::tiny_test::test<"process_mutex coordinates a shared critical section">
        : jh::test::tiny_test::test_definition<
                "process_mutex coordinates a shared critical section",
                &::test::process_mutex_contracts
        > {
};

template<>
struct jh::test::tiny_test::session<"process_mutex">
        : jh::test::tiny_test::session_definition<
                "process_mutex",
                jh::test::tiny_test::test<"process_mutex coordinates a shared critical section">
        > {
};

namespace test {
    [[maybe_unused]] const tiny_test::session<"process_mutex"> process_mutex_session{};
} // namespace test
