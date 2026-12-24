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
 * @file type_name.h
 * @author JeongHan-Bae <a href="mailto:mastropseudo&#64;gmail.com">&lt;mastropseudo\@gmail.com&gt;</a>
 * @brief Compile-time type name extraction using compiler-specific macros.
 *
 * This header provides <code>jh::macro::type_name&lt;T&gt;()</code>, which extracts
 * the unmangled type name of <code>T</code> from <code>__PRETTY_FUNCTION__</code>
 * (Clang/GCC) without requiring RTTI.
 *
 * <h3>Design Notes:</h3>
 * <ul>
 *   <li>Implemented with compiler-dependent "macro magic".</li>
 *   <li>No ABI or RTTI dependency &mdash; works even with <code>-fno-rtti</code>.</li>
 *   <li>Only intended for <b>debugging, logging, and diagnostics</b>.</li>
 *   <li><b>Do not</b> rely on this in production logic:
 *       <ul>
 *         <li>Output is <tt>compiler-</tt> and <tt>version-</tt>specific.</li>
 *         <li>Format may change between toolchains.</li>
 *         <li>No guarantees of stability across builds.</li>
 *       </ul>
 *   </li>
 * </ul>
 *
 * <h3>Usage Example:</h3>
 * @code
 *   std::cout << jh::macro::type_name&lt;int&gt;();            // "int"
 *   std::cout << jh::macro::type_name&lt;array&lt;int, 4&gt;&gt;();  // "jh::pod::array&lt;int, 4&gt;"
 * @endcode
 *
 * @note Falls back to <code>"unknown"</code> if compiler is unsupported.
 * @note Not suitable for serialization or program logic.
 *
 * @version <pre>1.3.x</pre>
 * @date <pre>2025</pre>
 */


#pragma once
#include <string_view>
#include "jh/macros/platform.h"

/**
 * @brief Internal macro-based utilities.
 *
 * <code>jh::macro</code> contains low-level helpers implemented using
 * compiler- or platform-specific macros.
 *
 * This namespace provides compiler-oriented infrastructure and diagnostic
 * utilities. <code>type_name&lt;T&gt;()</code> is available for user diagnostics;
 * its returned spelling is compiler-dependent and is not a stable program
 * identifier or serialization value.
 *
 * @note
 * Components in this namespace may depend on compiler extensions,
 * preprocessor macros, or platform-specific behavior.
 * They exist to support higher-level modules indirectly.
 */
namespace jh::macro {
    /**
     * @brief Extract the human-readable type name of <code>T</code> at compile time.
     *
     * Uses compiler-specific macros (Clang/GCC <code>__PRETTY_FUNCTION__</code>)
     * to obtain the unmangled type name of a template parameter.
     *
     * <h4>Key Properties:</h4>
     * <ul>
     *   <li>No RTTI dependency (works with <code>-fno-rtti</code>).</li>
     *   <li>Result is compiler- and version-specific.</li>
     *   <li>Evaluated entirely at compile time (constexpr).</li>
     * </ul>
     *
     * @warning
     * <ul>
     *   <li>Do <b>not</b> use this for serialization, persistence, or ABI logic.</li>
     *   <li>Intended solely for debugging, logging, and developer diagnostics.</li>
     *   <li>Format is <b>not stable</b> across compilers or versions.</li>
     * </ul>
     *
     * @tparam T The type to inspect.
     * @return <code>std::string_view</code> with the extracted type name,
     *         or <code>"unknown"</code> if extraction fails.
     */
    template<typename T>
    constexpr std::string_view type_name() {
#if IS_GCC || IS_CLANG
        constexpr std::string_view func = __PRETTY_FUNCTION__;
        // GCC:   constexpr std::string_view type_name() [with T = int]
        // Clang: std::string_view type_name() [T = int]

        constexpr std::string_view key = "T = ";
        const auto start = func.find(key);
        if (start == std::string_view::npos) {
            return "unknown";
        }

        const auto from = start + key.size();
        auto end = func.rfind(']');
        if (end == std::string_view::npos || end <= from) {
            return "unknown";
        }

#if IS_GCC
        constexpr std::string_view return_alias = "; std::string_view = ";
        const auto alias = func.find(return_alias, from);
        if (alias != std::string_view::npos && alias < end) end = alias;
#endif // guard: remove GCC's appended return-type alias

        return func.substr(from, end - from);
#else
        return "unknown";
#endif // branches: compiler type-name extraction and unknown fallback
    }
} // namespace jh::macro
