#define TINY_TEST_MAIN
#include "jh/test/tiny_test/tiny_test.hpp"

namespace test::tiny_test {
    using namespace jh::test::tiny_test;
} // namespace test::tiny_test

#include "jh/concurrency"
#include "jh/macros/platform.h"
#include <thread>
#include <latch>
#include <tuple>
#include <stdexcept>
#include <chrono>    // NOLINT force include for std::chrono_literals
#include <vector>
#include <atomic>
#include <string>

using namespace jh::conc;

namespace test {
    int function_retry_hook_calls = 0;

    void function_retry_hook() { ++function_retry_hook_calls; }

/// A simple type for testing.
    struct Counter {
        int value;

        explicit Counter(int v = 0) : value(v) {}
    };

/// A heavier type with string field for pointer-based tests.
    struct Foo {
        int x;
        std::string name;
    };

} // namespace test


// ==================== Tests ====================

namespace test {
void tiny_test_case_1() {
    auto sp = std::make_shared<test::Counter>(123);
    occ_box<test::Counter> box(sp);

    jh::test::tiny_test::expect(static_cast<bool>((box.read([](const test::Counter &c) { return c.value; }) == 123)), "box.read([](const test::Counter &c) { return c.value; }) == 123");

}
} // namespace test
template<>
struct jh::test::tiny_test::test<"occ_box construct from shared_ptr">
    : jh::test::tiny_test::test_definition<"occ_box construct from shared_ptr", &::test::tiny_test_case_1> {};
template<>
struct jh::test::tiny_test::session<"test module test_occ case 1">
    : jh::test::tiny_test::session_definition<
          "test module test_occ case 1", jh::test::tiny_test::test<"occ_box construct from shared_ptr">
      > {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_occ case 1"> registration_1{};
} // namespace test



namespace test {
void tiny_test_case_2() {
    occ_box<test::Counter> box(0);

    box.write([](test::Counter &c) { c.value = 42; });
    jh::test::tiny_test::expect(static_cast<bool>((box.read([](const test::Counter &c) { return c.value; }) == 42)), "box.read([](const test::Counter &c) { return c.value; }) == 42");

    auto r = box.try_read([](const test::Counter &c) { return c.value; });
    jh::test::tiny_test::expect(static_cast<bool>((r.has_value())), "r.has_value()");
    jh::test::tiny_test::expect(static_cast<bool>((r.value() == 42)), "r.value() == 42");

    bool ok = box.try_write([](test::Counter &c) { c.value = 77; });
    jh::test::tiny_test::expect(static_cast<bool>((ok)), "ok");
    jh::test::tiny_test::expect(static_cast<bool>((box.read([](const test::Counter &c) { return c.value; }) == 77)), "box.read([](const test::Counter &c) { return c.value; }) == 77");

    box.write_ptr([](const std::shared_ptr<const test::Counter> &old) {
        return std::make_shared<test::Counter>(old->value + 1);
    });
    jh::test::tiny_test::expect(static_cast<bool>((box.read([](const test::Counter &c) { return c.value; }) == 78)), "box.read([](const test::Counter &c) { return c.value; }) == 78");

    ok = box.try_write_ptr([](const std::shared_ptr<const test::Counter> &old) {
        return std::make_shared<test::Counter>(old->value + 10);
    });
    jh::test::tiny_test::expect(static_cast<bool>((ok)), "ok");
    jh::test::tiny_test::expect(static_cast<bool>((box.read([](const test::Counter &c) { return c.value; }) == 88)), "box.read([](const test::Counter &c) { return c.value; }) == 88");

}
} // namespace test
template<>
struct jh::test::tiny_test::test<"occ_box basic read/write">
    : jh::test::tiny_test::test_definition<"occ_box basic read/write", &::test::tiny_test_case_2> {};
template<>
struct jh::test::tiny_test::session<"test module test_occ case 2">
    : jh::test::tiny_test::session_definition<
          "test module test_occ case 2", jh::test::tiny_test::test<"occ_box basic read/write">
      > {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_occ case 2"> registration_2{};
} // namespace test



namespace test {
void tiny_test_case_3() {
    occ_box<test::Counter> box(0);
    auto v1 = box.get_version();
    box.write([](test::Counter &c) { c.value = 1; });
    auto v2 = box.get_version();
    jh::test::tiny_test::expect(static_cast<bool>((v2 > v1)), "v2 > v1");

}
} // namespace test
template<>
struct jh::test::tiny_test::test<"occ_box get_version increases">
    : jh::test::tiny_test::test_definition<"occ_box get_version increases", &::test::tiny_test_case_3> {};
template<>
struct jh::test::tiny_test::session<"test module test_occ case 3">
    : jh::test::tiny_test::session_definition<
          "test module test_occ case 3", jh::test::tiny_test::test<"occ_box get_version increases">
      > {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_occ case 3"> registration_3{};
} // namespace test






namespace test {
void tiny_test_case_4() {
    occ_box<test::Counter> a(1);
    occ_box<test::Counter> b(2);

    bool ok = apply_to(
            std::tie(a, b),
            std::tuple{
                    [](test::Counter &x) { x.value += 10; },
                    [](test::Counter &y) { y.value += 20; }
            }
    );

    jh::test::tiny_test::expect(static_cast<bool>((ok)), "ok");
    jh::test::tiny_test::expect(static_cast<bool>((a.read([](const test::Counter &c) { return c.value; }) == 11)), "a.read([](const test::Counter &c) { return c.value; }) == 11");
    jh::test::tiny_test::expect(static_cast<bool>((b.read([](const test::Counter &c) { return c.value; }) == 22)), "b.read([](const test::Counter &c) { return c.value; }) == 22");

}
} // namespace test
template<>
struct jh::test::tiny_test::test<"occ_box apply_to with two boxes">
    : jh::test::tiny_test::test_definition<"occ_box apply_to with two boxes", &::test::tiny_test_case_4> {};
template<>
struct jh::test::tiny_test::session<"test module test_occ case 4">
    : jh::test::tiny_test::session_definition<
          "test module test_occ case 4", jh::test::tiny_test::test<"occ_box apply_to with two boxes">
      > {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_occ case 4"> registration_4{};
} // namespace test



namespace test {
void tiny_test_case_5() {
    occ_box<test::Foo> a(std::make_shared<test::Foo>(test::Foo{1, "Alice"}));
    occ_box<test::Foo> b(std::make_shared<test::Foo>(test::Foo{2, "Bob"}));

    bool ok = apply_to(
            std::tie(a, b),
            std::make_tuple(
                    [](const std::shared_ptr<const test::Foo> &old) {
                        return std::make_shared<test::Foo>(test::Foo{old->x + 10, old->name + "-updated"});
                    },
                    [](const std::shared_ptr<const test::Foo> &old) {
                        return std::make_shared<test::Foo>(test::Foo{old->x + 20, old->name + "-updated"});
                    }
            )
    );

    jh::test::tiny_test::expect(static_cast<bool>((ok)), "ok");

    auto resA = a.read([](const test::Foo &f) { return f; });
    auto resB = b.read([](const test::Foo &f) { return f; });

    jh::test::tiny_test::expect(static_cast<bool>((resA.x == 11)), "resA.x == 11");
    jh::test::tiny_test::expect(static_cast<bool>((resA.name == "Alice-updated")), "resA.name == \"Alice-updated\"");
    jh::test::tiny_test::expect(static_cast<bool>((resB.x == 22)), "resB.x == 22");
    jh::test::tiny_test::expect(static_cast<bool>((resB.name == "Bob-updated")), "resB.name == \"Bob-updated\"");

}
} // namespace test
template<>
struct jh::test::tiny_test::test<"occ_box apply_to_ptr with two boxes">
    : jh::test::tiny_test::test_definition<"occ_box apply_to_ptr with two boxes", &::test::tiny_test_case_5> {};
template<>
struct jh::test::tiny_test::session<"test module test_occ case 5">
    : jh::test::tiny_test::session_definition<
          "test module test_occ case 5", jh::test::tiny_test::test<"occ_box apply_to_ptr with two boxes">
      > {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_occ case 5"> registration_5{};
} // namespace test



namespace test {
void tiny_test_case_6() {
    occ_box<test::Counter> a(5);
    occ_box<test::Counter> b(10);

    int add_a = 7;
    int add_b = 15;

    bool ok = apply_to(
            std::tie(a, b),
            std::tuple{
                    [=](test::Counter &x) { x.value += add_a; },   // capture add_a
                    [=](test::Counter &y) { y.value += add_b; }    // capture add_b
            }
    );

    jh::test::tiny_test::expect(static_cast<bool>((ok)), "ok");
    jh::test::tiny_test::expect(static_cast<bool>((a.read([](const test::Counter &c) { return c.value; }) == 5 + add_a)), "a.read([](const test::Counter &c) { return c.value; }) == 5 + add_a");
    jh::test::tiny_test::expect(static_cast<bool>((b.read([](const test::Counter &c) { return c.value; }) == 10 + add_b)), "b.read([](const test::Counter &c) { return c.value; }) == 10 + add_b");

}
} // namespace test
template<>
struct jh::test::tiny_test::test<"occ_box apply_to with lambda captures">
    : jh::test::tiny_test::test_definition<"occ_box apply_to with lambda captures", &::test::tiny_test_case_6> {};
template<>
struct jh::test::tiny_test::session<"test module test_occ case 6">
    : jh::test::tiny_test::session_definition<
          "test module test_occ case 6", jh::test::tiny_test::test<"occ_box apply_to with lambda captures">
      > {};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_occ case 6"> registration_6{};
} // namespace test


namespace test {
    struct transaction_result {
        bool contender_committed;
        bool single_write_committed;
        bool owner_committed;
        bool second_readable;
    };

    transaction_result run_transaction(bool force_retry, bool pointer_based = false) {
        jh::conc::occ_box<int> first(0), second(0);
        std::latch owner_entered(1), release_owner(1);
        bool owner_committed = false;

        std::thread owner([&] {
            if (pointer_based) {
                owner_committed = jh::conc::apply_to(std::tie(first, second), std::tuple{
                    [&](const std::shared_ptr<const int> &value) {
                        owner_entered.count_down();
                        release_owner.wait();
                        return std::make_shared<int>(*value + 1);
                    },
                    [](const std::shared_ptr<const int> &value) {
                        return std::make_shared<int>(*value + 1);
                    }
                });
            } else {
                owner_committed = jh::conc::apply_to(std::tie(first, second), std::tuple{
                    [&](int &value) {
                        owner_entered.count_down();
                        release_owner.wait();
                        ++value;
                    },
                    [](int &value) { ++value; }
                });
            }
        });

        owner_entered.wait();
        bool contender_committed = false;
        if (!force_retry) {
            contender_committed = jh::conc::apply_to(std::tie(first),
                std::tuple{[](int &value) { ++value; }});
        }
        const bool single_write_committed = first.try_write(
            [](int &value) { ++value; }, force_retry ? 2 : 1);
        release_owner.count_down();
        owner.join();

        const bool second_readable = second.try_read(
            [](const int &value) { return value; }).has_value();
        return {contender_committed, single_write_committed,
                owner_committed, second_readable};
    }

    void tiny_test_case_7() {
        using jh::test::tiny_test::expect;
        const auto contender = run_transaction(false);
        expect(!contender.contender_committed, "conflicting transaction is rejected");
        expect(!contender.single_write_committed, "failed contender preserves owner's flag");
        expect(contender.owner_committed, "owner commits after contender fails");
        expect(contender.second_readable, "owner releases both flags");

        const auto retry = run_transaction(true);
        expect(!retry.single_write_committed, "retry cannot write during multi-box transaction");
        expect(retry.owner_committed, "owner commits after rejected retry");
        expect(retry.second_readable, "owner releases both flags after retry");

        const auto pointer_contender = run_transaction(false, true);
        expect(!pointer_contender.contender_committed, "pointer transaction rejects contender");
        expect(!pointer_contender.single_write_committed, "pointer transaction keeps its flags");
        expect(pointer_contender.owner_committed, "pointer transaction commits");
        expect(pointer_contender.second_readable, "pointer transaction releases flags");

        jh::conc::occ_box<int> first(0), second(0);
        bool caught = false;
        try {
            (void) jh::conc::apply_to(std::tie(first, second), std::tuple{
                [](int &) { throw std::runtime_error("callback failure"); },
                [](int &) {}
            });
        } catch (const std::runtime_error &) {
            caught = true;
        }
        expect(caught, "callback failure propagates");
        expect(first.try_read([](const int &value) { return value; }).has_value(),
               "callback failure releases first flag");
        expect(second.try_read([](const int &value) { return value; }).has_value(),
               "callback failure releases second flag");
    }
} // namespace test

template<>
struct jh::test::tiny_test::test<"occ_box multi operation flags">
    : jh::test::tiny_test::test_definition<"occ_box multi operation flags", &::test::tiny_test_case_7> {};
template<>
struct jh::test::tiny_test::session<"test module test_occ case 7">
    : jh::test::tiny_test::session_definition<
          "test module test_occ case 7", jh::test::tiny_test::test<"occ_box multi operation flags">> {};
namespace test {
    [[maybe_unused]] const jh::test::tiny_test::session<"test module test_occ case 7"> registration_7{};
} // namespace test

namespace test {
    void tiny_test_case_8() {
        using jh::test::tiny_test::expect;
        jh::conc::occ_box<int> first(0), second(0);
        std::latch gate_held(1), release_gate(1);
        std::thread holder([&] {
            try {
                (void) jh::conc::apply_to(std::tie(first, second), std::tuple{
                    [&](int &) {
                        gate_held.count_down();
                        release_gate.wait();
                        throw std::runtime_error("release without publication");
                    },
                    [](int &) {}
                });
            } catch (const std::runtime_error &) {}
        });
        gate_held.wait();
        int copy_calls = 0;
        const bool copy_committed = first.try_write([&](int &value) {
            ++copy_calls;
            ++value;
        }, 3);
        int pointer_calls = 0;
        const bool pointer_committed = first.try_write_ptr([&](const std::shared_ptr<const int> &value) {
            ++pointer_calls;
            return std::make_shared<int>(*value + 1);
        }, 3);
        release_gate.count_down();
        holder.join();
        expect(!copy_committed && !pointer_committed,
               "bounded writes consume their attempts while the original gate is held");
        expect(copy_calls == 1 && pointer_calls == 1,
               "gate failures reuse each candidate without rerunning its callback");
        expect(first.get_version() == 0, "gate failures publish no State");
    }
} // namespace test

template<>
struct jh::test::tiny_test::test<"occ_box gate failure reuses candidate">
    : jh::test::tiny_test::test_definition<"occ_box gate failure reuses candidate", &::test::tiny_test_case_8> {};
template<>
struct jh::test::tiny_test::session<"test module test_occ case 8">
    : jh::test::tiny_test::session_definition<
          "test module test_occ case 8", jh::test::tiny_test::test<"occ_box gate failure reuses candidate">> {};
namespace test {
    [[maybe_unused]] const jh::test::tiny_test::session<"test module test_occ case 8"> registration_8{};
} // namespace test

namespace test {
    void tiny_test_case_9() {
        using jh::test::tiny_test::expect;
        jh::conc::occ_box<int> target(1), source(2);
        target = source;
        expect(target.get_version() == 1, "assignment advances the target history");
        expect(source.get_version() == 0, "assignment does not advance source history");
        auto *self = std::addressof(target);
        target = *self;
        expect(target.get_version() == 1, "self-assignment leaves target unchanged");
        bool rejected = false;
        try {
            (void) jh::conc::apply_to(std::tie(target, target),
                                      std::tuple{[](int &v) { ++v; }, [](int &v) { ++v; }});
        } catch (const std::invalid_argument &) {
            rejected = true;
        }
        expect(rejected, "duplicate transaction participant is rejected before publication");
        expect(target.get_version() == 1, "duplicate transaction does not partially publish");
    }
} // namespace test

template<>
struct jh::test::tiny_test::test<"occ_box assignment history and duplicate participant">
    : jh::test::tiny_test::test_definition<"occ_box assignment history and duplicate participant", &::test::tiny_test_case_9> {};
template<>
struct jh::test::tiny_test::session<"test module test_occ case 9">
    : jh::test::tiny_test::session_definition<
          "test module test_occ case 9", jh::test::tiny_test::test<"occ_box assignment history and duplicate participant">> {};
namespace test {
    [[maybe_unused]] const jh::test::tiny_test::session<"test module test_occ case 9"> registration_9{};
} // namespace test

namespace test {
    void tiny_test_case_10() {
        using jh::test::tiny_test::expect;
        jh::conc::occ_box<int> box(1);
        std::latch entered(1), resume(1);
        std::optional<int> result;
        std::thread reader([&] {
            result = box.try_read([&](const int &value) {
                entered.count_down();
                resume.wait();
                return value;
            }, 1);
        });
        entered.wait();
        box.write([](int &value) { ++value; });
        resume.count_down();
        reader.join();
        expect(!result, "read rejects a State replaced while its callback runs");
        expect(box.read([](const int &value) { return value; }) == 2,
               "subsequent read sees the committed value");

        bool null_initial = false, null_candidate = false;
        try { jh::conc::occ_box<int> invalid(std::shared_ptr<int>{}); }
        catch (const std::invalid_argument &) { null_initial = true; }
        try {
            (void) box.try_write_ptr([](const std::shared_ptr<const int> &) {
                return std::shared_ptr<int>{};
            });
        } catch (const std::invalid_argument &) { null_candidate = true; }
        expect(null_initial && null_candidate, "null snapshots and candidates are rejected");
    }
} // namespace test

template<>
struct jh::test::tiny_test::test<"occ_box snapshot validation and null pointers">
    : jh::test::tiny_test::test_definition<"occ_box snapshot validation and null pointers", &::test::tiny_test_case_10> {};
template<>
struct jh::test::tiny_test::session<"test module test_occ case 10">
    : jh::test::tiny_test::session_definition<
          "test module test_occ case 10", jh::test::tiny_test::test<"occ_box snapshot validation and null pointers">> {};
namespace test {
    [[maybe_unused]] const jh::test::tiny_test::session<"test module test_occ case 10"> registration_10{};
} // namespace test

namespace test {
    void tiny_test_case_11() {
        using jh::test::tiny_test::expect;
        jh::conc::occ_box<int> box(1), from(2), back(1);
        std::latch prepared(1), resume(1);
        std::atomic<int> callbacks{0};
        std::thread writer([&] {
            box.write([&](int &value) {
                if (callbacks.fetch_add(1, std::memory_order_relaxed) == 0) {
                    prepared.count_down();
                    resume.wait();
                }
                ++value;
            });
        });
        prepared.wait();
        box = from;
        box = back;
        resume.count_down();
        writer.join();
        expect(callbacks.load(std::memory_order_relaxed) == 2,
               "assignment cannot restore a stale State identity");
        expect(box.get_version() == 3, "target version follows its publication history");
        expect(box.read([](const int &value) { return value; }) == 2,
               "stale write recomputes from the latest target snapshot");
    }
} // namespace test

template<>
struct jh::test::tiny_test::test<"occ_box assignment prevents ABA">
    : jh::test::tiny_test::test_definition<"occ_box assignment prevents ABA", &::test::tiny_test_case_11> {};
template<>
struct jh::test::tiny_test::session<"test module test_occ case 11">
    : jh::test::tiny_test::session_definition<
          "test module test_occ case 11", jh::test::tiny_test::test<"occ_box assignment prevents ABA">> {};
namespace test {
    [[maybe_unused]] const jh::test::tiny_test::session<"test module test_occ case 11"> registration_11{};
} // namespace test

namespace test {
    void tiny_test_case_12() {
        using jh::test::tiny_test::expect;
        jh::conc::occ_box<int> first(0), second(0);
        std::latch entered(1), release(1);
        std::thread holder([&] {
            try {
                (void) jh::conc::apply_to(std::tie(first, second), std::tuple{
                    [&](int &) {
                        entered.count_down();
                        release.wait();
                        throw std::runtime_error("release Gate");
                    },
                    [](int &) {}
                });
            } catch (const std::runtime_error &) {}
        });
        entered.wait();

        int calls = 0;
        auto owned_count = std::make_unique<int>(0);
        int *hook_count = owned_count.get();
        auto move_only_hook = [owned = std::move(owned_count)]() mutable { ++*owned; };
        expect(!first.try_write([&](int &value) { ++calls; ++value; }, 3, std::move(move_only_hook)),
               "a bounded write fails while the transaction owns the Gate");
        expect(calls == 3 && *hook_count == 2,
               "nonempty move-only Hook starts a fresh attempt after each eligible failure");

        void (*empty_pointer)() = nullptr;
        std::function<void()> empty_function;
        calls = 0;
        expect(!first.try_write([&](int &value) { ++calls; ++value; }, 3, empty_pointer),
               "empty function pointer is skipped");
        expect(calls == 1, "empty function pointer preserves Gate Busy candidate reuse");
        calls = 0;
        expect(!first.try_write([&](int &value) { ++calls; ++value; }, 3, empty_function),
               "empty std::function is skipped");
        expect(calls == 1, "empty std::function preserves Gate Busy candidate reuse");

        calls = 0;
        function_retry_hook_calls = 0;
        expect(!first.try_write([&](int &value) { ++calls; ++value; }, 3, &function_retry_hook),
               "nonempty function pointer is accepted as Retry Hook");
        expect(calls == 3 && function_retry_hook_calls == 2,
               "function pointer Hook runs between bounded attempts");

        int pointer_calls = 0, pointer_hooks = 0;
        expect(!first.try_write_ptr([&](const std::shared_ptr<const int> &value) {
            ++pointer_calls;
            return std::make_shared<int>(*value + 1);
        }, 3, [&] { ++pointer_hooks; }), "bounded pointer write fails while Gate is held");
        expect(pointer_calls == 3 && pointer_hooks == 2,
               "pointer write executes Hook only between attempts");

        int zero_hooks = 0;
        expect(!first.try_write([](int &value) { ++value; }, 0, [&] { ++zero_hooks; }),
               "zero retries means one failed attempt");
        expect(zero_hooks == 0, "last failed attempt never executes Hook");
        release.count_down();
        holder.join();
        expect(first.get_version() == 0, "failed attempts publish no State");
    }
} // namespace test

template<>
struct jh::test::tiny_test::test<"occ_box bounded Retry Hook accounting">
    : jh::test::tiny_test::test_definition<"occ_box bounded Retry Hook accounting", &::test::tiny_test_case_12> {};
template<>
struct jh::test::tiny_test::session<"test module test_occ case 12">
    : jh::test::tiny_test::session_definition<
          "test module test_occ case 12", jh::test::tiny_test::test<"occ_box bounded Retry Hook accounting">> {};
namespace test {
    [[maybe_unused]] const jh::test::tiny_test::session<"test module test_occ case 12"> registration_12{};
} // namespace test

namespace test {
    void tiny_test_case_13() {
        using jh::test::tiny_test::expect;
        jh::conc::occ_box<int> box(0);
        std::latch prepared(1), resume(1);
        std::atomic<int> callbacks{0}, hooks{0}, retry_value{-1};
        bool hook_write_committed = false;
        std::thread writer([&] {
            box.write([&](int &value) {
                if (callbacks.fetch_add(1, std::memory_order_relaxed) == 0) {
                    prepared.count_down();
                    resume.wait();
                } else {
                    retry_value.store(value, std::memory_order_relaxed);
                }
                ++value;
            }, [&] {
                hooks.fetch_add(1, std::memory_order_relaxed);
                hook_write_committed = box.try_write([](int &value) { ++value; });
            });
        });
        prepared.wait();
        box.write([](int &value) { ++value; });
        resume.count_down();
        writer.join();
        expect(hooks.load(std::memory_order_relaxed) == 1 && hook_write_committed,
               "Hook runs after the failed writer releases its Gate");
        expect(callbacks.load(std::memory_order_relaxed) == 2 &&
               retry_value.load(std::memory_order_relaxed) == 2,
               "writer captures the State after Hook finishes");
        expect(box.read([](const int &value) { return value; }) == 3,
               "Hook and retried writer both commit without lost updates");

        jh::conc::occ_box<int> throwing(0);
        std::latch throw_prepared(1), throw_resume(1);
        bool propagated = false;
        std::thread throwing_writer([&] {
            try {
                throwing.write([&](int &value) {
                    throw_prepared.count_down();
                    throw_resume.wait();
                    ++value;
                }, [] { throw std::runtime_error("Retry Hook failed"); });
            } catch (const std::runtime_error &) { propagated = true; }
        });
        throw_prepared.wait();
        throwing.write([](int &value) { ++value; });
        throw_resume.count_down();
        throwing_writer.join();
        expect(propagated, "Hook exception propagates instead of retrying");
        expect(throwing.try_write([](int &value) { ++value; }),
               "Hook exception leaves the Gate available");
        expect(throwing.get_version() == 2,
               "throwing Hook does not publish its failed candidate");
    }
} // namespace test

template<>
struct jh::test::tiny_test::test<"occ_box blocking Retry Hook lifecycle">
    : jh::test::tiny_test::test_definition<"occ_box blocking Retry Hook lifecycle", &::test::tiny_test_case_13> {};
template<>
struct jh::test::tiny_test::session<"test module test_occ case 13">
    : jh::test::tiny_test::session_definition<
          "test module test_occ case 13", jh::test::tiny_test::test<"occ_box blocking Retry Hook lifecycle">> {};
namespace test {
    [[maybe_unused]] const jh::test::tiny_test::session<"test module test_occ case 13"> registration_13{};
} // namespace test

namespace test {
    void tiny_test_case_14() {
        using jh::test::tiny_test::expect;
        jh::conc::occ_box<int> box(1);
        std::latch entered(1), resume(1);
        std::atomic<int> callbacks{0}, hooks{0};
        std::optional<int> result;
        int delta = 5;
        std::thread reader([&] {
            result = box.try_read([&](const int &value, int &amount) {
                if (callbacks.fetch_add(1, std::memory_order_relaxed) == 0) {
                    entered.count_down();
                    resume.wait();
                }
                return value + amount;
            }, 2, [&] { hooks.fetch_add(1, std::memory_order_relaxed); }, delta);
        });
        entered.wait();
        box.write([](int &value) { ++value; });
        resume.count_down();
        reader.join();
        expect(result && *result == 7, "read retries from the State captured after Hook");
        expect(callbacks.load(std::memory_order_relaxed) == 2 &&
               hooks.load(std::memory_order_relaxed) == 1,
               "read Hook runs once between two formal attempts");

        int success_hooks = 0;
        expect(box.read([](const int &value, int &amount) { return value + amount; },
                        [&] { ++success_hooks; }, delta) == 7,
               "blocking read receives business arguments after Hook position");
        expect(success_hooks == 0, "successful first read does not execute Hook");

        box.write([](int &value, int &amount) { value += amount; }, nullptr, delta);
        expect(box.try_write([](int &value, int &amount) { value += amount; }, 1, nullptr, delta),
               "fixed nullptr position leaves business arguments with the write callback");
        box.write_ptr([](const std::shared_ptr<const int> &value, int &amount) {
            return std::make_shared<int>(*value + amount);
        }, nullptr, delta);
        expect(box.try_write_ptr([](const std::shared_ptr<const int> &value, int &amount) {
            return std::make_shared<int>(*value + amount);
        }, 1, nullptr, delta), "pointer callbacks also receive their business argument");
        expect(box.try_read([](const int &value, int &amount) { return value + amount; },
                            1, nullptr, delta) == 27,
               "all six APIs use the fixed Hook position");
    }
} // namespace test

template<>
struct jh::test::tiny_test::test<"occ_box read Retry Hook and fixed arguments">
    : jh::test::tiny_test::test_definition<"occ_box read Retry Hook and fixed arguments", &::test::tiny_test_case_14> {};
template<>
struct jh::test::tiny_test::session<"test module test_occ case 14">
    : jh::test::tiny_test::session_definition<
          "test module test_occ case 14", jh::test::tiny_test::test<"occ_box read Retry Hook and fixed arguments">> {};
namespace test {
    [[maybe_unused]] const jh::test::tiny_test::session<"test module test_occ case 14"> registration_14{};
} // namespace test

namespace test {
    void tiny_test_case_15() {
        using jh::test::tiny_test::expect;
        jh::conc::occ_box<int> box(0);
        std::latch prepared(1), resume(1);
        std::atomic<int> callbacks{0}, hooks{0};
        std::thread writer([&] {
            box.write_ptr([&](const std::shared_ptr<const int> &value) {
                if (callbacks.fetch_add(1, std::memory_order_relaxed) == 0) {
                    prepared.count_down();
                    resume.wait();
                }
                return std::make_shared<int>(*value + 1);
            }, [&] { hooks.fetch_add(1, std::memory_order_relaxed); });
        });
        prepared.wait();
        box.write([](int &value) { ++value; });
        resume.count_down();
        writer.join();
        expect(callbacks.load(std::memory_order_relaxed) == 2 &&
               hooks.load(std::memory_order_relaxed) == 1,
               "pointer writer invokes Hook between stale and fresh candidate construction");
        expect(box.read([](const int &value) { return value; }) == 2,
               "pointer writer commits from the post-Hook snapshot");

        std::latch read_entered(1), read_resume(1);
        std::atomic<int> read_calls{0}, read_hooks{0};
        int read_result = -1;
        std::thread reader([&] {
            read_result = box.read([&](const int &value) {
                if (read_calls.fetch_add(1, std::memory_order_relaxed) == 0) {
                    read_entered.count_down();
                    read_resume.wait();
                }
                return value;
            }, [&] { read_hooks.fetch_add(1, std::memory_order_relaxed); });
        });
        read_entered.wait();
        box.write([](int &value) { ++value; });
        read_resume.count_down();
        reader.join();
        expect(read_result == 3 && read_calls.load(std::memory_order_relaxed) == 2 &&
               read_hooks.load(std::memory_order_relaxed) == 1,
               "blocking read invokes Hook after validation failure and returns a fresh result");
    }
} // namespace test

template<>
struct jh::test::tiny_test::test<"occ_box pointer and read Retry Hook paths">
    : jh::test::tiny_test::test_definition<"occ_box pointer and read Retry Hook paths", &::test::tiny_test_case_15> {};
template<>
struct jh::test::tiny_test::session<"test module test_occ case 15">
    : jh::test::tiny_test::session_definition<
          "test module test_occ case 15", jh::test::tiny_test::test<"occ_box pointer and read Retry Hook paths">> {};
namespace test {
    [[maybe_unused]] const jh::test::tiny_test::session<"test module test_occ case 15"> registration_15{};
} // namespace test
