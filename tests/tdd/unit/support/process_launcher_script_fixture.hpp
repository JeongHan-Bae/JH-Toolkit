/**
 * @file process_launcher_script_fixture.hpp
 * @brief Render a shared script test contract as CMD or Bash at runtime.
 */

#pragma once

#include "jh/macros/platform.h"
#include "jh/metax/t_str.h"
#include <array>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

namespace test::process_launcher_fixture {
    consteval auto script_name() {
#if IS_WINDOWS
        return jh::meta::TStr{"tdd_unit_process_launcher_script.cmd"};
#else
        return jh::meta::TStr{"tdd_unit_process_launcher_script.sh"};
#endif // branches: platform script extensions
    }

    struct expect_argument {
        unsigned position;
        std::string_view value;
        unsigned failure_exit;
    };

    inline constexpr std::array contract{
        expect_argument{1, "alpha", 1},
        expect_argument{2, "two words", 2},
        expect_argument{3, "", 3}
    };

    inline std::string render_script() {
#if IS_WINDOWS
        std::string script = "@echo off\n";
        for (const auto &check : contract) {
            script += "if not \"%~" + std::to_string(check.position) + "\"==\"" +
                      std::string{check.value} + "\" exit /b " +
                      std::to_string(check.failure_exit) + "\n";
        }
        script += "exit /b 0\n";
#else
        std::string script = "#!/usr/bin/env bash\n";
        for (const auto &check : contract) {
            script += "[ \"${" + std::to_string(check.position) + "}\" = '" +
                      std::string{check.value} + "' ] || exit " +
                      std::to_string(check.failure_exit) + "\n";
        }
        script += "exit 0\n";
#endif // branches: CMD and Bash renderings of the same argument contract
        return script;
    }

    struct temporary_script {
        const std::filesystem::path path{script_name().val()};

        temporary_script() {
            std::ofstream output(path, std::ios::trunc);
            output << render_script();
            output.close();
            if (!output) throw std::runtime_error("failed to create process launcher script fixture");
#if IS_POSIX
            std::filesystem::permissions(path, std::filesystem::perms::owner_exec,
                                         std::filesystem::perm_options::add);
#endif // guard: POSIX scripts need execute permission
        }

        ~temporary_script() {
            std::error_code error;
            std::filesystem::remove(path, error);
        }
    };
} // namespace test::process_launcher_fixture
