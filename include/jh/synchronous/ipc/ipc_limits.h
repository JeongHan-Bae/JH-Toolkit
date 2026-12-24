/**
 * @copyright
 * Copyright 2025 JeongHan-Bae &lt;mastropseudo\@gmail.com&gt;
 * <br>
 * Licensed under the Apache License, Version 2.0 (the "License"); <br>
 * you may not use this file except in compliance with the License.<br>
 * You may obtain a copy of the License at<br>
 * <br>
 *     http://www.apache.org/licenses/LICENSE-2.0<br>
 * <br>
 * Unless required by applicable law or agreed to in writing, software<br>
 * distributed under the License is distributed on an "AS IS" BASIS,<br>
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.<br>
 * See the License for the specific language governing permissions and<br>
 * limitations under the License.<br>
 * <br>
 * Full license: <a href="https://github.com/JeongHan-Bae/JH-Toolkit?tab=Apache-2.0-1-ov-file#readme">GitHub</a>
 */
/**
 * @file ipc_limits.h
 * @brief Compile-time validation utilities for IPC object naming and POSIX-style path safety.
 *
 * <h3>Overview</h3>
 * <p>
 * This header defines <code>consteval</code> (compile-time evaluated) utilities
 * to enforce platform-aware constraints for InterProcess Coordination (IPC) primitives
 * implemented under <code>jh::sync::ipc</code>.
 * </p>
 *
 * <p>
 * It validates:
 * <ul>
 *   <li>IPC object names (used by semaphores, shared memory, conditions, etc.)</li>
 *   <li>POSIX-style relative paths (for safe file-based or namespace-based IPC)</li>
 * </ul>
 * All validation occurs entirely at <b>compile time</b> &mdash; no runtime overhead is introduced.
 * </p>
 *
 * <h3>Platform-specific limits</h3>
 * <ul>
 *   <li><b>FreeBSD / Darwin (macOS)</b>:
 *       maximum = 30 (strict BSD POSIX limit, 31 bytes including leading '/').</li>
 *   <li><b>Linux / Windows / WASM</b>:
 *       extended limit = 128 (safe portable maximum across modern systems).</li>
 *   <li><b>If <code>JH_FORCE_SHORT_SEM_NAME</code> is defined as 1,</b>
 *       the name length is treated as "same as BSD" (30) regardless of platform.
 *       This is used if a non-detected BSD-like environment is targeted or developing cross-platform code
 *       on non-BSD systems.</li>
 * </ul>
 * <p>
 * The limit is automatically selected at compile time using <code>jh/macros/platform.h</code>.
 * </p>
 *
 * <h4>Design philosophy</h4>
 * <p>
 * These checks are performed via <code>consteval</code> functions, ensuring:
 * <ul>
 *   <li>Invalid IPC names or paths cause <b>compile-time errors</b>.</li>
 *   <li>No runtime validation or branching is ever emitted.</li>
 *   <li>Validation logic is portable and deterministic across compilers.</li>
 * </ul>
 * This design provides early failure detection for illegal resource names
 * and guarantees identical IPC namespace semantics across all supported platforms.
 * </p>
 */

#pragma once

#include "jh/metax/t_str.h"
#include "jh/macros/platform.h"
#include <cstddef>

/**
 * @brief Controls whether leading "../" segments are allowed in
 * compile-time validated POSIX-style relative IPC paths.
 */
#ifndef JH_INTERPROCESS_ALLOW_PARENT_PATH
#define JH_INTERPROCESS_ALLOW_PARENT_PATH 0
#endif // guard: default parent-path allowance

/**
 * @brief Forces IPC object names to use the strict BSD length limit
 * (30 characters) regardless of detected platform.
 */
#ifndef JH_FORCE_SHORT_SEM_NAME
#define JH_FORCE_SHORT_SEM_NAME 0
#endif // guard: default semaphore name-length policy

/**
 * @brief Compile-time constraint and validation utilities for
 * <code>jh::sync::ipc</code>.
 *
 * This namespace provides <code>consteval</code>-based helpers used to
 * validate IPC object names and POSIX-style relative paths at compile time.
 * It is an internal support layer and not intended for direct runtime use.
 *
 * @see jh::sync::ipc
 */
namespace jh::sync::ipc::limits {

    // BSD-derived systems have strict 31-byte limit (including '/')
#if IS_DARWIN || IS_FREEBSD || JH_FORCE_SHORT_SEM_NAME
    inline constexpr std::size_t max_name_length = 30;
#else
    // Linux, Windows, WASM: more permissive; keep it conservative but practical
    inline constexpr std::size_t max_name_length = 128;
#endif // branches: short and standard semaphore-name limits

    namespace detail {
        /// Check if a character is valid in an IPC object name.
        consteval bool is_valid_name_char(char c) noexcept {
            return (c >= 'A' && c <= 'Z') ||
                   (c >= 'a' && c <= 'z') ||
                   (c >= '0' && c <= '9') ||
                   c == '_' || c == '-' || c == '.';
        }

    } // namespace detail

    /**
     * @brief Validate compile-time IPC object name (for semaphores, shared memory, etc.).
     *
     * <h4>Rules</h4>
     * <ul>
     *   <li>Length must be in range <b>[1, MaxLen]</b>; the default is <code>max_name_length</code>
     *       (30 on Darwin/FreeBSD or when <code>JH_FORCE_SHORT_SEM_NAME == 1</code>, 128 otherwise).</li>
     *   <li>Allowed characters: <code>[A-Za-z0-9_.-]</code>.</li>
     *   <li>No leading '/' (automatically added by the OS namespace).</li>
     * </ul>
     *
     * <h4>Template parameters</h4>
     * <ul>
     *   <li><code>S</code> &mdash; compile-time string representing base name.</li>
     *   <li><code>MaxLen</code> &mdash; optional override for system-specific maximum name length.</li>
     * </ul>
     *
     * @return <code>true</code> if the name is valid, otherwise <code>false</code>.
     */
    template<jh::meta::TStr S, std::size_t MaxLen = max_name_length>
    consteval bool valid_object_name() {
        if (S.size() < 1) return false;
        if (S.size() > MaxLen) return false;
        for (std::size_t i = 0; i < S.size(); ++i)
            if (!detail::is_valid_name_char(S.val()[i]))
                return false;
        return true;
    }

    /**
     * @brief Compile-time validation for POSIX-style relative paths.
     *
     * <h4>Rules</h4>
     * <ul>
     *   <li>Length in range [1, 128].</li>
     *   <li>Absolute paths forbidden (no leading <code>'/'</code>).</li>
     *   <li>The path <code>"."</code> is allowed to represent the current directory,
     *       but no other path may contain a segment equal to <code>"."</code>.</li>
     *   <li><code>".."</code> segments:
     *     <ul>
     *       <li>When <code>JH_INTERPROCESS_ALLOW_PARENT_PATH == 0</code> &rarr; forbidden.</li>
     *       <li>When <code>JH_INTERPROCESS_ALLOW_PARENT_PATH == 1</code> &rarr; leading <code>"../"</code>
     *       allowed but cannot occupy entire path, and no <code>".."</code> after content begins.</li>
     *     </ul>
     *   </li>
     *   <li>Allowed characters: <code>[A-Za-z0-9_.-/]</code>.</li>
     * </ul>
     */
    template<jh::meta::TStr S>
    consteval bool valid_relative_path() noexcept {
        if (S.size() < 1 || S.size() > 128) return false;
        if (S.val()[0] == '/') return false; // absolute path forbidden
        if (S.size() == 1 && S.val()[0] == '.') return true;

        std::size_t segment_begin = 0;
        for (std::size_t i = 0; i <= S.size(); ++i) {
            if (i != S.size() && S.val()[i] != '/') continue;
            if (i - segment_begin == 1 && S.val()[segment_begin] == '.')
                return false;
            segment_begin = i + 1;
        }

#if JH_GCC_LE_13
        // GCC13 is so flawed that it fails to properly
        // derive certain constexpr functions related to the NTTP template.
        // Occasionally, "this" fails to resolve, forcing us to implement workarounds.
        std::size_t i = 0;

#if JH_INTERPROCESS_ALLOW_PARENT_PATH     // Allow leading "../" segments
        while (i + 2 < S.size() &&
               S.val()[i] == '.' &&
               S.val()[i + 1] == '.' &&
               S.val()[i + 2] == '/')
        {
            i += 3;
        }
        if (i == S.size()) return false; // path cannot be only ../
#endif // guard: validation of permitted parent-path segments

        for (; i < S.size(); ++i) {
            if (!jh::meta::detail::is_path_char(S.val()[i]))
                return false;

            // reject ".." appearing mid-path
            if (S.val()[i] == '.' && i + 1 < S.size() && S.val()[i + 1] == '.')
                return false;
        }

        return true;
#else // JH_GCC_LE_13 == 0, normal implementation works
#if JH_INTERPROCESS_ALLOW_PARENT_PATH
        return S.template is_valid_relative_path<true>();
#else // JH_INTERPROCESS_ALLOW_PARENT_PATH == 0
        return S.template is_valid_relative_path<false>();
#endif // branches: parent-path allowance and rejection rules
#endif // branches: GCC 13 path-validation workaround and modern path
    }

} // namespace jh::sync::ipc::limits
