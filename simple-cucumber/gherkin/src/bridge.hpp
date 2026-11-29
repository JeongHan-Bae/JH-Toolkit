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
 * @file bridge.hpp
 * @brief Private plain-data boundary for the upstream Gherkin implementation.
 * @author JeongHan-Bae <a href="mailto:mastropseudo&#64;gmail.com">&lt;mastropseudo\@gmail.com&gt;</a>
 */

#pragma once

#include <cstddef>
#include <cstdint>

#if defined(JH_GHERKIN_BRIDGE_BUILD)
#define JH_GHERKIN_BRIDGE_EXPORT __attribute__((visibility("default")))
#else
#define JH_GHERKIN_BRIDGE_EXPORT
#endif // branches: building or consuming the bridge

namespace jh::test::cucumber::bridge {
    /// @brief Identifies one parsed item delivered across the Gherkin boundary.
    enum class EventKind : std::uint8_t {
        feature, scenario, step, row, cell, diagnostic
    };

    /// @brief Borrows event text for the duration of its callback invocation.
    struct Event {
        EventKind kind;
        const char *text;
        std::size_t length;
        std::size_t line;
        std::size_t column;
        std::uint8_t step_kind;
    };

    /// @brief Receives one event and reports whether parsing should continue.
    using Callback = bool (*)(void *, const Event *);
} // namespace jh::test::cucumber::bridge

extern "C" {
    /**
     * @brief Parse a feature through the isolated upstream Gherkin library.
     * @param uri Source identifier.
     * @param uri_length Number of bytes in uri.
     * @param source Feature source text.
     * @param source_length Number of bytes in source.
     * @param callback Receives borrowed plain-data events.
     * @param context Opaque callback state.
     * @return Zero on success, one for syntax failure, two for missing Feature,
     *         three for unsupported DocString, or four when the callback stops.
     */
    JH_GHERKIN_BRIDGE_EXPORT int jh_gherkin_bridge_parse(
            const char *uri, std::size_t uri_length,
            const char *source, std::size_t source_length,
            jh::test::cucumber::bridge::Callback callback, void *context);
}
