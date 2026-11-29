#define TINY_TEST_MAIN
#include "jh/test/tiny_test/tiny_test.hpp"

namespace test::tiny_test {
    using namespace jh::test::tiny_test;
} // namespace test::tiny_test

#include "jh/async"
#include "jh/synchronous/fifo_timed_mutex.h"
#include "jh/macros/platform.h"
#include <chrono>
#include <iostream>
#include <vector>
#include <string>
#include <thread>
#include <latch>
#include <variant>
#include <sstream>
#include <tuple>

namespace test {
class observed_fifo_timed_mutex {
public:
    observed_fifo_timed_mutex() { instance = this; }
    ~observed_fifo_timed_mutex() { instance = nullptr; }
    observed_fifo_timed_mutex(const observed_fifo_timed_mutex &) = delete;
    observed_fifo_timed_mutex &operator=(const observed_fifo_timed_mutex &) = delete;

    void lock() { mutex_.lock(); }
    bool try_lock() { return mutex_.try_lock(); }
    void unlock() { mutex_.unlock(); }
    template<typename Rep, typename Period>
    bool try_lock_for(const std::chrono::duration<Rep, Period> &duration) {
        return mutex_.try_lock_for(duration);
    }
    template<typename Clock, typename Duration>
    bool try_lock_until(const std::chrono::time_point<Clock, Duration> &deadline) {
        return mutex_.try_lock_until(deadline);
    }
    [[nodiscard]] std::size_t waiting_count() const { return mutex_.waiting_count(); }

    static inline observed_fifo_timed_mutex *instance = nullptr;

private:
    jh::sync::fifo_timed_mutex mutex_;
};

void wait_for_fifo_waiters(std::size_t count) {
    while (observed_fifo_timed_mutex::instance->waiting_count() < count)
        std::this_thread::yield();
}

void fifo_slot_admission() {
    using namespace std::chrono_literals;
    std::latch owner_entered(1), release_owner(1);
    std::vector<int> received;
    jh::async::slot_hub<observed_fifo_timed_mutex> hub(std::chrono::milliseconds::max());
    auto input = hub.make_listener<int>();
    auto run = [&](jh::async::listener<int> &listener) -> jh::async::slot {
        for (;;) {
            const int value = co_await listener;
            received.push_back(value);
            if (value == 0) {
                owner_entered.count_down();
                release_owner.wait();
            }
            co_yield {};
        }
    };
    jh::async::slot s = run(input);
    hub.bind_slot(s);
    s.spawn();
    jh::async::event_signal<int> signal;
    signal.connect(&input);

    bool owner_accepted = false, first_accepted = false, second_accepted = false;
    std::thread owner([&] { owner_accepted = signal.emit(0); });
    owner_entered.wait();
    std::thread first([&] { first_accepted = signal.emit(1); });
    wait_for_fifo_waiters(1);
    std::thread second([&] { second_accepted = signal.emit(2); });
    wait_for_fifo_waiters(2);
    release_owner.count_down();
    owner.join();
    first.join();
    second.join();

    jh::test::tiny_test::expect(owner_accepted && first_accepted && second_accepted,
                                "all FIFO events are accepted");
    jh::test::tiny_test::expect(received == std::vector<int>{0, 1, 2},
                                "FIFO hub delivers in observed registration order");
}

template<jh::concepts::timed_excl_lockable Mutex>
void check_slot_admission() {
    using namespace std::chrono_literals;
    std::latch entered(1);
    std::latch release(1);
    std::vector<int> received;
    jh::async::slot_hub<Mutex> hub(20ms);
    auto listener = hub.template make_listener<int>();
    auto run = [&](jh::async::listener<int> &input) -> jh::async::slot {
        for (;;) {
            const int value = co_await input;
            received.push_back(value);
            if (value == 1) {
                entered.count_down();
                release.wait();
            }
            co_yield {};
        }
    };
    jh::async::slot s = run(listener);
    hub.bind_slot(s);
    s.spawn();
    jh::async::event_signal<int> signal;
    signal.connect(&listener);

    bool first_accepted = false;
    std::thread first([&] { first_accepted = signal.emit(1); });
    entered.wait();
    const bool overloaded_accepted = signal.emit(2);
    release.count_down();
    first.join();
    const bool recovered_accepted = signal.emit(3);

    jh::test::tiny_test::expect(first_accepted, "first event is delivered");
    jh::test::tiny_test::expect_not(overloaded_accepted, "event times out under pressure");
    jh::test::tiny_test::expect(recovered_accepted, "later event is delivered after pressure subsides");
    jh::test::tiny_test::expect(received == std::vector<int>{1, 3}, "only accepted events reach the slot");
}

void slot_lock_selection() {
    check_slot_admission<std::timed_mutex>();
    check_slot_admission<jh::sync::fifo_timed_mutex>();
}
} // namespace test

template<>
struct jh::test::tiny_test::test<"Slot lock selection">
    : jh::test::tiny_test::test_definition<"Slot lock selection", &::test::slot_lock_selection> {};
template<>
struct jh::test::tiny_test::session<"slot lock selection">
    : jh::test::tiny_test::session_definition<
          "slot lock selection", jh::test::tiny_test::test<"Slot lock selection">> {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"slot lock selection"> lock_selection_registration{};
} // namespace test

template<>
struct jh::test::tiny_test::test<"FIFO slot admission">
    : jh::test::tiny_test::test_definition<"FIFO slot admission", &::test::fifo_slot_admission> {};
template<>
struct jh::test::tiny_test::session<"FIFO slot composition">
    : jh::test::tiny_test::session_definition<
          "FIFO slot composition", jh::test::tiny_test::test<"FIFO slot admission">> {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"FIFO slot composition"> fifo_admission_registration{};
} // namespace test


namespace test {
void tiny_test_case_1() {
    using namespace std::chrono_literals;
    using jh::async::slot;
    using jh::async::slot_hub;
    using jh::async::listener;
    using jh::async::event_signal;

    std::ostringstream out{};
    std::mutex out_mtx;
    auto safe_out = [&](const std::string &s) {
        std::lock_guard guard(out_mtx);
        out << s;
    };

    slot_hub hub(1000ms);
    auto make_slot = [&](listener<int> &aw_int) -> slot {
        safe_out("[slot coro] started\n");

        for (;;) {
            auto v1 = co_await aw_int;
            safe_out("[slot coro] int = " + std::to_string(v1) + "\n");
            co_yield {};
        }
    };

    auto aw_int = hub.make_listener<int>();

    event_signal<int> sig_int;

    sig_int.connect(&aw_int);
    slot s = make_slot(aw_int);

    hub.bind_slot(s);

    s.spawn(); // Manually start the coroutine

    std::thread emit_int([&]{
        for (int i = 0; i < 5; ++i) {
            safe_out("[emit-int] emit(" + std::to_string(i) + ")\n");
            sig_int.emit(i);
        }
    });

    emit_int.join();
    auto log = out.str();

    jh::test::tiny_test::expect(static_cast<bool>((log.find("[slot coro] started") != std::string::npos)), "log.find(\"[slot coro] started\") != std::string::npos");

    for (int i = 0; i < 5; ++i) {
        std::string emit_tag = "[emit-int] emit(" + std::to_string(i) + ")\n";
        std::string slot_tag = "[slot coro] int = " + std::to_string(i) + "\n";

        auto pos_emit = log.find(emit_tag);
        jh::test::tiny_test::expect(static_cast<bool>((pos_emit != std::string::npos)), "pos_emit != std::string::npos");

        auto pos_slot = log.find(slot_tag, pos_emit);
        jh::test::tiny_test::expect(static_cast<bool>((pos_slot != std::string::npos)), "pos_slot != std::string::npos");
    }


}
} // namespace test
template<>
struct jh::test::tiny_test::test<"Basic Test">
    : jh::test::tiny_test::test_definition<"Basic Test", &::test::tiny_test_case_1> {};
template<>
struct jh::test::tiny_test::session<"test module test_slot case 1">
    : jh::test::tiny_test::session_definition<
          "test module test_slot case 1", jh::test::tiny_test::test<"Basic Test">
      > {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_slot case 1"> registration_1{};
} // namespace test



namespace test {
void tiny_test_case_2() {
    using namespace std::chrono_literals;
    using jh::async::slot;
    using jh::async::slot_hub;
    using jh::async::listener;
    using jh::async::event_signal;

    std::ostringstream out{};
    std::mutex out_mtx;
    auto safe_out = [&](const std::string &s) {
        std::lock_guard guard(out_mtx);
        out << s;
    };

    slot_hub hub(1000ms);

    auto make_slot = [&](listener<int> &aw_int) -> slot {
        safe_out("[slot coro] started\n");

        // Wait until first >=5
        for (;;) {
            int v = co_await aw_int;
            if (v < 5) {
                co_yield {};
            } else {
                break;
            }
        }

        // Main loop
        for (;;) {
            int v = co_await aw_int;
            safe_out("[slot coro] int = " + std::to_string(v) + "\n");
            co_yield {};
        }
    };

    auto aw_int = hub.make_listener<int>();
    event_signal<int> sig_int;

    sig_int.connect(&aw_int);
    slot s = make_slot(aw_int);
    hub.bind_slot(s);

    s.spawn(); // start coro

    std::thread emit_int([&] {
        // 0 to 10
        for (int i = 0; i <= 10; i++) {
            safe_out("[emit-int] emit(" + std::to_string(i) + ")\n");
            sig_int.emit(i);
        }
        // 9 to 0
        for (int i = 9; i >= 0; i--) {
            safe_out("[emit-int] emit(" + std::to_string(i) + ")\n");
            sig_int.emit(i);
        }
    });

    emit_int.join();

    const std::string log = out.str();

    jh::test::tiny_test::expect(static_cast<bool>((log.find("[slot coro] started") != std::string::npos)), "log.find(\"[slot coro] started\") != std::string::npos");

    std::string tag10 = "[slot coro] int = 10";
    size_t pos_first10 = log.find(tag10);
    jh::test::tiny_test::expect(static_cast<bool>((pos_first10 != std::string::npos)), "pos_first10 != std::string::npos");

    std::string log_before10 = log.substr(0, pos_first10);

    for (int k = 0; k <= 5; k++) {
        std::string t = "[slot coro] int = " + std::to_string(k);
        jh::test::tiny_test::expect(static_cast<bool>((log_before10.find(t) == std::string::npos)), "log_before10.find(t) == std::string::npos");
    }

    auto count_occ = [&](const std::string &needle) {
        size_t pos = 0, cnt = 0;
        while ((pos = log.find(needle, pos)) != std::string::npos) {
            cnt++;
            pos += needle.size();
        }
        return cnt;
    };

    for (int k = 0; k <= 5; k++) {
        std::string t = "[slot coro] int = " + std::to_string(k) + "\n";
        jh::test::tiny_test::expect(static_cast<bool>((count_occ(t) == 1)), "count_occ(t) == 1");
    }

    for (int k = 6; k <= 9; k++) {
        std::string t = "[slot coro] int = " + std::to_string(k) + "\n";
        jh::test::tiny_test::expect(static_cast<bool>((count_occ(t) == 2)), "count_occ(t) == 2");
    }

    jh::test::tiny_test::expect(static_cast<bool>((count_occ("[slot coro] int = 10\n") == 1)), "count_occ(\"[slot coro] int = 10\\n\") == 1");

}
} // namespace test
template<>
struct jh::test::tiny_test::test<"Conditional Start Test">
    : jh::test::tiny_test::test_definition<"Conditional Start Test", &::test::tiny_test_case_2> {};
template<>
struct jh::test::tiny_test::session<"test module test_slot case 2">
    : jh::test::tiny_test::session_definition<
          "test module test_slot case 2", jh::test::tiny_test::test<"Conditional Start Test">
      > {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_slot case 2"> registration_2{};
} // namespace test



namespace test {
void tiny_test_case_3() {
    using namespace std::chrono_literals;

    using jh::async::slot;
    using jh::async::slot_hub;
    using jh::async::listener;
    using jh::async::event_signal;

    using Event = std::tuple<size_t, int>;   // <signal_id, value>

    std::ostringstream out{};
    std::mutex out_mtx;
    auto safe_out = [&](const std::string &s) {
        std::lock_guard guard(out_mtx);
        out << s;
    };

    slot_hub hub(1000ms);

    // multi-signal listener
    auto ml = hub.make_listener<Event>();


    // slot
    auto make_slot = [&](listener<Event>& ml) -> slot {
        safe_out("[slot coro] started\n");

        for (;;) {
            auto [idx, v] = co_await ml;

            if (idx == 0)
                safe_out("[slot coro] int1 = " + std::to_string(v)+ "\n");
            else if (idx == 1)
                safe_out("[slot coro] int2 = " + std::to_string(v)+ "\n");

            co_yield {};
        }
    };

    slot s = make_slot(ml);
    hub.bind_slot(s);

    s.spawn();

    // First emitter sends values 0..4.
    std::thread t1([&] {
        event_signal<Event> sig1;
        sig1.connect(&ml);
        for (int i = 0; i < 5; i++) {
            safe_out("[emit-1] emit(" + std::to_string(i)+ ")\n");
            sig1.emit(0, i);
        }
    });

    // Second emitter sends values 10..14.
    std::thread t2([&] {
        event_signal<Event> sig2;
        sig2.connect(&ml);
        for (int i = 10; i < 15; i++) {
            safe_out("[emit-2] emit(" + std::to_string(i)+ ")\n");
            sig2.emit(1, i);
        }
    });

    t1.join();
    t2.join();

    const std::string log = out.str();

    jh::test::tiny_test::expect(static_cast<bool>((log.find("[slot coro] started") != std::string::npos)), "log.find(\"[slot coro] started\") != std::string::npos");

    // ---- For signal 1 (0..4), expect int1 = N ----
    for (int v = 0; v < 5; v++) {
        std::string emit_tag = "[emit-1] emit(" + std::to_string(v) + ")\n";
        std::string slot_tag = "[slot coro] int1 = " + std::to_string(v) + "\n";
        std::string impossible_slot_tag = "[slot coro] int2 = " + std::to_string(v) + "\n";

        // emit must appear
        auto pos_emit = log.find(emit_tag);
        jh::test::tiny_test::expect(static_cast<bool>((pos_emit != std::string::npos)), "pos_emit != std::string::npos");

        // valid slot output must appear AFTER corresponding emit
        auto pos_slot = log.find(slot_tag, pos_emit);
        jh::test::tiny_test::expect(static_cast<bool>((pos_slot != std::string::npos)), "pos_slot != std::string::npos");

        // impossible output must *never* appear anywhere
        jh::test::tiny_test::expect(static_cast<bool>((log.find(impossible_slot_tag) == std::string::npos)), "log.find(impossible_slot_tag) == std::string::npos");
    }

    // ---- For signal 2 (10..14), expect int2 = N ----
    for (int v = 10; v < 15; v++) {
        std::string emit_tag = "[emit-2] emit(" + std::to_string(v) + ")\n";
        std::string slot_tag = "[slot coro] int2 = " + std::to_string(v) + "\n";
        std::string impossible_slot_tag = "[slot coro] int1 = " + std::to_string(v) + "\n";

        // emit must appear
        auto pos_emit = log.find(emit_tag);
        jh::test::tiny_test::expect(static_cast<bool>((pos_emit != std::string::npos)), "pos_emit != std::string::npos");

        // valid slot output must appear AFTER corresponding emit
        auto pos_slot = log.find(slot_tag, pos_emit);
        jh::test::tiny_test::expect(static_cast<bool>((pos_slot != std::string::npos)), "pos_slot != std::string::npos");

        // impossible output must *never* appear anywhere
        jh::test::tiny_test::expect(static_cast<bool>((log.find(impossible_slot_tag) == std::string::npos)), "log.find(impossible_slot_tag) == std::string::npos");
    }


}
} // namespace test
template<>
struct jh::test::tiny_test::test<"Multi-Signal Single-Listener Test">
    : jh::test::tiny_test::test_definition<"Multi-Signal Single-Listener Test", &::test::tiny_test_case_3> {};
template<>
struct jh::test::tiny_test::session<"test module test_slot case 3">
    : jh::test::tiny_test::session_definition<
          "test module test_slot case 3", jh::test::tiny_test::test<"Multi-Signal Single-Listener Test">
      > {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_slot case 3"> registration_3{};
} // namespace test



namespace test {
void tiny_test_case_4() {
    using namespace std::chrono_literals;

    using jh::async::slot;
    using jh::async::slot_hub;
    using jh::async::listener;
    using jh::async::event_signal;

    using Payload = std::variant<int, std::string>;
    using Event = std::tuple<size_t, Payload>;  // <signal_id, payload>

    // expected values
    std::vector<int> expected_int1 = {0, 1, 2};
    std::vector<int> expected_int2 = {10, 11, 12};
    std::vector<std::string> expected_str = {"A", "B", "C"};

    // actual collected values
    std::vector<int> vec_int1, vec_int2;
    std::vector<std::string> vec_str;

    std::ostringstream out{};
    std::mutex out_mtx;
    auto safe_out = [&](const std::string &s) {
        std::lock_guard guard(out_mtx);
        out << s;
    };

    slot_hub hub(1000ms);

    auto ml = hub.make_listener<Event>();

    // slot coroutine
    auto make_slot = [&](listener<Event> &ml) -> slot {
        safe_out("[slot coro] started\n");

        for (;;) {
            // Manually unpack to avoid gcc warning
#if IS_GCC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif // guard: suppress GCC maybe-uninitialized warning for this test
            auto ev = co_await ml;
            auto idx = std::get<0>(ev);
            auto payload = std::get<1>(ev);
#if IS_GCC
#pragma GCC diagnostic pop
#endif // guard: restore GCC diagnostics after the slot test
            if (idx == 0) {
                int v = std::get<int>(payload);
                vec_int1.emplace_back(v);
                safe_out("[slot coro] int1 = " + std::to_string(v) + "\n");
            }
            else if (idx == 1) {
                int v = std::get<int>(payload);
                vec_int2.emplace_back(v);
                safe_out("[slot coro] int2 = " + std::to_string(v) + "\n");
            }
            else if (idx == 2) {
                const std::string &s = std::get<std::string>(payload);
                vec_str.emplace_back(s);
                safe_out("[slot coro] str = " + s + "\n");
            }

            co_yield {};
        }
    };

    slot s = make_slot(ml);
    hub.bind_slot(s);

    s.spawn();

    // emitters
    std::thread t1([&] {
        event_signal<Event> sig;
        sig.connect(&ml);
        for (int v : expected_int1) {
            safe_out("[emit-0] emit(" + std::to_string(v) + ")\n");
            sig.emit(0, v);
        }
    });

    std::thread t2([&] {
        event_signal<Event> sig;
        sig.connect(&ml);
        for (int v : expected_int2) {
            safe_out("[emit-1] emit(" + std::to_string(v) + ")\n");
            sig.emit(1, v);
        }
    });

    std::thread t3([&] {
        event_signal<Event> sig;
        sig.connect(&ml);
        for (auto &s : expected_str) {
            safe_out("[emit-2] emit(" + s + ")\n");
            sig.emit(2, s);
        }
    });

    t1.join();
    t2.join();
    t3.join();

    const std::string log = out.str();

    jh::test::tiny_test::expect(static_cast<bool>((log.find("[slot coro] started") != std::string::npos)), "log.find(\"[slot coro] started\") != std::string::npos");

    // compare vectors (strict equality)
    jh::test::tiny_test::expect(static_cast<bool>((vec_int1 == expected_int1)), "vec_int1 == expected_int1");
    jh::test::tiny_test::expect(static_cast<bool>((vec_int2 == expected_int2)), "vec_int2 == expected_int2");
    jh::test::tiny_test::expect(static_cast<bool>((vec_str == expected_str)), "vec_str == expected_str");

}
} // namespace test
template<>
struct jh::test::tiny_test::test<"Different-Type Event Test">
    : jh::test::tiny_test::test_definition<"Different-Type Event Test", &::test::tiny_test_case_4> {};
template<>
struct jh::test::tiny_test::session<"test module test_slot case 4">
    : jh::test::tiny_test::session_definition<
          "test module test_slot case 4", jh::test::tiny_test::test<"Different-Type Event Test">
      > {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_slot case 4"> registration_4{};
} // namespace test



namespace test {
void tiny_test_case_5() {
    using namespace std::chrono_literals;

    using jh::async::slot;
    using jh::async::slot_hub;
    using jh::async::listener;
    using jh::async::event_signal;

    const int STOP_VALUE = 999;

    // expected
    std::vector<int> expected_ints = {1, 2, 3, STOP_VALUE};
    std::vector<std::string> expected_strs = {"A", "B", "C"};

    // actual
    std::vector<int> vec_int;
    std::vector<std::string> vec_str;

    std::latch switched(1);

    // --- logging ---
    std::ostringstream out{};
    std::mutex out_mtx;
    auto safe_out = [&](const std::string &s) {
        std::lock_guard guard(out_mtx);
        out << s;
    };

    slot_hub hub(1000ms);

    auto li_int = hub.make_listener<int>();
    auto li_str = hub.make_listener<std::string>();

    auto make_slot = [&](listener<int> &aw_int, listener<std::string> &aw_str) -> slot {
        safe_out("[slot coro] started\n");

        // Phase 1: read ints
        for (;;) {
            int v = co_await aw_int;
            vec_int.emplace_back(v);
            safe_out("[slot coro] int = " + std::to_string(v) + "\n");

            if (v == STOP_VALUE) {
                switched.count_down();
                break;            // leave int loop
            }
            co_yield {};
        }

        // Phase 2: read strings
        for (;;) {
            auto s = co_await aw_str;
            vec_str.emplace_back(s);
            safe_out("[slot coro] str = " + s + "\n");
            co_yield {};
        }
    };

    slot s = make_slot(li_int, li_str);
    hub.bind_slot(s);
    s.spawn();

    // --- emitters ---

    // emit ints 1,2,3,STOP_VALUE
    std::thread t1([&] {
        event_signal<int> sig;
        sig.connect(&li_int);

        for (int v : expected_ints) {
            safe_out("[emit-int] " + std::to_string(v) + "\n");
            sig.emit(v);
        }
    });

    // after switch, emit strings A,B,C
    std::thread t2([&] {
        event_signal<std::string> sig;
        sig.connect(&li_str);

        switched.wait();

        for (auto &sval : expected_strs) {
            safe_out("[emit-str] " + sval + "\n");
            sig.emit(sval);
        }
    });

    t1.join();
    t2.join();

    const std::string log = out.str();

    jh::test::tiny_test::expect(static_cast<bool>((log.find("[slot coro] started") != std::string::npos)), "log.find(\"[slot coro] started\") != std::string::npos");

    // vector match
    jh::test::tiny_test::expect(static_cast<bool>((vec_int == expected_ints)), "vec_int == expected_ints");
    jh::test::tiny_test::expect(static_cast<bool>((vec_str == expected_strs)), "vec_str == expected_strs");

}
} // namespace test
template<>
struct jh::test::tiny_test::test<"Two-Listener Switch Test">
    : jh::test::tiny_test::test_definition<"Two-Listener Switch Test", &::test::tiny_test_case_5> {};
template<>
struct jh::test::tiny_test::session<"test module test_slot case 5">
    : jh::test::tiny_test::session_definition<
          "test module test_slot case 5", jh::test::tiny_test::test<"Two-Listener Switch Test">
      > {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_slot case 5"> registration_5{};
} // namespace test

namespace test {
void tiny_test_case_6() {
    struct frame_probe {
        int *destroyed;
        ~frame_probe() { ++*destroyed; }
    };

    auto make_slot = [](int &destroyed) -> jh::async::slot {
        frame_probe probe{&destroyed};
        co_await std::suspend_always{};
    };

    int destroyed = 0;
    {
        auto owned = make_slot(destroyed);
        owned.spawn();
    }
    jh::test::tiny_test::expect(destroyed == 1, "slot destruction releases its coroutine frame");

    int moved_destroyed = 0;
    {
        auto source = make_slot(moved_destroyed);
        auto destination = std::move(source);
        destination.spawn();
    }
    jh::test::tiny_test::expect(moved_destroyed == 1, "moving a slot keeps one frame owner");
}
} // namespace test
template<>
struct jh::test::tiny_test::test<"Slot owns its coroutine frame">
    : jh::test::tiny_test::test_definition<"Slot owns its coroutine frame", &::test::tiny_test_case_6> {};
template<>
struct jh::test::tiny_test::session<"test module test_slot case 6">
    : jh::test::tiny_test::session_definition<
          "test module test_slot case 6", jh::test::tiny_test::test<"Slot owns its coroutine frame">
      > {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_slot case 6"> registration_6{};
} // namespace test

