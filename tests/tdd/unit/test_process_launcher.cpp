#define TINY_TEST_MAIN
#include "jh/test/tiny_test/tiny_test.hpp"

namespace test::tiny_test {
    using namespace jh::test::tiny_test;
} // namespace test::tiny_test

#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "jh/synchronous/ipc/process_launcher.h"
#include "support/process_launcher_script_fixture.hpp"

namespace {
    using exit_one_launcher = jh::sync::ipc::process_launcher<"tdd_unit_process_launcher_exit_one">;
    using missing_launcher = jh::sync::ipc::process_launcher<"tdd_ipc_missing_exec_fixture">;
    using arguments_launcher = jh::sync::ipc::process_launcher<"tdd_unit_process_launcher_arguments">;
    using script_launcher = jh::sync::ipc::process_launcher<
        test::process_launcher_fixture::script_name(), false>;
} // anonymous namespace

namespace test {
    void process_launcher_exec_failure_contracts() {
        jh::test::tiny_test::expect_throw<std::runtime_error>([&] {
            auto missing_executable = missing_launcher::start();
            (void) missing_executable.wait();
        }, "start throws when exec cannot find the requested executable");

        auto exit_one = exit_one_launcher::start();
        const auto result = exit_one.wait();
        jh::test::tiny_test::expect(
            result.has_value() && result.value() == 1,
            "a successfully executed program may exit with code one"
        );
    }

    void process_launcher_argument_contracts() {
        const std::string padded = "XalphaY";
        jh::runtime_arr<std::string_view> args{
            std::string_view{padded.data() + 1, 5}, "two words", "", "quote\"inside", "slash\\"
        };

        auto child = arguments_launcher::start(std::move(args));
        const auto result = child.wait();
        jh::test::tiny_test::expect(
            result.has_value() && result.value() == 0,
            "arguments are passed separately to executable children"
        );

        jh::test::tiny_test::expect_throw<std::invalid_argument>([] {
            auto invalid = arguments_launcher::start({std::string_view{"a\0b", 3}});
            (void) invalid.wait();
        }, "embedded NUL characters are rejected before launching");

        {
            const process_launcher_fixture::temporary_script script_file{};
            auto script = script_launcher::start({"alpha", "two words", ""});
            const auto script_result = script.wait();
            jh::test::tiny_test::expect(
                script_result.has_value() && script_result.value() == 0,
                "generated scripts receive the same arguments on both platforms"
            );

            auto rejected_by_script = script_launcher::start({"wrong", "two words", ""});
            const auto rejected_result = rejected_by_script.wait();
            jh::test::tiny_test::expect(
                rejected_result.has_value() && rejected_result.value() == 1,
                "generated script exit codes are preserved"
            );

#if IS_WINDOWS
            jh::test::tiny_test::expect_throw<std::invalid_argument>([] {
                auto invalid = script_launcher::start({"a&b"});
                (void) invalid.wait();
            }, "Windows command scripts reject shell control characters");
#endif // guard: Windows command-script contracts
        }

        jh::test::tiny_test::expect_throw<std::runtime_error>([] {
            auto missing_script = script_launcher::start();
            (void) missing_script.wait();
        }, "missing scripts fail before a process handle is returned");
    }

} // namespace test

template<>
struct jh::test::tiny_test::test<"process launcher reports exec failure">
    : jh::test::tiny_test::test_definition<
          "process launcher reports exec failure",
          &::test::process_launcher_exec_failure_contracts
      > {};

template<>
struct jh::test::tiny_test::test<"process launcher arguments">
    : jh::test::tiny_test::test_definition<
          "process launcher arguments",
          &::test::process_launcher_argument_contracts
      > {};

template<>
struct jh::test::tiny_test::session<"process_launcher">
    : jh::test::tiny_test::session_definition<
          "process_launcher",
          jh::test::tiny_test::test<"process launcher reports exec failure">,
          jh::test::tiny_test::test<"process launcher arguments">
      > {};

namespace test {
    [[maybe_unused]] const tiny_test::session<"process_launcher"> process_launcher_session{};
} // namespace test
