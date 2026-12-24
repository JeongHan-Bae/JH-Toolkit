#define TINY_TEST_MAIN

#include "jh/test/tiny_test/tiny_test.hpp"

namespace test::tiny_test {
    using namespace jh::test::tiny_test;
} // namespace test::tiny_test

#include <chrono>
#include <atomic>
#include <mutex>
#include <thread>

#include "jh/synchronous/ipc/process_launcher.h"
#include "support/process_test_state.hpp"

namespace {
    using scheduler_launcher = jh::sync::ipc::process_launcher<"tdd_ipc_condition_scheduler">;
    using sender_launcher = jh::sync::ipc::process_launcher<"tdd_ipc_condition_sender">;
    using target_launcher = jh::sync::ipc::process_launcher<"tdd_ipc_condition_target">;

    template<typename Object>
    void unlink_safely() noexcept {
        try {
            Object::unlink();
        } catch (...) {
        }
    }

    struct ipc_cleanup final {
        ~ipc_cleanup() {
            unlink_safely<test::ipc_state::scheduler_gate_t>();
            unlink_safely<test::ipc_state::worker_gate_t>();
            unlink_safely<test::ipc_state::scheduler_condition_t>();
            unlink_safely<test::ipc_state::worker_condition_t>();
            unlink_safely<test::ipc_state::process_stage_t>();
        }
    };
} // anonymous namespace

namespace test {
    void process_condition_notification_chain() {
        ipc_cleanup cleanup;

        ipc_state::scheduler_gate_t::instance();
        ipc_state::scheduler_condition_t::instance();
        ipc_state::worker_condition_t::instance();
        auto &stage = ipc_state::process_stage_t::instance();
        stage.store(ipc_state::flow_idle);

#if IS_WINDOWS
        auto& scheduler_condition = ipc_state::scheduler_condition_t::instance();
        constexpr auto far_timeout = std::chrono::milliseconds{0xFFFFFFFFLL + 100};
        auto far_deadline = std::chrono::steady_clock::now() + far_timeout;
        std::thread far_notifier([&] {
            std::this_thread::sleep_for(std::chrono::milliseconds{200});
            scheduler_condition.notify_one();
        });
        const bool far_wait_signaled = scheduler_condition.wait_until(far_deadline);
        far_notifier.join();
        jh::test::tiny_test::expect(far_wait_signaled,
                                    "far-future wait_until does not narrow its timeout");

        far_deadline = std::chrono::steady_clock::now() + far_timeout;
        std::mutex wait_mutex;
        std::unique_lock wait_lock(wait_mutex);
        std::thread locked_far_notifier([&] {
            std::this_thread::sleep_for(std::chrono::milliseconds{200});
            scheduler_condition.notify_one();
        });
        const bool locked_far_wait_signaled = scheduler_condition.wait_until(wait_lock, far_deadline);
        locked_far_notifier.join();
        jh::test::tiny_test::expect(locked_far_wait_signaled && wait_lock.owns_lock(),
                                    "locked far-future wait_until keeps its deadline and reacquires the lock");

        far_deadline = std::chrono::steady_clock::now() + far_timeout;
        std::atomic<bool> predicate_pending{true};
        std::thread predicate_notifier([&] {
            std::this_thread::sleep_for(std::chrono::milliseconds{200});
            predicate_pending.store(false, std::memory_order_release);
            scheduler_condition.notify_one();
        });
        const bool predicate_finished = scheduler_condition.wait_while_until(
                [&] { return predicate_pending.load(std::memory_order_acquire); }, far_deadline);
        predicate_notifier.join();
        jh::test::tiny_test::expect(predicate_finished,
                                    "far-future predicate wait continues after intermediate timeout chunks");
#endif // guard: Windows far-future deadline conversion checks

        auto &worker_gate = ipc_state::worker_gate_t::instance();
        auto target = target_launcher::start();
        const auto target_start_deadline = std::chrono::steady_clock::now() + std::chrono::seconds{3};
        while (!ipc_state::flow_has(ipc_state::flow_target_ready) &&
               !ipc_state::flow_has(ipc_state::flow_failed) &&
               std::chrono::steady_clock::now() < target_start_deadline) {
            std::this_thread::yield();
        }

        const bool target_started = ipc_state::flow_has(ipc_state::flow_target_ready) &&
                                    !ipc_state::flow_has(ipc_state::flow_failed);
        jh::test::tiny_test::expect(target_started, "target starts before the scheduler dispatches it");
        if (!target_started) {
            ipc_state::set_flow_bits(ipc_state::flow_failed);
            ipc_state::worker_condition_t::instance().notify_all();
            [[maybe_unused]] const auto target_result = target.wait();
            return;
        }

        // Acquiring the gate proves the target has atomically entered its condition wait.
        worker_gate.lock();
        worker_gate.unlock();

        auto scheduler = scheduler_launcher::start();
        const auto scheduler_start_deadline = std::chrono::steady_clock::now() + std::chrono::seconds{3};
        while (!ipc_state::flow_has(ipc_state::flow_gate_locked) &&
               !ipc_state::flow_has(ipc_state::flow_failed) &&
               std::chrono::steady_clock::now() < scheduler_start_deadline) {
            std::this_thread::yield();
        }

        const bool scheduler_started = ipc_state::flow_has(ipc_state::flow_gate_locked) &&
                                       !ipc_state::flow_has(ipc_state::flow_failed);
        jh::test::tiny_test::expect(scheduler_started, "scheduler starts before the sender notifies it");
        if (!scheduler_started) {
            ipc_state::set_flow_bits(ipc_state::flow_failed);
            ipc_state::scheduler_condition_t::instance().notify_all();
            ipc_state::worker_condition_t::instance().notify_all();
            [[maybe_unused]] const auto scheduler_result = scheduler.wait();
            [[maybe_unused]] const auto target_result = target.wait();
            return;
        }

        // The scheduler publishes readiness while holding this gate, then atomically releases it to wait.
        auto &scheduler_gate = ipc_state::scheduler_gate_t::instance();
        scheduler_gate.lock();
        scheduler_gate.unlock();

        auto sender = sender_launcher::start();

        const auto scheduler_result = scheduler.wait();
        const auto sender_result = sender.wait();
        const auto target_result = target.wait();

        jh::test::tiny_test::expect(
                scheduler_result.has_value() && scheduler_result.value() == 0,
                "scheduler exits normally"
        );
        jh::test::tiny_test::expect(sender_result.has_value() && sender_result.value() == 0,
                                    "sender exits normally");
        jh::test::tiny_test::expect(target_result.has_value() && target_result.value() == 0,
                                    "target exits normally");

        jh::test::tiny_test::expect(
                stage.load_force() == ipc_state::flow_complete,
                "the scheduler receives one worker notification and notifies the next worker"
        );
    }
} // namespace test

template<>
struct jh::test::tiny_test::test<"process_cond_var drives a scheduler notification chain">
        : jh::test::tiny_test::test_definition<
                "process_cond_var drives a scheduler notification chain",
                &::test::process_condition_notification_chain
        > {
};

template<>
struct jh::test::tiny_test::session<"process_cond_var">
        : jh::test::tiny_test::session_definition<
                "process_cond_var",
                jh::test::tiny_test::test<"process_cond_var drives a scheduler notification chain">
        > {
};

namespace test {
    [[maybe_unused]] const tiny_test::session<"process_cond_var"> process_cond_var_session{};
} // namespace test
