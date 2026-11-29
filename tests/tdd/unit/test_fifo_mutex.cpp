#define TINY_TEST_MAIN
#include "jh/test/tiny_test/tiny_test.hpp"
#include "jh/sync"
#include <atomic>
#include <array>
#include <chrono>
#include <condition_variable>
#include <latch>
#include <limits>
#include <mutex>
#include <thread>

namespace test {
    using jh::test::tiny_test::expect;
    using namespace std::chrono_literals;

    struct first_check_pause_clock {
        using rep = std::chrono::hours::rep;
        using period = std::chrono::hours::period;
        using duration = std::chrono::hours;
        using time_point = std::chrono::time_point<first_check_pause_clock>;
        static constexpr bool is_steady = true;
        static inline std::latch *entered = nullptr;
        static inline std::latch *resume = nullptr;

        static time_point now() {
            entered->count_down();
            resume->wait();
            return time_point{duration{2}};
        }
    };

    struct admission_pause_clock {
        using rep = std::chrono::hours::rep;
        using period = std::chrono::hours::period;
        using duration = std::chrono::hours;
        using time_point = std::chrono::time_point<admission_pause_clock>;
        static constexpr bool is_steady = true;
        static inline std::atomic<int> calls{0};
        static inline std::latch *entered = nullptr;
        static inline std::latch *resume = nullptr;

        static time_point now() {
            if (calls.fetch_add(1) == 0) return time_point{duration{0}};
            entered->count_down();
            resume->wait();
            return time_point{duration{2}};
        }
    };

    struct stepping_clock {
        using rep = std::chrono::milliseconds::rep;
        using period = std::milli;
        using duration = std::chrono::milliseconds;
        using time_point = std::chrono::time_point<stepping_clock>;
        static constexpr bool is_steady = true;
        static inline std::atomic<int> calls{0};

        static time_point now() noexcept {
            return time_point{duration{calls.fetch_add(1) == 0 ? 0 : 20}};
        }
    };

    enum class request_state { waiting, cancelled, granted, finished };

    struct fifo_model {
        std::array<request_state, 3> requests{
            request_state::waiting, request_state::waiting, request_state::waiting};
        std::array<int, 3> grants{-1, -1, -1};
        int grant_count = 0;
        int owner = -1;
        bool available = false;
    };

    struct model_result {
        int completed_paths = 0;
        bool valid = true;
    };

    void explore(fifo_model state, model_result &result) {
        for (int id = 0; id < 3; ++id) {
            if (state.requests[id] != request_state::waiting) continue;
            auto cancelled = state;
            cancelled.requests[id] = request_state::cancelled;
            explore(cancelled, result);
        }

        if (state.available) {
            ++result.completed_paths;
            for (int id = 0; id < 3; ++id)
                if (state.requests[id] == request_state::waiting ||
                    state.requests[id] == request_state::granted) result.valid = false;
            return;
        }

        if (state.owner >= 0) state.requests[state.owner] = request_state::finished;
        int next = -1;
        for (int id = 0; id < 3; ++id) {
            if (state.requests[id] == request_state::waiting) {
                next = id;
                break;
            }
        }
        if (next < 0) {
            state.available = true;
        } else {
            if (state.grant_count > 0 && next <= state.grants[state.grant_count - 1])
                result.valid = false;
            if (state.requests[next] != request_state::waiting) result.valid = false;
            state.requests[next] = request_state::granted;
            state.grants[state.grant_count++] = next;
            state.owner = next;
        }
        explore(state, result);
    }

    void fifo_transition_model() {
        model_result result;
        explore(fifo_model{}, result);
        expect(result.completed_paths == 24,
               "model explores all 24 three-request cancellation schedules");
        expect(result.valid, "model grants each live request once in admission order");
    }

    void admission() {
        jh::sync::fifo_admission gate;
        {
            auto owner = gate.guard();
            expect(static_cast<bool>(owner), "blocking admission owns guard");
            {
                auto denied = gate.try_guard();
                expect(!denied, "try guard fails while owned");
            }
            expect(!gate.try_guard(), "destroying a failed guard leaves ownership unchanged");
        }
        {
            auto owner = gate.try_guard();
            expect(static_cast<bool>(owner), "try guard succeeds when free");
        }
        std::latch started(1), entered(1), release(1);
        std::thread successor;
        {
            auto owner = gate.guard();
            successor = std::thread([&] {
                started.count_down();
                auto next = gate.guard();
                entered.count_down();
                release.wait();
            });
            started.wait();
            expect(!gate.try_guard(), "occupied admission rejects another attempt");
        }
        entered.wait();
        expect(!gate.try_guard(), "successor retains admission until its guard ends");
        release.count_down();
        successor.join();
        auto final_guard = gate.try_guard();
        expect(static_cast<bool>(final_guard), "successor destruction releases admission");
    }

    void mutex_handoff() {
        jh::sync::fifo_mutex mutex;
        expect(mutex.waiting_count() == 0, "new FIFO mutex has no waiters");
        expect(mutex.try_lock(), "free mutex try lock");
        expect(!mutex.try_lock(), "owned mutex try lock fails");
        std::latch started(1);
        std::atomic<bool> acquired{false};
        std::thread waiter([&] {
            started.count_down();
            mutex.lock();
            acquired.store(true);
            mutex.unlock();
        });
        started.wait();
        while (mutex.waiting_count() == 0)
            std::this_thread::yield();
        expect(mutex.waiting_count() == 1, "FIFO waiter is registered before release");
        expect(!acquired.load(), "waiter cannot acquire before release");
        mutex.unlock();
        waiter.join();
        expect(mutex.waiting_count() == 0, "granted FIFO waiter leaves the waiting queue");
        expect(acquired.load(), "waiting caller acquires after release");
        expect(mutex.try_lock(), "mutex is reusable after waiting caller releases");
        mutex.unlock();
    }

    void multiple_waiters() {
        jh::sync::fifo_mutex mutex;
        mutex.lock();
        std::latch ready(2), start(1);
        std::atomic<int> completed{0}, active{0}, overlaps{0};
        auto worker = [&] {
            ready.count_down();
            start.wait();
            mutex.lock();
            if (active.fetch_add(1) != 0) ++overlaps;
            ++completed;
            active.fetch_sub(1);
            mutex.unlock();
        };
        std::thread first(worker), second(worker);
        ready.wait();
        start.count_down();
        mutex.unlock();
        first.join();
        second.join();
        expect(completed == 2 && overlaps == 0,
               "two waiting callers each acquire once without overlapping");
    }

    void timed_cancellation() {
        jh::sync::fifo_timed_mutex mutex;
        {
            std::lock_guard lock(mutex);
            expect(!mutex.try_lock(), "ordinary lock path excludes a second owner");
        }
        expect(mutex.try_lock_for(0ms), "nonpositive duration acquires free lock");
        expect(!mutex.try_lock_for(-1ms), "negative duration fails when owned");
        const auto nan_duration = std::chrono::duration<double>{std::numeric_limits<double>::quiet_NaN()};
        expect(!mutex.try_lock_for(nan_duration), "NaN duration makes an immediate attempt while owned");
        expect(!mutex.try_lock_until(std::chrono::steady_clock::now() - 1s),
               "expired deadline fails while owned");

        std::latch expired_started(1);
        std::atomic<bool> expired_result{true};
        std::thread expired([&] {
            expired_started.count_down();
            expired_result = mutex.try_lock_for(30ms);
            if (expired_result) mutex.unlock();
        });
        expired_started.wait();
        expired.join();
        expect(!expired_result, "timed request cancels while owner holds the lock");
        std::atomic<bool> second_expired_result{true};
        std::thread second_expired([&] {
            second_expired_result = mutex.try_lock_for(30ms);
            if (second_expired_result) mutex.unlock();
        });
        second_expired.join();
        expect(!second_expired_result, "a second request cancels behind the first empty slot");
        mutex.unlock();
        expect(mutex.try_lock(), "mutex is reusable after consecutive cancellations");
        mutex.unlock();

        expect(mutex.try_lock_for(nan_duration), "NaN duration makes an immediate attempt when free");
        mutex.unlock();
        expect(mutex.try_lock_until(std::chrono::system_clock::now() - 1s),
               "free mutex can be acquired with an expired deadline");
        mutex.unlock();
        expect(mutex.try_lock_for(std::chrono::hours::max()),
               "huge duration acquires free mutex without overflow");
        mutex.unlock();

        mutex.lock();
        std::latch waiting(1);
        std::atomic<bool> granted{false};
        std::thread successor([&] {
            waiting.count_down();
            granted = mutex.try_lock_until(std::chrono::steady_clock::now() + 2s);
            if (granted) mutex.unlock();
        });
        waiting.wait();
        mutex.unlock();
        successor.join();
        expect(granted, "timed waiter acquires after release");
    }

    void simultaneous_timeouts() {
        jh::sync::fifo_timed_mutex mutex;
        mutex.lock();
        std::latch ready(3), start(1);
        std::atomic<int> timed_out{0};
        auto waiter = [&] {
            ready.count_down();
            start.wait();
            if (!mutex.try_lock_for(30ms)) ++timed_out;
            else mutex.unlock();
        };
        std::thread first(waiter), second(waiter), third(waiter);
        ready.wait();
        start.count_down();
        first.join();
        second.join();
        third.join();
        expect(timed_out == 3, "all waiting callers can cancel before owner releases");
        mutex.unlock();
        expect(mutex.try_lock(), "mutex remains usable after all waiters cancel");
        mutex.unlock();
    }

    void expired_deadline_is_nonblocking() {
        jh::sync::fifo_timed_mutex mutex;
        mutex.lock();
        std::latch clock_entered(1), release_clock(1), contender_started(1);
        first_check_pause_clock::entered = &clock_entered;
        first_check_pause_clock::resume = &release_clock;
        std::thread admission_call([&] {
            (void)mutex.try_lock_until(first_check_pause_clock::time_point{1h});
        });
        clock_entered.wait();
        std::mutex done_mutex;
        std::condition_variable done_cv;
        bool done = false;
        bool result = true;
        std::thread contender([&] {
            contender_started.count_down();
            result = mutex.try_lock_until(std::chrono::steady_clock::now() - 1s);
            {
                std::lock_guard lock(done_mutex);
                done = true;
            }
            done_cv.notify_one();
        });
        contender_started.wait();
        std::unique_lock done_lock(done_mutex);
        const bool completed_while_paused = done_cv.wait_for(done_lock, 250ms, [&] { return done; });
        done_lock.unlock();
        release_clock.count_down();
        admission_call.join();
        contender.join();
        first_check_pause_clock::entered = nullptr;
        first_check_pause_clock::resume = nullptr;
        mutex.unlock();
        expect(completed_while_paused, "expired timed request finishes without waiting for admission");
        expect(!result, "expired request cannot acquire an owned mutex");
    }

    void deadline_expires_before_business_grant() {
        jh::sync::fifo_timed_mutex mutex;
        stepping_clock::calls.store(0);
        const bool acquired = mutex.try_lock_until(stepping_clock::time_point{10ms});
        if (acquired) mutex.unlock();
        expect(!acquired, "deadline reached during admission prevents a new business grant");
    }

    void relative_deadline_during_admission() {
        jh::sync::fifo_timed_mutex mutex;
        mutex.lock();
        std::latch clock_entered(1), release_clock(1), contender_started(1);
        admission_pause_clock::calls.store(0);
        admission_pause_clock::entered = &clock_entered;
        admission_pause_clock::resume = &release_clock;
        std::thread admission_call([&] {
            (void)mutex.try_lock_until(admission_pause_clock::time_point{1h});
        });
        clock_entered.wait();
        bool acquired = true;
        std::thread contender([&] {
            contender_started.count_down();
            acquired = mutex.try_lock_for(10ms);
            if (acquired) mutex.unlock();
        });
        contender_started.wait();
        std::mutex timer_mutex;
        std::condition_variable timer_cv;
        std::unique_lock timer_lock(timer_mutex);
        timer_cv.wait_until(timer_lock, std::chrono::steady_clock::now() + 25ms,
                            [] { return false; });
        timer_lock.unlock();
        release_clock.count_down();
        admission_call.join();
        contender.join();
        admission_pause_clock::entered = nullptr;
        admission_pause_clock::resume = nullptr;
        mutex.unlock();
        expect(!acquired, "relative timeout fails when business lock stays owned");
    }
} // namespace test

template<>
struct jh::test::tiny_test::test<"fifo admission">
    : jh::test::tiny_test::test_definition<"fifo admission", &::test::admission> {};
template<>
struct jh::test::tiny_test::test<"fifo mutex handoff">
    : jh::test::tiny_test::test_definition<"fifo mutex handoff", &::test::mutex_handoff> {};
template<>
struct jh::test::tiny_test::test<"multiple mutex callers">
    : jh::test::tiny_test::test_definition<"multiple mutex callers", &::test::multiple_waiters> {};
template<>
struct jh::test::tiny_test::test<"timed fifo cancellation">
    : jh::test::tiny_test::test_definition<"timed fifo cancellation", &::test::timed_cancellation> {};
template<>
struct jh::test::tiny_test::test<"simultaneous FIFO timeouts">
    : jh::test::tiny_test::test_definition<"simultaneous FIFO timeouts", &::test::simultaneous_timeouts> {};
template<>
struct jh::test::tiny_test::test<"expired deadline nonblocking">
    : jh::test::tiny_test::test_definition<"expired deadline nonblocking", &::test::expired_deadline_is_nonblocking> {};
template<>
struct jh::test::tiny_test::test<"deadline before business grant">
    : jh::test::tiny_test::test_definition<"deadline before business grant", &::test::deadline_expires_before_business_grant> {};
template<>
struct jh::test::tiny_test::test<"relative deadline during admission">
    : jh::test::tiny_test::test_definition<"relative deadline during admission", &::test::relative_deadline_during_admission> {};
template<>
struct jh::test::tiny_test::test<"FIFO state model">
    : jh::test::tiny_test::test_definition<"FIFO state model", &::test::fifo_transition_model> {};
template<>
struct jh::test::tiny_test::session<"fifo synchronization module">
    : jh::test::tiny_test::session_definition<
          "fifo synchronization module",
          jh::test::tiny_test::test<"fifo admission">,
          jh::test::tiny_test::test<"fifo mutex handoff">,
          jh::test::tiny_test::test<"multiple mutex callers">,
          jh::test::tiny_test::test<"timed fifo cancellation">,
          jh::test::tiny_test::test<"simultaneous FIFO timeouts">,
          jh::test::tiny_test::test<"expired deadline nonblocking">,
          jh::test::tiny_test::test<"deadline before business grant">,
          jh::test::tiny_test::test<"relative deadline during admission">,
          jh::test::tiny_test::test<"FIFO state model">> {};
namespace test {
    [[maybe_unused]] const jh::test::tiny_test::session<"fifo synchronization module"> registration{};
} // namespace test
