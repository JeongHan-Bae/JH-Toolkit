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
 * @file bytes_view.h
 * @brief Byte-range view with reinterpreting and value-cloning utilities.
 *
 * This header defines <code>jh::pod::bytes_view</code> &mdash; a low-level, read-only,
 * non-owning abstraction over raw memory regions. Pointer and reference
 * reinterpretation retain caller-side lifetime and alignment requirements;
 * cloning copies a complete byte range into a new POD-compatible value.
 *
 * <h3>Design Goals:</h3>
 * <ul>
 *   <li>Fully POD (<code>const std::byte*</code> + <code>std::size_t</code>)</li>
 *   <li>No ownership, no destructor, no STL containers</li>
 *   <li>Support for reinterpretation (<code>at</code>, <code>fetch</code>)</li>
 *   <li>Stack-safe and heap-safe cloning (<code>clone</code>)</li>
 *   <li>Works seamlessly with <code>pod_like</code> and <code>trivial_bytes</code> types</li>
 * </ul>
 *
 * @note This type assumes the data lifetime is externally guaranteed.
 *       It is ideal for parsing binary payloads, memory-mapped blobs,
 *       protocol headers, or arena-based serialization systems.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <memory>
#include <new>     // NOLINT for std::launder
#include <cstring> // for memcmp, memcpy

#include "jh/pods/pod_like.h"
#include "jh/pods/span.h"
#include "jh/metax/expected.h"
#include "jh/metax/hash.h"

namespace jh::pod {

    /**
     * @brief Concept for trivially layout-compatible types (POD-compatible memory view).
     *
     * <h4>Requirements:</h4>
     * <ul>
     *   <li>Standard layout (predictable field order and layout)</li>
     *   <li>Trivially constructible</li>
     * </ul>
     *
     * These traits constrain the target type. Pointer-returning operations
     * still require a live, properly aligned object of that type at the address.
     */
    template<typename T>
    concept trivial_bytes = std::is_standard_layout_v<std::remove_cv_t<T>> &&
                            std::is_trivially_constructible_v<std::remove_cv_t<T>>;

    /**
     * @brief A read-only view over a block of raw bytes.
     *
     * This struct holds a pointer + length representing a memory region.
     * It supports reinterpretation as POD types, checked range extraction,
     * and object-level clone utilities.
     *
     * <h4>Clone Safety Model</h4>
     * The <code>clone&lt;T&gt;()</code> method is only available for <code>pod_like</code> types.
     * This checks:
     * <ul>
     *   <li>The destination type is trivially copyable and constructible.</li>
     *   <li>The destination has no non-trivial destructor.</li>
     * </ul>
     * The caller must ensure the source bytes form a valid representation of
     * the requested destination type. The concept does not inspect pointer
     * values or application-level invariants.
     *
     * <h4>Formal constraints</h4>
     * In essence, this maps to:
     * <ul>
     *   <li><code>std::is_standard_layout_v&lt;T&gt;</code></li>
     *   <li><code>std::is_trivially_constructible_v&lt;T&gt;</code></li>
     *   <li><code>std::is_trivially_copyable_v&lt;T&gt;</code></li>
     *   <li><code>std::is_trivially_destructible_v&lt;T&gt;</code></li>
     * </ul>
     *
     * Which is exactly what <code>jh::pod::pod_like&lt;T&gt;</code> ensures.
     *
     * @note The functions <code>from</code>, <code>at</code>, <code>fetch</code>, and <code>clone</code>
     *       are declared <code>constexpr</code> primarily to enable aggressive compiler optimizations.
     *       However, because they internally use <code>reinterpret_cast</code>, they cannot be
     *       evaluated in <code>consteval</code> contexts. If you need to copy POD objects or construct
     *       one POD from another at compile time, write the copy or constructor manually instead of
     *       relying on these helpers.
     */
    struct bytes_view final {
        /** @brief Failure reasons for checked byte-view operations. */
        enum class error_code : std::uint8_t {
            out_of_bounds,
            size_mismatch,
            null_data
        };

        const std::byte *data;  ///< Pointer to the start of the byte range
        std::size_t len;      ///< Number of bytes in the view

        using value_type = std::byte;                                ///< Value type alias.
        using size_type = std::size_t;                             ///< Native object-size type.
        using difference_type = std::ptrdiff_t;                      ///< Difference type alias.
        using reference = value_type &;                              ///< Reference type.
        using const_reference [[maybe_unused]] = const value_type &;                  ///< Const reference type.
        using pointer = value_type *;                                ///< Pointer type.
        using const_pointer [[maybe_unused]] = const value_type *;                    ///< Const pointer type.

        /**
         * @brief Construct a <code>bytes_view</code> from a non-container trivially laid-out object.
         *
         * This function provides a safer alternative to manual <code>reinterpret_cast</code>
         * when creating a view over raw memory. It guarantees that only objects satisfying
         * <code>trivial_bytes</code> (standard layout, trivially constructible) are accepted,
         * preventing misuse with non-POD types.
         *
         * Linear containers use their detected data and size accessors instead.
         * @tparam T Must satisfy <code>trivial_bytes</code> without modeling <code>linear_container</code>.
         * @param obj Source object (not copied).
         * @return A <code>bytes_view</code> representing the raw bytes of <code>obj</code>.
         */
        template<trivial_bytes T>
        requires (!detail::linear_container<T>)
        static constexpr bytes_view from(const T &obj) noexcept {
            return {
                    reinterpret_cast<const std::byte *>(std::addressof(obj)),
                    sizeof(T)
            };
        }

        /**
         * @brief Construct a <code>bytes_view</code> from a contiguous array of objects.
         *
         * Like the single-object overload, this provides a safer alternative to manual
         * <code>reinterpret_cast</code> by requiring <code>trivial_bytes</code> elements.
         * It enables treating a typed array or buffer (e.g., from a C-style array,
         * span, or mmap'd structure) as a flat byte view.
         *
         * @tparam T Must satisfy <code>trivial_bytes</code>.
         * @param arr Pointer to the first element (may be <code>nullptr</code> if <code>size == 0</code>).
         * @param size Number of elements (of type <code>T</code>, not bytes).
         * @return A <code>bytes_view</code> covering <code>sizeof(T) * size</code> bytes starting at <code>arr</code>.
         *
         * @note The caller must ensure that <code>arr</code> points to a valid contiguous block
         *       of at least <code>size</code> elements.
         */
        template<trivial_bytes T>
        static constexpr bytes_view from(const T *arr, const std::size_t size) noexcept {
            return {
                    reinterpret_cast<const std::byte *>(arr),
                    sizeof(T) * size
            };
        }

        /**
         * @brief View a linear container's elements using its detected data and size accessors.
         *
         * The accessors follow <code>linear_status</code>: ADL helpers first,
         * then data/length fields, then member functions. This overload is
         * preferred even when the container itself also satisfies
         * <code>trivial_bytes</code>.
         * @tparam C Container classified by <code>linear_container</code>.
         * @param values Container whose element storage remains alive while the view is used.
         * @return A view of the contiguous element bytes, excluding unused capacity.
         */
        template<typename C>
        requires detail::linear_container<C>
        static constexpr bytes_view from(const C &values) noexcept(detail::linear_access_nothrow<C>()) {
            constexpr auto status = detail::linear_status<C>;
            using ref_type = typename decltype(detail::ref_type_helper<status, const C>::get())::type;
            using element_type = std::remove_cv_t<std::remove_pointer_t<std::decay_t<ref_type>>>;
            static_assert(trivial_bytes<element_type>);

            const element_type *ptr;
            if constexpr (status.first == detail::data_status::adl)
                ptr = get_data(values);
            else if constexpr (status.first == detail::data_status::field)
                ptr = values.data;
            else
                ptr = values.data();

            std::size_t count{};
            if constexpr (status.second == detail::len_status::adl)
                count = get_size(values);
            else if constexpr (status.second == detail::len_status::field)
                count = values.len;
            else
                count = values.size();

            return from(ptr, count);
        }

        /**
         * @brief Returns the number of bytes in the view.
         *
         * This is equivalent to the <code>len</code> field and reflects the total size
         * (in bytes) of the memory region being viewed. The return type is
         * <code>std::size_t</code>, matching the target's addressable size.
         *
         * @return The length of the view in bytes.
         */
        [[nodiscard]] constexpr size_type size() const noexcept { return len; }

        /**
         * @brief Reinterpret a subregion of the view as a reference to <code>T</code>.
         *
         * This function returns a reference by reinterpreting the selected address.
         * The address must contain a live, properly aligned <code>T</code> object
         * or subobject. <code>std::launder</code> does not establish its lifetime
         * or adjust alignment. The operation is marked
         * <code>noexcept</code> and is guaranteed not to throw.
         *
         * @tparam T Must satisfy <code>trivial_bytes</code>.
         * @param offset Offset in bytes into the view (default 0).
         * @return Reference to the reinterpreted value at the specified offset.
         *
         * @note The caller must ensure <code>offset + sizeof(T) &lt;= size()</code>
         *       and keep the backing storage alive and unchanged during access.
         *       No bounds checking is performed.
         */
        template<trivial_bytes T>
        constexpr const T &at(const std::size_t offset = 0) const noexcept {
            return *std::launder(reinterpret_cast<const T *>(data + offset));
        }

        /**
         * @brief Bounds-check and return a pointer to <code>T</code> in the view.
         *
         * This is the bounds-checked counterpart to <code>at</code>. It reinterprets
         * a subregion of the view as <code>T</code> if the memory range
         * <code>[offset, offset + sizeof(T))</code> is fully contained within the view.
         * If the range would exceed <code>size()</code>, or the view has no backing
         * data, the result carries an <code>error_code</code>.
         *
         * The range and null pointer checks do not verify alignment or object
         * lifetime. The address must contain a live, properly aligned
         * <code>T</code> object or subobject. <code>std::launder</code> cannot
         * create that object or adjust the address. The operation is
         * <code>noexcept</code>.
         *
         * @tparam T Must satisfy <code>trivial_bytes</code>.
         * @param offset Offset in bytes into the view (default 0).
         * @return Expected pointer on success; otherwise <code>out_of_bounds</code> or
         *         <code>null_data</code>.
         */
        template<trivial_bytes T>
        constexpr jh::meta::expected<const T *, error_code>
        fetch(const std::size_t offset = 0) const noexcept {
            if (offset > len || sizeof(T) > len - offset)
                return jh::meta::unexpected(error_code::out_of_bounds);
            if (!data)
                return jh::meta::unexpected(error_code::null_data);
            return std::launder(reinterpret_cast<const T *>(data + offset));
        }

        /**
         * @brief Copy the entire view contents into a new value of type <code>T</code>.
         *
         * This value operation reads the entire view from its first byte and requires that:
         * <ul>
         *   <li><code>len == sizeof(T)</code> &mdash; the view must exactly match the size of <code>T</code>.</li>
         *   <li><code>T</code> must satisfy <code>pod_like</code> (standard layout, trivially constructible,
         *       trivially copyable, trivially destructible).</li>
         * </ul>
         *
         * If the size check fails, or the view has no backing data, the returned
         * <code>expected</code> contains the matching error code. Otherwise, bytes
         * are copied into a newly created <code>T</code>. A different source type
         * is allowed when its bytes form a valid representation of <code>T</code>.
         * Size equality alone cannot establish that semantic validity.
         *
         * @tparam T Must satisfy <code>cv_free_pod_like</code>.
         *           Using <code>const</code> or <code>volatile</code> qualified types is disallowed,
         *           as this function constructs a writable value of type <code>T</code>.
         * @return <code>expected&lt;T, bytes_view::error_code&gt;</code>.
         */
        template<cv_free_pod_like T>
        [[nodiscard]] constexpr jh::meta::expected<T, error_code> clone() const noexcept {
            if (len != sizeof(T))
                return jh::meta::unexpected(error_code::size_mismatch);
            if (!data)
                return jh::meta::unexpected(error_code::null_data);
            T value{};
            std::memcpy(&value, data, sizeof(T));
            return value;
        }

        /**
         * @brief Compute a deterministic hash of the view contents.
         *
         * This function computes a stable, non-cryptographic hash value from the raw
         * bytes in the view. The result depends only on the byte sequence and its length,
         * not on any type-level semantics. It is suitable for version checking,
         * cache keys, or equality grouping.
         *
         * @param hash_method Hash algorithm to use (default: <code>fnv1a64</code>).
         * @return Expected hash on success, or <code>null_data</code> for a null pointer
         *         paired with a non-zero length.
         *
         * @note This hash is not cryptographically secure and must not be used for security-sensitive purposes.
         * @note Check the result before reading its <code>value</code> member.
         * @note Although declared <code>constexpr</code>, this function cannot be used in <code>consteval</code>
         *       contexts due to its reliance on pointer reinterpretation. It is intended for runtime use.
         */
        [[nodiscard]] constexpr jh::meta::expected<std::size_t, error_code>
        hash(jh::meta::c_hash hash_method = jh::meta::c_hash::fnv1a64) const noexcept {
            if (!data && len != 0) return jh::meta::unexpected(error_code::null_data);
            return jh::meta::hash(
                    hash_method,
                    reinterpret_cast<const char *>(data),
                    len
            );
        }

        /**
         * @brief Compare two views for byte-wise equality.
         *
         * As a view type, equality is defined strictly in terms of the underlying
         * byte sequence (deep comparison), not pointer identity or struct field comparison.
         *
         * @param rhs The other <code>bytes_view</code> to compare with.
         * @return <code>true</code> if both views have the same length and identical byte contents,
         *         <code>false</code> otherwise.
         */
        constexpr bool operator==(const bytes_view &rhs) const noexcept {
            if (len != rhs.len) return false;
            if (len == 0) return true;
            if (!data || !rhs.data) return false;
            if (std::is_constant_evaluated()) {
                for (std::size_t i = 0; i < len; ++i)
                    if (data[i] != rhs.data[i]) return false;
                return true;
            }
            return std::memcmp(data, rhs.data, len) == 0;
        }
    };
} // namespace jh::pod
