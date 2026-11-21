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
 * @file stringify.h
 * @brief Stream output adapters (<code>operator<<</code>) for POD containers and utilities.
 *
 * This header provides inline <code>operator<<</code> overloads for types in <code>jh::pod</code>,
 * producing human-readable, debug-friendly representations on <code>std::ostream</code>.
 *
 * <h3>Important Notes:</h3>
 * <ul>
 *   <li>These outputs are intended for <b>debugging, inspection, and logging</b>.</li>
 *   <li><b>They do not define a stable serialization format</b> &mdash; output may change across compiler,
 *       platform, or version differences.</li>
 *   <li>Do <b>not</b> use these printers for persistence, network protocols, or ABI-sensitive data.</li>
 *   <li>If you need true serialization:
 *       <ul>
 *         <li>Implement your own <code>operator<<</code> / <code>to_string</code> overloads.</li>
 *         <li>Or use <code>jh::utils::base64</code> helpers, which provide proper encode/decode.</li>
 *       </ul>
 *   </li>
 *   <li>All overloads are declared <code>inline</code>. In C++17+, this does <b>not</b> force inlining,
 *       but provides <b>weak linkage semantics</b>, allowing safe inclusion in multiple translation units
 *       without ODR violations, and optional overriding elsewhere.</li>
 * </ul>
 *
 * <h3>jh::utils::base64 (recommended for serialization)</h3>
 * Provides a minimal and consistent interface for encoding and decoding binary data.
 *
 * <ul>
 *   <li><code>std::string encode(const std::uint8_t *data, std::size_t len) noexcept;</code><br/>
 *       Encode raw bytes into a Base64 string.</li>
 *
 *   <li><code>std::vector&lt;std::uint8_t&gt; decode(const std::string &input);</code><br/>
 *       Decode a Base64 string into a new byte buffer.</li>
 *
 *   <li><code>jh::pod::bytes_view decode(const std::string &input, std::vector&lt;std::uint8_t&gt;& buffer);</code><br/>
 *       Decode into a provided <code>std::vector&lt;std::uint8_t&gt;</code> and return a
 *       <code>bytes_view</code> pointing into it (useful for flat binary operations).</li>
 *
 *   <li><code>jh::pod::string_view decode(const std::string &input, std::string& buffer);</code><br/>
 *       Decode into a provided <code>std::string</code> and return a
 *       <code>string_view</code> pointing into it (useful for text-like operations).</li>
 * </ul>
 *
 * These APIs are suitable for real serialization and deserialization,
 * unlike the human-readable printers in this file.
 *
 * These APIs provide predictable serialization and deserialization.
 * Use them if you need to persist or exchange data between systems.
 *
 * <h3>Examples of Debug Printers</h3>
 *
 * Stream adapters (<code>operator&lt;&lt;</code>) follow a layered visual convention
 * distinguishing between <b>owning types</b>, <b>view types</b>, and <b>semantic wrappers</b>.
 *
 * <ol>
 *   <li>
 *     <b>Owning Types (Value Containers)</b> &mdash; use <b>bare structural delimiters</b>.
 *     <ul>
 *       <li><code>pod::array&lt;T, N&gt;</code> &rarr; <code>[1, 2, 3]</code></li>
 *       <li><code>pod::array&lt;char, N&gt;</code> &rarr; <code>"escaped&bsol;tstring"</code></li>
 *       <li><code>pod::pair&lt;T1, T2&gt;</code> &rarr; <code>{a, b}</code></li>
 *       <li><code>pod::tuple&lt;Ts...&gt;</code> &rarr; <code>()</code>, <code>(1,)</code>, <code>(1, 2, 3)</code></li>
 *     </ul>
 *   </li>
 *   <li>
 *     <b>View Types (Non-owning References)</b> &mdash; prefixed with their type name to clarify borrowed semantics.
 *     <ul>
 *       <li><code>pod::span&lt;T&gt;</code> &rarr; <code>span&lt;int&gt;[1, 2, 3]</code></li>
 *       <li><code>pod::string_view</code> &rarr; <code>string_view"hello"</code></li>
 *       <li><code>pod::bytes_view</code> &rarr; <code>base64'...'</code></li>
 *     </ul>
 *   <li>
 *     <b>Semantic Wrappers</b> &mdash; printed with <b>keywords</b> to express meaning rather than structure.
 *     <ul>
 *       <li><code>pod::optional&lt;T&gt;</code> &rarr; <code>value</code> or <code>nullopt</code></li>
 *       <li><code>typed::monostate</code> &rarr; <code>null</code></li>
 *       <li><code>pod::bitflags&lt;N&gt;</code> &rarr; <code>0x'ABCD'</code> or <code>0b'0101'</code></li>
 *     </ul>
 *   </li>
 *   <li>
 *     <b>Nesting</b> &mdash; all printers are composable: nested POD types print recursively,
 *     preserving their delimiters at each layer.
 *     <br/>
 *     Example: <code>pod::array&lt;pod::tuple&lt;int, int&gt;, 2&gt;</code> &rarr;
 *     <code>[(1, 2), (3, 4)]</code>
 *   </li>
 * </ol>
 */
#pragma once

#include "jh/pods/pod_like.h"
#include <ostream>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <iomanip>
#include "jh/typing/monostate.h"
#include "jh/detail/base64_common.h"
#include "jh/macros/type_name.h"
#include "jh/pods/array.h"
#include "jh/pods/bits.h"
#include "jh/pods/bytes_view.h"
#include "jh/pods/optional.h"
#include "jh/pods/pair.h"
#include "jh/pods/span.h"
#include "jh/pods/string_view.h"
#include "jh/pods/tuple.h"

namespace jh::pod {

    /**
     * @brief Checks whether a type can be streamed to <code>std::ostream</code>.
     *
     * Evaluates whether <code>os << value</code> is a valid expression producing
     * <code>std::ostream&</code>.
     *
     * @note
     * This concept relies on ADL. Users may override or extend streamability
     * by providing their own <code>operator&lt;&lt;</code>.
     *
     * @warning
     * Intended for debugging and inspection only.
     * Not a guarantee of production-grade output.
     */
    template<typename T>
    concept streamable = requires(std::ostream &os, const T &value) {
        { os << value } -> std::same_as<std::ostream &>;
    };

    /**
     * @brief Debug-only constraint for POD-like types printable to <code>std::ostream</code>.
     *
     * Combines <code>jh::pod::pod_like</code> with <code>streamable</code>, while
     * explicitly excluding fundamental types, enums, and raw pointers.
     *
     * <p>
     * This concept exists solely to enable the printers in the
     * <code>jh::pod</code>'s stringify submodule.
     * </p>
     *
     * @note
     * <b>Important:</b> This constraint is intentionally weak and <b>easily affected</b>
     * by ADL and <code>using</code>-introduced <code>operator&lt;&lt;</code> overloads.
     * The exact set of printable types may change depending on the surrounding
     * namespace context.
     * <br>
     * Because of this, <b>it is not suitable as a production or contractual constraint</b>.
     * Its purpose is <b>debugging, inspection, and logging only</b>, where
     * observability is preferred over strict interface guarantees.
     *
     * @warning
     * Do not rely on this concept for serialization, persistence, ABI logic,
     * or cross-module interface enforcement.
     */
    template<typename T>
    concept streamable_pod =
    jh::pod::pod_like<T> &&
    streamable<T> &&
    !std::is_fundamental_v<T> &&
    !std::is_enum_v<T> &&
    !std::is_pointer_v<T>;

    /// @brief Writes the elements of a POD array to the output stream.
    template<streamable T, std::size_t N>
    requires(!std::is_same_v<T, char> && // forbid printing char arrays
             requires(std::ostream &os, T v) {
                 { os << v }; // T should be printable
             })
    inline std::ostream &operator<<(std::ostream &os, const jh::pod::array<T, N> &arr) {
        os << "[";
        for (std::size_t i = 0; i < N; ++i) {
            if (i != 0)
                os << ", ";
            os << arr[i];
        }
        os << "]";
        return os;
    }

    template<std::size_t N>
    /// @brief Writes a POD character array as an escaped JSON string.
    inline std::ostream &operator<<(std::ostream &os, const jh::pod::array<char, N> &str) {
        os << '"';  // start escaped JSON string
        for (std::size_t i = 0; i < N && str[i] != '\0'; ++i) {
            char c = str[i];
            switch (c) {
                case '\"':
                    os << "\\\"";
                    break;
                case '\\':
                    os << "\\\\";
                    break;
                case '\b':
                    os << "\\b";
                    break;
                case '\f':
                    os << "\\f";
                    break;
                case '\n':
                    os << "\\n";
                    break;
                case '\r':
                    os << "\\r";
                    break;
                case '\t':
                    os << "\\t";
                    break;
                default:
                    if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) > 0x7E) {
                        os << "\\u"
                           << std::hex << std::uppercase
                           << std::setw(4) << std::setfill('0')
                           << static_cast<int>(static_cast<unsigned char>(c))
                           << std::dec << std::nouppercase;
                    } else {
                        os << c;
                    }
            }
        }
        os << '"';  // end escaped JSON string
        return os;
    }

    /// @brief Writes a mutable monostate value to the output stream.
    inline std::ostream &operator<<(std::ostream &os, jh::typed::monostate &) {
        os << "null";
        return os;
    }

    template<streamable T1, streamable T2>
    /// @brief Writes both elements of a POD pair to the output stream.
    inline std::ostream &operator<<(std::ostream &os, const jh::pod::pair<T1, T2> &t) {
        os << "{" << t.first << ", " << t.second << "}";
        return os;
    }

    template<streamable T>
    /// @brief Writes the present value or empty state of a POD optional to the output stream.
    inline std::ostream &operator<<(std::ostream &os, const jh::pod::optional<T> &opt) {
        if (opt.has()) {
            os << opt.ref();
        } else {
            os << "nullopt";
        }
        return os;
    }

    template<std::uint16_t N>
    /// @brief Writes the bits of a flag set to the output stream.
    inline std::ostream &operator<<(std::ostream &os, const jh::pod::bitflags<N> &flags) {
        auto bytes = jh::pod::to_bytes(flags);
        std::ios_base::fmtflags fmt = os.flags();

        if ((fmt & std::ios_base::basefield) == std::ios_base::hex) {
            // hex mode
            os << "0x'";
            for (int i = bytes.size() - 1; i >= 0; --i) {
                os << std::hex << std::setw(2) << std::setfill('0')
                   << static_cast<int>(bytes[i]);
            }
        } else {
            // binary mode
            os << "0b'";
            for (int i = bytes.size() - 1; i >= 0; --i) {
                for (int b = 7; b >= 0; --b)
                    os << ((bytes[i] >> b) & 1);
            }
        }
        os << "'";

        return os;
    }

    /// @brief Writes the bytes of a byte view in Base64 form.
    inline std::ostream &operator<<(std::ostream &os, const jh::pod::bytes_view bv) {
        // empty view should print as base64''
        os << "base64'";
        if (bv.len != 0) {
            const auto result = bv.fetch<std::uint8_t>(0);
            if (result) {
                const auto *data = result.value();
                const auto &table = jh::detail::base64_common::encode_table;
                std::size_t i = 0;
                while (bv.len - i >= 3) {
                    const std::uint32_t triple =
                        (static_cast<std::uint32_t>(data[i]) << 16) |
                        (static_cast<std::uint32_t>(data[i + 1]) << 8) |
                        static_cast<std::uint32_t>(data[i + 2]);
                    os.put(table[(triple >> 18) & 0x3F]);
                    os.put(table[(triple >> 12) & 0x3F]);
                    os.put(table[(triple >> 6) & 0x3F]);
                    os.put(table[triple & 0x3F]);
                    i += 3;
                }
                if (i < bv.len) {
                    const auto remaining = bv.len - i;
                    std::uint32_t triple = static_cast<std::uint32_t>(data[i]) << 16;
                    if (remaining == 2)
                        triple |= static_cast<std::uint32_t>(data[i + 1]) << 8;

                    os.put(table[(triple >> 18) & 0x3F]);
                    os.put(table[(triple >> 12) & 0x3F]);
                    if (remaining == 2) {
                        os.put(table[(triple >> 6) & 0x3F]);
                        os.put('=');
                    } else {
                        os.put('=');
                        os.put('=');
                    }
                }
            } else {
                os << "<invalid-view>";
            }
        }
        os << "'";
        return os;
    }

    template<streamable T>
    /// @brief Writes the elements of a span to the output stream.
    inline std::ostream &operator<<(std::ostream &os, const span<T> &sp) {
        os << "span<" << macro::type_name<T>() << ">[";
        for (std::size_t i = 0; i < sp.size(); ++i) {
            if (i != 0) os << ", ";
            os << sp[i];
        }
        os << "]";
        return os;
    }

    /// @brief Writes the characters of a string view to the output stream.
    inline std::ostream &operator<<(std::ostream &os, const string_view &sv) {
        os << "string_view\"";
        const auto buffer = std::string_view(sv);
        os << buffer;
        os << "\"";
        return os;
    }

    template<streamable_pod Pod>
    /// @brief Converts a supported POD value to its string representation.
    std::string to_string(const Pod &p) {
        std::ostringstream oss;
        oss << p;
        return oss.str();
    }

    namespace detail {
        template<typename Tuple, std::size_t... Is>
        inline void print_tuple_elements(std::ostream &os, const Tuple &t, std::index_sequence<Is...>) {
            ((os << (Is == 0 ? "" : ", ") << jh::pod::get<Is>(t)), ...);
        }
    } // namespace detail

    template<streamable... Ts>
    /// @brief Writes the elements of a POD tuple to the output stream.
    inline std::ostream &operator<<(std::ostream &os, const jh::pod::tuple<Ts...> &t) {
        constexpr std::size_t N = sizeof...(Ts);
        os << "(";
        if constexpr (N == 0) {
            // ()
        } else if constexpr (N == 1) {
            os << jh::pod::get<0>(t) << ",";
        } else {
            detail::print_tuple_elements(os, t, std::index_sequence_for<Ts...>{});
        }
        os << ")";
        return os;
    }
} // namespace jh::pod

namespace jh::typed {
    /// @brief Writes a const monostate value to the output stream.
    inline std::ostream &operator<<(std::ostream &os, const jh::typed::monostate &) {
        os << "null";
        return os;
    }
} // namespace jh::typed
