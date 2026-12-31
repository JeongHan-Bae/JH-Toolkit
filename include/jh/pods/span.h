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
 * @file span.h
 * @brief POD-safe minimal span for contiguous memory.
 *
 * <h3>Design Goals:</h3>
 * <ul>
 *   <li>Fully POD (<code>T* + std::size_t</code>)</li>
 *   <li>No dynamic allocation, no STL dependencies</li>
 *   <li>Iteration, slicing, and indexing support</li>
 *   <li>Suitable for arena allocators, mmap, and raw containers</li>
 * </ul>
 *
 * @note Unlike <code>std::span</code>, this type is limited to POD-compatible
 *       contiguous memory. It does not support iterator ranges, polymorphic
 *       containers, or allocator-aware semantics.
 * @note Lifetime of underlying memory must be managed externally.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <concepts>  // NOLINT for std::convertible_to<>
#include <type_traits>
#include <utility>

#include "jh/pods/pod_like.h"
#include "jh/pods/pair.h"
#include "jh/metax/expected.h"

namespace jh::pod {

    namespace detail {

        enum class data_status : uint8_t {
            none = 0,
            adl,
            field,
            method
        };

        enum class len_status : uint8_t {
            none = 0,
            adl,
            field,
            method
        };

        template<typename C>
        consteval data_status compute_data_status() noexcept {

            if constexpr (requires([[maybe_unused]] const C &c) {
                { get_data(c) } -> std::convertible_to<const void *>;
            }) {
                // --- ADL form ---
                using R = decltype(get_data(std::declval<const C &>()));
                if constexpr (std::is_pointer_v<std::decay_t<R>>)
                    return data_status::adl;
            } else if constexpr (requires([[maybe_unused]] const C &c) {
                // data exists as a member (not a function)
                requires (!std::is_member_function_pointer_v<decltype(&C::data)>);
                c.data;
            }) {
                // --- field form ---
                using R = decltype(std::declval<const C *>()->data);
                if constexpr (std::is_pointer_v<std::decay_t<R>>)
                    return data_status::field;
            } else if constexpr (requires([[maybe_unused]] const C &c) {
                { c.data() } -> std::convertible_to<const void *>;
            }) {
                // --- method form ---
                using R = decltype(std::declval<const C *>()->data());
                if constexpr (std::is_pointer_v<std::decay_t<R>>)
                    return data_status::method;
            }
            return data_status::none;
        }

        template<typename C>
        consteval len_status compute_len_status() noexcept {

            if constexpr (requires([[maybe_unused]] const C &c) {
                { get_size(c) } -> std::convertible_to<std::size_t>;
            }) {
                // ADL
                return len_status::adl;
            } else if constexpr (requires([[maybe_unused]] const C &c) {
                requires (!std::is_member_function_pointer_v<decltype(&C::len)>);
                { c.len } -> std::convertible_to<std::size_t>;
            }) {
                // field
                return len_status::field;
            } else if constexpr (requires([[maybe_unused]] const C &c) {
                { c.size() } -> std::convertible_to<std::size_t>;
            }) {
                // method
                return len_status::method;
            }
            return len_status::none;
        }

        template<typename C>
        consteval jh::pod::pair<data_status, len_status> compute_view_status() noexcept {
            return {compute_data_status<C>(), compute_len_status<C>()};
        }

        template<auto S, typename T>
        struct ref_type_helper final {
            static constexpr auto get() {
                if constexpr (S.first == data_status::field) {
                    using ptr_t = decltype(&T::data);
                    static_assert(!std::is_member_function_pointer_v<ptr_t>);
                    using field_t = decltype(std::declval<T *>()->data);
                    using field_no_ref_t = std::remove_reference_t<field_t>;

                    if constexpr (std::is_array_v<field_no_ref_t>) {
                        using elem_t = std::remove_extent_t<field_no_ref_t>;
                        return std::type_identity<elem_t *>{};
                    } else {
                        return std::type_identity<field_t>{};
                    }
                } else if constexpr (S.first == data_status::method) {
                    return std::type_identity<decltype(std::declval<T *>()->data())>{};
                } else {
                    return std::type_identity<decltype(get_data(*std::declval<T *>()))>{};
                }
            }
        };

        /**
         * @brief Precomputed linear-container classification result.
         *
         * This variable template evaluates the compile-time data/length access pattern
         * of a given container type <code>C</code> via <code>compute_view_status&lt;C&gt;()</code>,
         * and caches its pair of <code>data_status</code> / <code>len_status</code> for reuse.
         *
         * <p><b>ADL Priority:</b><br/>
         * Detection prioritizes <b>ADL (Argument-Dependent Lookup)</b> forms such as
         * <code>get_data()</code> or <code>get_size()</code> before checking direct fields
         * or member functions. This allows users to explicitly override default detection
         * when the internal representation is ambiguous or does not meet expectations.</p>
         *
         * <p><b>Exposure:</b><br/>
         * The result is exposed in <b>jh::concepts</b> as
         * <code>jh::concepts::linear_status&lt;C&gt;</code>, enabling higher-level modules
         * to query whether a type provides pointer-based and length-based accessors
         * without repeating introspection.</p>
         *
         * <p><b>Note:</b><br/>
         * The <b>precomputed</b> status is exposed instead of the function
         * <code>compute_view_status&lt;C&gt;()</code> to minimize compile-time overhead.
         * The constexpr evaluation runs once per type, and subsequent concept checks
         * reuse the cached value.</p>
         */
        template<typename C>
        constexpr jh::pod::pair<data_status, len_status> linear_status = compute_view_status<C>();

        /**
         * @brief Concept defining a <b>linear container</b>.
         *
         * A type satisfies this concept if its corresponding
         * <code>linear_status</code> indicates valid data and length access,
         * i.e. both <code>data_status</code> and <code>len_status</code> are non-<code>none</code>.
         *
         * <p><b>Exposure:</b><br/>
         * This concept is available through <b>jh::concepts</b>,
         * representing the canonical definition of a <b>linear container</b> in JH-Toolkit.</p>
         *
         * <p><b>Design Rationale:</b><br/>
         * The implementation resides in <code>jh/pods/</code> to keep the semantic core
         * lightweight and self-contained, avoiding complex mutual dependencies between
         * <code>jh/pods</code> (the base POD utilities) and higher-level <code>jh/concepts</code>.
         * <br/>This also allows <code>jh/pod</code> to remain a minimal independently
         * compilable module.</p>
         */
        template<typename C>
        concept linear_container = [] {
            constexpr auto status = linear_status<C>;
            return status.first != data_status::none && status.second != len_status::none;
        }();

        template<typename C, data_status Status>
        consteval bool data_access_nothrow() noexcept {
            if constexpr (Status == data_status::field) {
                return true;
            } else if constexpr (Status == data_status::method) {
                return noexcept(std::declval<C &>().data());
            } else {
                return noexcept(get_data(std::declval<C &>()));
            }
        }

        template<typename C, len_status Status>
        consteval bool size_access_nothrow() noexcept {
            if constexpr (Status == len_status::field) {
                return noexcept(std::declval<std::size_t &>() = std::declval<C &>().len);
            } else if constexpr (Status == len_status::method) {
                return noexcept(std::declval<std::size_t &>() = std::declval<C &>().size());
            } else {
                return noexcept(std::declval<std::size_t &>() = get_size(std::declval<C &>()));
            }
        }

        template<typename C>
        consteval bool linear_access_nothrow() noexcept {
            constexpr auto status = linear_status<C>;
            return data_access_nothrow<C, status.first>() &&
                   size_access_nothrow<C, status.second>();
        }
    } // namespace detail

    /**
     * @brief Non-owning typed view over a contiguous memory block.
     *
     * Behaves like a stripped-down <code>std::span</code>, but remains fully POD
     * (<code>T* + std::size_t</code>).
     *
     * <h4>Differences from std::span:</h4>
     * <ul>
     *   <li>No bounds-checked <code>.at()</code></li>
     *   <li>No dynamic extent; always runtime-sized</li>
     *   <li>No interop with iterator-only containers</li>
     * </ul>
     *
     * <h4>Usage Model:</h4>
     * <ul>
     *   <li>Provides indexing (<code>operator[]</code>)</li>
     *   <li>Range iteration via <code>begin()</code>/<code>end()</code></li>
     *   <li>Slicing via <code>sub()</code>, <code>first()</code>, <code>last()</code></li>
     * </ul>
     *
     * @tparam T Element type. Must satisfy <code>pod_like</code>.
     * @note A non-null <code>data</code> must designate at least <code>len</code>
     *       contiguous elements. Checked slicing cannot verify that backing extent;
     *       violating it has undefined behavior.
     */
    template<pod_like T>
    struct span final {
        /** @brief Failure reasons for checked span operations. */
        enum class error_code : std::uint8_t {
            out_of_bounds,
            null_data
        };

        T *data;           ///< @brief Pointer to the first element.
        std::size_t len;   ///< @brief Number of elements.

        using element_type = T;                                   ///< @brief Element type (alias of <code>T</code>).
        using value_type = std::remove_cv_t<T>;                   ///< @brief Value type without const/volatile.
        using size_type = std::size_t;                           ///< @brief Native object-size type.
        using difference_type = std::ptrdiff_t;                   ///< @brief Signed difference type.
        using reference = value_type &;                           ///< @brief Reference to element.
        using const_reference = const value_type &;               ///< @brief Const reference to element.
        using pointer = value_type *;                             ///< @brief Pointer to element.
        using const_pointer = const value_type *;                 ///< @brief Const pointer to element.

        /// @brief Access an element by index (no bounds check).
        constexpr const_reference operator[](std::size_t index) const noexcept {
            return data[index];
        }

        /// @brief Pointer to the first element.
        [[nodiscard]] constexpr const_pointer begin() const noexcept { return data; }

        /// @brief Pointer to one-past-the-end.
        [[nodiscard]] constexpr const_pointer end() const noexcept { return data ? data + len : nullptr; }

        /// @brief Number of elements in view.
        [[nodiscard]] constexpr size_type size() const noexcept { return len; }

        /// @brief Whether the view is empty.
        [[nodiscard]] constexpr bool empty() const noexcept { return len == 0; }

        /**
         * @brief Creates a sub-span from <code>offset</code>, with optional <code>count</code> elements.
         *
         * If <code>count == 0</code> (default), the view extends to end.
         * Returns <code>out_of_bounds</code> if the requested range does not fit.
         * Returns <code>null_data</code> if a non-empty span has no backing pointer.
         */
        [[nodiscard]] constexpr jh::meta::expected<span, error_code>
        sub(const std::size_t offset, const std::size_t count = 0) const noexcept {
            if (offset > len)
                return jh::meta::unexpected(error_code::out_of_bounds);
            if (!data && len != 0)
                return jh::meta::unexpected(error_code::null_data);
            const std::size_t remaining = len - offset;
            if (count != 0 && count > remaining)
                return jh::meta::unexpected(error_code::out_of_bounds);
            const std::size_t real_len = count == 0 ? remaining : count;
            return span{data ? data + offset : nullptr, real_len};
        }

        /// @brief Returns the first <code>count</code> elements or an error if count exceeds the size.
        [[nodiscard]] constexpr jh::meta::expected<span, error_code>
        first(const std::size_t count) const noexcept {
            if (count > len)
                return jh::meta::unexpected(error_code::out_of_bounds);
            if (!data && len != 0)
                return jh::meta::unexpected(error_code::null_data);
            if (!count) return span{nullptr, 0};
            return span{data, count};
        }

        /// @brief Returns the last <code>count</code> elements or an error if count exceeds the size.
        [[nodiscard]] constexpr jh::meta::expected<span, error_code>
        last(const std::size_t count) const noexcept {
            if (count > len)
                return jh::meta::unexpected(error_code::out_of_bounds);
            if (!data) {
                if (len != 0)
                    return jh::meta::unexpected(error_code::null_data);
                return span{nullptr, 0};
            }
            if (!count) return span{nullptr, 0};
            if (count == len) return *this;
            return span{data + (len - count), count};
        }

        /**
         * @brief Equality comparison between two spans.
         *
         * Two spans are considered equal if they reference the <b>same sequence object</b>
         * (i.e. identical pointer and identical length).
         * This does <b>not</b> compare the element values.
         *
         * @note Implemented with <code>= default</code>, which checks <code>data</code> and <code>len</code>.
         * If you need value-wise comparison, use algorithms such as
         * <code>std::equal(lhs.begin(), lhs.end(), rhs.begin())</code>.
         */
        constexpr bool operator==(const span &rhs) const = default;
    };

    /// @brief Create span from a raw array (<code>T[N]</code>).
    template<typename T, std::size_t N>
    [[nodiscard]] constexpr span<T> to_span(T (&arr)[N]) noexcept {
        return {arr, static_cast<std::size_t>(N)};
    }

    /// @brief Create span from a const raw array (<code>const T[N]</code>).
    template<typename T, std::size_t N>
    [[nodiscard]] constexpr span<const T> to_span(const T (&arr)[N]) noexcept {
        return {arr, static_cast<std::size_t>(N)};
    }

    /**
     * @brief Creates a POD-compatible <code>span</code> from a linear container.
     *
     * <p>
     * This function constructs a <code>span&lt;T&gt;</code> that references the
     * contiguous data region of a container <code>C</code>. The access method
     * (field, member function, or ADL helper) is determined at compile time
     * according to the precomputed <code>linear_status&lt;C&gt;</code>.
     * </p>
     *
     * <h4>Design Rationale</h4>
     * <p>
     * Accessor detection follows a fixed precedence:
     * <br/><b>ADL</b> (<code>get_data()</code>, <code>get_size()</code>)
     * &rightarrow; <b>field</b> (<code>data</code>, <code>len</code>)
     * &rightarrow; <b>member function</b> (<code>data()</code>, <code>size()</code>).
     * <br/>
     * This allows users to explicitly provide ADL overloads to override internal
     * members when the container layout is not standard or may be misleading.
     * </p>
     *
     * @note
     * <ul>
     *   <li><code>data</code> and <code>data()</code> are mutually exclusive &mdash; defining both is undefined behavior.</li>
     *   <li><code>len</code> and <code>size()</code> may coexist, but they are expected to report identical lengths.</li>
     *   <li>If your container exposes inconsistent or unexpected accessors,
     *       you can define <code>my_ns::get_size(my_ns::MyContainer)</code>
     *       or <code>get_data()</code> via ADL to override detection.</li>
     *   <li>If even ADL overrides cannot match your intended semantics,
     *       do not use this helper &mdash; manually construct <code>span{ptr, len}</code> instead.</li>
     *   <li>This is a syntactic convenience, not a semantic requirement.</li>
     * </ul>
     *
     * <h4>Return Value</h4>
     * <p>
     * Returns an <code>expected&lt;span&lt;Elem&gt;, span&lt;Elem&gt;::error_code&gt;</code>
     * referencing the same contiguous memory, or reports <code>null_data</code>
     * when the source advertises a non-zero size with a null pointer.
     * </p>
     */
    template<detail::linear_container C>
    [[nodiscard]] constexpr auto to_span(C &c) noexcept(detail::linear_access_nothrow<C>()) {
        constexpr auto status = jh::pod::detail::linear_status<C>;

        using Ref = typename decltype(detail::ref_type_helper<status, C>::get())::type;
        using RawElem = std::remove_pointer_t<std::remove_reference_t<Ref>>;

        using Elem = std::conditional_t<
                std::is_const_v<C>,
                const RawElem,
                RawElem>;

        Elem *ptr{};
        std::size_t len{};

        if constexpr (status.first == jh::pod::detail::data_status::field)
            ptr = c.data;
        else if constexpr (status.first == jh::pod::detail::data_status::method)
            ptr = c.data();
        else if constexpr (status.first == jh::pod::detail::data_status::adl)
            ptr = get_data(c);

        if constexpr (status.second == jh::pod::detail::len_status::field)
            len = c.len;
        else if constexpr (status.second == jh::pod::detail::len_status::method)
            len = c.size();
        else if constexpr (status.second == jh::pod::detail::len_status::adl)
            len = get_size(c);

        using result_type = span<Elem>;
        if (!ptr && len != 0)
            return jh::meta::expected<result_type, typename result_type::error_code>{
                jh::meta::unexpected(result_type::error_code::null_data)
            };
        return jh::meta::expected<result_type, typename result_type::error_code>{result_type{ptr, len}};
    }
} // namespace jh::pod
