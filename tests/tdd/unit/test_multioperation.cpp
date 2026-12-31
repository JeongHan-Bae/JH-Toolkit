#define TINY_TEST_MAIN
#include "jh/test/tiny_test/tiny_test.hpp"
#include "jh/concurrent/occ_box.h"

#include <atomic>
#include <array>
#include <algorithm>
#include <functional>
#include <latch>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <tuple>
#include <utility>

namespace test::tuple_like {
    template<typename First, typename Second>
    struct duo {
        First first;
        Second second;
    };


    template<std::size_t I, typename First, typename Second>
    decltype(auto) get(duo<First, Second> &value) noexcept {
        if constexpr (I == 0) return (value.first);
        else return (value.second);
    }

    template<std::size_t I, typename First, typename Second>
    decltype(auto) get(const duo<First, Second> &value) noexcept {
        if constexpr (I == 0) return (value.first);
        else return (value.second);
    }

    template<std::size_t I, typename First, typename Second>
    decltype(auto) get(duo<First, Second> &&value) noexcept {
        if constexpr (I == 0) return std::forward<First>(value.first);
        else return std::forward<Second>(value.second);
    }

} // namespace test::tuple_like

namespace std {
    template<typename First, typename Second>
    struct tuple_size<test::tuple_like::duo<First, Second>> : integral_constant<size_t, 2> {};

    template<typename First, typename Second>
    struct tuple_element<0, test::tuple_like::duo<First, Second>> { using type = First; };

    template<typename First, typename Second>
    struct tuple_element<1, test::tuple_like::duo<First, Second>> { using type = Second; };

} // namespace std

namespace test {
    using jh::test::tiny_test::expect;
    using jh::conc::occ_box;

    void read_and_overlap() {
        occ_box<int> a(2), b(3);
        occ_box<std::string> label("ready");
        const auto &constant = label;
        auto values = jh::conc::read_from(std::tuple{std::cref(constant), std::ref(a), std::ref(a)},
            [](const std::string &name, const int &first, const int &again) {
                return name + std::to_string(first + again);
            });
        expect(values && *values == "ready4", "read deduplicates a Box and accepts const heterogeneous input");
        expect(a.get_version() == 0 && label.get_version() == 0,
               "consistent read changes neither version");

        const bool committed = jh::conc::apply_from_to(std::tie(a, b), std::tie(a, b),
            [](const int &first, const int &second) {
                return std::pair{first + second, first - second};
            });
        expect(committed && a.read([](const int &value) { return value; }) == 5 &&
               b.read([](const int &value) { return value; }) == -1,
               "overlapping read and write sets publish both values");
        expect(a.get_version() == 1 && b.get_version() == 1 && label.get_version() == 0,
               "each write target advances once and an unwritten Box stays unchanged");
        expect(jh::conc::apply_from_to(std::tie(a, b), std::tie(a, b),
            [](const int &first, const int &second) {
                return std::array{first - 1, second + 1};
            }), "std::array result is consumed as a two-element tuple-like output");
        expect(jh::conc::apply_from_to(std::tie(label, a), std::tie(a),
            [](const std::string &, const int &value) { return std::tuple{value + 1}; }),
            "read-only source can participate in a successful read-write transaction");
        expect(label.get_version() == 0,
               "a read-only transaction participant does not advance its version");
    }

    void pointer_and_failure_cleanup() {
        occ_box<std::string> first("one"), second("two");
        auto writes = std::pair{std::ref(first), std::ref(second)};
        const auto pointer_write = std::pair{
            [](const std::shared_ptr<const std::string> &old) {
                return std::make_shared<std::string>(*old + "!");
            },
            [](const std::shared_ptr<const std::string> &old) {
                return std::make_shared<std::string>(*old + "!");
            }
        };
        expect(jh::conc::apply_to(writes, pointer_write), "pair input supports pointer replacement");
        expect(first.read([](const std::string &value) { return value; }) == "one!" &&
               second.read([](const std::string &value) { return value; }) == "two!",
               "pointer transaction publishes both states");

        bool duplicate_threw = false;
        try {
            (void) jh::conc::apply_from_to(std::tie(first), std::tie(second, second),
                [](const std::string &value) { return std::pair{value, value}; });
        } catch (const std::invalid_argument &) {
            duplicate_threw = true;
        }
        expect(duplicate_threw && second.get_version() == 1,
               "duplicate write targets throw before publishing");

        bool null_threw = false;
        try {
            (void) jh::conc::apply_from_to(std::tie(first), std::tie(second),
                [](const std::string &) {
                    return std::tuple{std::shared_ptr<const std::string>{}};
                });
        } catch (const std::invalid_argument &) {
            null_threw = true;
        }
        expect(null_threw && second.get_version() == 1,
               "null pointer output throws before publication");

        bool later_null_threw = false;
        try {
            (void) jh::conc::apply_from_to(std::tie(first), std::tie(first, second),
                [](const std::string &value) {
                    return std::pair{
                        std::make_shared<const std::string>(value + " candidate"),
                        std::shared_ptr<const std::string>{}
                    };
                });
        } catch (const std::invalid_argument &) {
            later_null_threw = true;
        }
        expect(later_null_threw && first.get_version() == 1 && second.get_version() == 1,
               "a later null pointer output cannot partially publish an earlier candidate");

        expect(jh::conc::apply_from_to(std::tie(first), std::tie(second),
            [](const std::string &value) {
                return std::tuple{std::make_shared<const std::string>(value + " copy")};
            }), "pointer read-write transaction succeeds after rejected candidates");
        expect(second.read([](const std::string &value) { return value; }) == "one! copy",
               "failed transactions leave the Gate reusable");

        occ_box<std::shared_ptr<int>> nested(std::make_shared<int>(7));
        expect(jh::conc::apply_from_to(std::tie(nested), std::tie(nested),
            [](const std::shared_ptr<int> &value) {
                return std::tuple{std::make_shared<int>(*value + 1)};
            }), "a pointer-valued T uses value mode when the output type is exactly T");
        expect(nested.read([](const std::shared_ptr<int> &value) { return *value; }) == 8,
               "pointer-valued T publishes the newly constructed value");
    }

    void bounded_retry_and_hook() {
        occ_box<int> first(1), second(2);
        std::latch entered(1), resume(1);
        std::thread holder([&] {
            (void) jh::conc::apply_to(std::tie(first, second), std::tuple{
                [&](int &value) { entered.count_down(); resume.wait(); ++value; },
                [](int &value) { ++value; }
            });
        });
        entered.wait();
        int read_calls = 0;
        auto failed_read = jh::conc::try_read_from(std::tie(first, second),
            [&](const int &, const int &) { ++read_calls; return 0; }, 0);
        expect(!failed_read && read_calls == 0,
               "a failed Gate attempt does not execute the business Callable");

        int hook_calls = 0;
        int write_calls = 0;
        const bool committed = jh::conc::try_apply_to(std::tie(first, second), std::tuple{
            [&](int &value) { ++write_calls; ++value; },
            [](int &value) { ++value; }
        }, 2, [&] { ++hook_calls; resume.count_down(); holder.join(); });
        expect(committed && hook_calls == 1 && write_calls == 1,
               "Hook runs once between Gate attempts and business Callable runs once");

        std::latch read_entered(1), read_resume(1);
        std::thread read_holder([&] {
            (void) jh::conc::apply_to(std::tie(first), std::tuple{
                [&](int &value) { read_entered.count_down(); read_resume.wait(); ++value; }
            });
        });
        read_entered.wait();
        int read_write_calls = 0;
        expect(!jh::conc::try_apply_from_to(std::tie(first), std::tie(second),
            [&](const int &value) {
                ++read_write_calls;
                return std::tuple{value};
            }, 0) && read_write_calls == 0,
            "zero retries means one Gate attempt for read-write transactions");
        int read_hooks = 0;
        int successful_read_calls = 0;
        auto fresh = jh::conc::try_read_from(std::tie(first),
            [&](const int &value) { ++successful_read_calls; return value; }, 2,
            [&] { ++read_hooks; read_resume.count_down(); read_holder.join(); });
        expect(fresh && *fresh == 4 && read_hooks == 1 && successful_read_calls == 1,
               "read Hook runs once and the read Callable executes after Gate acquisition");

        bool threw = false;
        try {
            (void) jh::conc::apply_from_to(std::tie(first), std::tie(second),
                [](const int &) -> std::tuple<int> { throw std::runtime_error("business failure"); });
        } catch (const std::runtime_error &) {
            threw = true;
        }
        expect(threw && jh::conc::apply_from_to(std::tie(first), std::tie(second),
            [](const int &value) { return std::tuple{value}; }),
            "business exceptions release all transaction Gates");
    }

    void concurrent_joint_snapshot() {
        occ_box<int> first(0), second(1000);
        std::atomic<bool> valid{true};
        std::thread writer([&] {
            for (int i = 0; i < 2000; ++i) {
                while (!jh::conc::apply_from_to(std::tie(first, second), std::tie(first, second),
                    [](const int &a, const int &b) { return std::pair{a + 1, b - 1}; })) {
                    std::this_thread::yield();
                }
            }
        });
        std::thread reader([&] {
            for (int i = 0; i < 2000; ++i) {
                auto result = jh::conc::read_from(std::tie(first, second),
                    [](const int &a, const int &b) { return a + b; });
                if (result && *result != 1000) valid.store(false, std::memory_order_relaxed);
            }
        });
        writer.join();
        reader.join();
        expect(valid.load(std::memory_order_relaxed) && first.get_version() == 2000 &&
               second.get_version() == 2000,
               "joint read never accepts a partially published two-Box update");
    }

    struct one_shot_update {
        std::unique_ptr<int> increment;
        void operator()(int &value) && { value += *increment; }
    };

    void one_shot_and_read_write_retry() {
        occ_box<int> first(1), second(10);
        expect(jh::conc::apply_to(std::tie(first), std::tuple{one_shot_update{std::make_unique<int>(2)}}),
               "rvalue-only move-only Callable runs once after Gate acquisition");
        auto read_result = jh::conc::read_from(std::array{std::ref(first), std::ref(second)},
            [](const int &a, const int &b) { return a + b; });
        expect(read_result && *read_result == 13, "array of reference wrappers is a read set");

        std::latch entered(1), resume(1);
        std::thread holder([&] {
            (void) jh::conc::apply_to(std::tie(first, second), std::tuple{
                [&](int &value) { entered.count_down(); resume.wait(); ++value; },
                [](int &value) { ++value; }
            });
        });
        entered.wait();
        int hooks = 0;
        int business = 0;
        const bool committed = jh::conc::try_apply_from_to(std::tie(first, second), std::tie(second),
            [&](const int &a, const int &b) {
                ++business;
                return std::tuple{a + b};
            }, 2, [&] { ++hooks; resume.count_down(); holder.join(); });
        expect(committed && hooks == 1 && business == 1,
               "read-write retry invokes Hook between attempts and business Callable once");
        expect(second.read([](const int &value) { return value; }) == 15,
               "read-write retry uses the post-Hook snapshot");
    }

    void custom_tuple_like_sets_and_output() {
        occ_box<int> first(2), second(3);
        auto reads = tuple_like::duo{std::ref(first), std::ref(second)};
        auto functions = tuple_like::duo{
            [](int &value) { ++value; },
            [](int &value) { --value; }
        };
        expect(jh::conc::apply_to(reads, std::move(functions)),
               "custom ADL tuple-like supplies write Boxes and Callables");
        auto read_result = jh::conc::read_from(reads,
            [](const int &a, const int &b) { return a + b; });
        expect(read_result && *read_result == 5,
               "custom ADL tuple-like supplies a consistent read set");
        expect(jh::conc::apply_from_to(reads, reads,
            [](const int &a, const int &b) { return tuple_like::duo{a + b, a - b}; }),
            "custom ADL tuple-like supplies read-write output values");
        expect(first.read([](const int &value) { return value; }) == 5 &&
               second.read([](const int &value) { return value; }) == 1,
               "custom tuple-like outputs publish in write-set order");
        expect(jh::conc::apply_from_to(reads, reads,
            [](const int &a, const int &b) {
                return tuple_like::duo{
                    std::make_shared<const int>(a + 1),
                    std::make_shared<const int>(b + 1)
                };
            }), "custom tuple-like outputs support pointer replacement");
        expect(first.read([](const int &value) { return value; }) == 6 &&
               second.read([](const int &value) { return value; }) == 2,
               "custom pointer outputs retain their values");
    }

    void partial_gate_and_hook_exception() {
        occ_box<int> first(1), second(2), third(3);
        std::array<occ_box<int> *, 3> boxes{&first, &second, &third};
        std::sort(boxes.begin(), boxes.end(), [](auto *left, auto *right) {
            return std::less<std::atomic<jh::conc::detail::commit_gate> *>{}(
                jh::conc::detail::transaction_access::gate(*left),
                jh::conc::detail::transaction_access::gate(*right));
        });
        std::latch entered(1), resume(1);
        std::thread holder([&] {
            (void) jh::conc::apply_to(std::tie(*boxes[2]), std::tuple{
                [&](int &value) { entered.count_down(); resume.wait(); ++value; }
            });
        });
        entered.wait();
        int business = 0;
        const bool committed = jh::conc::apply_from_to(
            std::tie(*boxes[0], *boxes[1], *boxes[2]), std::tie(*boxes[0]),
            [&](const int &a, const int &b, const int &c) {
                ++business;
                return std::tuple{a + b + c};
            });
        expect(!committed && business == 0,
               "partial Gate failure returns without invoking business code");
        expect(jh::conc::apply_to(std::tie(*boxes[0]), std::tuple{
            [](int &value) { ++value; }
        }), "a Gate acquired before the failed Gate is released");

        bool hook_threw = false;
        try {
            (void) jh::conc::try_read_from(std::tie(*boxes[0], *boxes[2]),
                [](const int &a, const int &b) { return a + b; }, 2,
                [&] { throw std::runtime_error("hook failure"); });
        } catch (const std::runtime_error &) {
            hook_threw = true;
        }
        expect(hook_threw && jh::conc::apply_to(std::tie(*boxes[0]), std::tuple{
            [](int &value) { ++value; }
        }), "throwing Retry Hook holds no partially acquired Gate");
        resume.count_down();
        holder.join();
    }

    struct constructed_value {
        int number;
        explicit constructed_value(int input) : number(input) {
            if (input == 999) throw std::runtime_error("candidate construction failed");
        }
    };

    void candidate_failure_is_atomic() {
        occ_box<constructed_value> first(1), second(2);
        bool threw = false;
        try {
            (void) jh::conc::apply_from_to(std::tie(first, second), std::tie(first, second),
                [](const constructed_value &, const constructed_value &) {
                    return std::pair{3, 999};
                });
        } catch (const std::runtime_error &) {
            threw = true;
        }
        expect(threw && first.get_version() == 0 && second.get_version() == 0,
               "a later candidate construction failure publishes no earlier candidate");
        expect(first.read([](const constructed_value &value) { return value.number; }) == 1 &&
               second.read([](const constructed_value &value) { return value.number; }) == 2,
               "failed candidate construction preserves both old values");
        expect(jh::conc::apply_from_to(std::tie(first), std::tie(second),
            [](const constructed_value &value) { return std::tuple{value.number + 1}; }),
            "all Gates remain reusable after candidate construction throws");
    }

} // namespace test

template<>
struct jh::test::tiny_test::test<"multioperation read and overlap">
    : jh::test::tiny_test::test_definition<"multioperation read and overlap", &::test::read_and_overlap> {};
template<>
struct jh::test::tiny_test::test<"multioperation pointer and cleanup">
    : jh::test::tiny_test::test_definition<"multioperation pointer and cleanup", &::test::pointer_and_failure_cleanup> {};
template<>
struct jh::test::tiny_test::test<"multioperation bounded retry">
    : jh::test::tiny_test::test_definition<"multioperation bounded retry", &::test::bounded_retry_and_hook> {};
template<>
struct jh::test::tiny_test::test<"multioperation joint snapshot">
    : jh::test::tiny_test::test_definition<"multioperation joint snapshot", &::test::concurrent_joint_snapshot> {};
template<>
struct jh::test::tiny_test::test<"multioperation one-shot and read-write retry">
    : jh::test::tiny_test::test_definition<"multioperation one-shot and read-write retry",
        &::test::one_shot_and_read_write_retry> {};
template<>
struct jh::test::tiny_test::test<"multioperation custom tuple-like">
    : jh::test::tiny_test::test_definition<"multioperation custom tuple-like",
        &::test::custom_tuple_like_sets_and_output> {};
template<>
struct jh::test::tiny_test::test<"multioperation partial gate and hook exception">
    : jh::test::tiny_test::test_definition<"multioperation partial gate and hook exception",
        &::test::partial_gate_and_hook_exception> {};
template<>
struct jh::test::tiny_test::test<"multioperation candidate failure is atomic">
    : jh::test::tiny_test::test_definition<"multioperation candidate failure is atomic",
        &::test::candidate_failure_is_atomic> {};

template<>
struct jh::test::tiny_test::session<"test module multioperation">
    : jh::test::tiny_test::session_definition<"test module multioperation",
        jh::test::tiny_test::test<"multioperation read and overlap">,
        jh::test::tiny_test::test<"multioperation pointer and cleanup">,
        jh::test::tiny_test::test<"multioperation bounded retry">,
        jh::test::tiny_test::test<"multioperation joint snapshot">,
        jh::test::tiny_test::test<"multioperation one-shot and read-write retry">,
        jh::test::tiny_test::test<"multioperation custom tuple-like">,
        jh::test::tiny_test::test<"multioperation partial gate and hook exception">,
        jh::test::tiny_test::test<"multioperation candidate failure is atomic">> {};

namespace test {
    [[maybe_unused]] const jh::test::tiny_test::session<"test module multioperation"> registration{};
} // namespace test
