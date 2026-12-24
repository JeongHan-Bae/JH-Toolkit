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
 * @file bits.h
 * @brief POD-compatible fixed-size bitflag storage (<code>jh::pod::bitflags&lt;N&gt;</code>).
 *
 * <h3>Design Goals</h3>
 * <ul>
 *   <li>POD-only: trivially copyable, standard layout, no constructors or destructors</li>
 *   <li>Compact: exactly <code>N/8</code> bytes of storage (or one native integer)</li>
 *   <li>Deterministic ABI: safe for <code>memcpy</code>, file mapping, and raw buffers</li>
 *   <li>Constexpr-friendly: most operations available at compile-time</li>
 *   <li>No runtime overhead: zero dynamic allocation, no virtual dispatch</li>
 * </ul>
 *
 * @note Unlike <code>std::bitset</code>, this type:
 * <ul>
 *   <li>Has a fixed ABI and is always POD</li>
 *   <li>Provides minimal, direct bitwise operations</li>
 *   <li>Is explicitly designed for low-level containers and serialization</li>
 * </ul>
 */

#pragma once

#include "jh/detail/checked_arithmetic.h"

#include <cstdint>
#include <cstddef>
#include <limits>
#include <type_traits>
#include "jh/pods/array.h"
#include "jh/macros/platform.h"

#if !(IS_CLANG || IS_GCC)
#include <bit>
#endif // guard: include <bit> for non-GCC and non-Clang compilers


namespace jh::pod {
    /// @brief Maximum allowed size of a POD bitflags structure: 4KB (4096 bytes).
    inline constexpr std::uint16_t max_pod_bitflags_bytes = 4 * 1024;

    /**
     * @brief Internal constraint for native unsigned integer types.
     *
     * This concept matches exactly the unsigned integer types that can
     * directly back a <code>bitflags&lt;N&gt;</code> specialization:
     * <code>uint8_t</code>, <code>uint16_t</code>, <code>uint32_t</code>,
     * and <code>uint64_t</code>.
     *
     * <p>
     * It exists solely to enable optimized implementations where the entire
     * bitset can be represented and manipulated as a single native integer,
     * allowing constant-time bitwise operations and efficient popcount.
     * </p>
     *
     * <p>
     * <b>Internal use only.</b> This concept is not part of the public API and
     * must not be relied upon by user code.
     * </p>
     */
    template<typename T>
    concept std_uint = std::is_same_v<T, std::uint8_t> ||
                       std::is_same_v<T, std::uint16_t> ||
                       std::is_same_v<T, std::uint32_t> ||
                       std::is_same_v<T, std::uint64_t>;

    // True if the bitflag length is backed by a native integer type.
    template<std::uint16_t N>
    constexpr bool is_native_bitflags = N == 8 || N == 16 || N == 32 || N == 64;

    /**
     * @brief Convert an unsigned integer into a little-endian byte array.
     *
     * @note Always <tt>little-endian</tt>, regardless of platform endianness.
     *
     * @tparam UInt Must be one of: <tt>uint8_t</tt>, <tt>uint16_t</tt>, <tt>uint32_t</tt>, <tt>uint64_t</tt>.
     * @param val The input value to encode.
     * @return <code>array&lt;uint8_t, sizeof(UInt)&gt;</code> encoded in little-endian order.
     */
    template<std_uint UInt>
    [[nodiscard]] constexpr auto uint_to_bytes(const UInt val) noexcept {
        // jh::pod::array is a pod_like type -> constexpr friendly
        // Inplace construction + RVO to eliminate for-loop cost
        if constexpr (std::is_same_v<UInt, std::uint8_t>) {
            return array<std::uint8_t, 1>{val};
        } else if constexpr (std::is_same_v<UInt, std::uint16_t>) {
            return array<std::uint8_t, 2>{
                    static_cast<std::uint8_t>(val),
                    static_cast<std::uint8_t>(val >> 8)
            };
        } else if constexpr (std::is_same_v<UInt, std::uint32_t>) {
            return array<std::uint8_t, 4>{
                    static_cast<std::uint8_t>(val),
                    static_cast<std::uint8_t>(val >> 8),
                    static_cast<std::uint8_t>(val >> 16),
                    static_cast<std::uint8_t>(val >> 24)
            };
        } else {
            return array<std::uint8_t, 8>{
                    static_cast<std::uint8_t>(val),
                    static_cast<std::uint8_t>(val >> 8),
                    static_cast<std::uint8_t>(val >> 16),
                    static_cast<std::uint8_t>(val >> 24),
                    static_cast<std::uint8_t>(val >> 32),
                    static_cast<std::uint8_t>(val >> 40),
                    static_cast<std::uint8_t>(val >> 48),
                    static_cast<std::uint8_t>(val >> 56)
            };
        }
    }

    /**
     * @brief Convert a little-endian byte array into an unsigned integer.
     *
     * @note Only valid for native sizes: 1, 2, 4, 8 bytes.
     *
     * @tparam N Byte count.
     * @param arr Input array.
     * @return Corresponding unsigned integer of size N * 8.
     */
    template<std::uint16_t N>
    requires(jh::detail::multiplication_le(
                     static_cast<std::size_t>(N), std::size_t{8},
                     std::numeric_limits<std::size_t>::max(),
                     static_cast<std::size_t>(std::numeric_limits<std::uint16_t>::max())) &&
             is_native_bitflags<N * 8>)
    [[nodiscard]] constexpr auto bytes_to_uint(const array<std::uint8_t, N> &arr) noexcept {
        if constexpr (N == 1) {
            return static_cast<std::uint8_t>(arr[0]);
        } else if constexpr (N == 2) {
            return static_cast<std::uint16_t>(
                    static_cast<std::uint16_t>(arr[0]) |
                    static_cast<std::uint16_t>(arr[1]) << 8
            );
        } else if constexpr (N == 4) {
            return static_cast<std::uint32_t>(arr[0]) |
                   static_cast<std::uint32_t>(arr[1]) << 8 |
                   static_cast<std::uint32_t>(arr[2]) << 16 |
                   static_cast<std::uint32_t>(arr[3]) << 24;
        } else {
            return static_cast<std::uint64_t>(arr[0]) |
                   static_cast<std::uint64_t>(arr[1]) << 8 |
                   static_cast<std::uint64_t>(arr[2]) << 16 |
                   static_cast<std::uint64_t>(arr[3]) << 24 |
                   static_cast<std::uint64_t>(arr[4]) << 32 |
                   static_cast<std::uint64_t>(arr[5]) << 40 |
                   static_cast<std::uint64_t>(arr[6]) << 48 |
                   static_cast<std::uint64_t>(arr[7]) << 56;
        }
    }

    namespace detail {
#if IS_CLANG || IS_GCC

        template<std_uint T>
        [[nodiscard]] constexpr std::uint16_t popcount(T value) noexcept {
            if constexpr (sizeof(T) <= sizeof(unsigned int)) {
                return static_cast<std::uint16_t>(__builtin_popcount(static_cast<unsigned int>(value)));
            } else if constexpr (sizeof(T) <= sizeof(unsigned long)) {
                return static_cast<std::uint16_t>(__builtin_popcountl(static_cast<unsigned long>(value)));
            } else {
                return static_cast<std::uint16_t>(__builtin_popcountll(static_cast<unsigned long long>(value)));
            }
        }
#else
        template<typename T>
        [[nodiscard]] constexpr std::uint16_t popcount(T value) noexcept {
            return static_cast<std::uint16_t>(std::popcount(value));
        }
#endif // branches: compiler builtins and portable bit operations
        /**
         * @brief Bitflags implementation using a native unsigned integer.
         *
         * @tparam T One of <tt>uint8_t</tt>, <tt>uint16_t</tt>, <tt>uint32_t</tt>, <tt>uint64_t</tt>.
         */
        template<std_uint T>
        struct bitflags_uint {
            T bits;

            /// @brief Returns the number of bits represented by this native storage.
            static constexpr std::size_t size() noexcept {
                if constexpr (std::is_same_v<T, std::uint8_t>) return 8;
                if constexpr (std::is_same_v<T, std::uint16_t>) return 16;
                if constexpr (std::is_same_v<T, std::uint32_t>) return 32;
                return 64;
            }

            constexpr void clear() noexcept { bits = 0; }

            constexpr void set(std::uint16_t i) noexcept { bits |= static_cast<T>(1) << i; }

            constexpr void clear(std::uint16_t i) noexcept { bits &= ~(static_cast<T>(1) << i); }

            constexpr void flip(std::uint16_t i) noexcept { bits ^= static_cast<T>(1) << i; }

            constexpr void set_all() noexcept { *this = max(); }

            constexpr void reset_all() noexcept { clear(); }

            [[nodiscard]] constexpr bool has(std::uint16_t i) const noexcept {
                return (bits & static_cast<T>(1) << i) != 0;
            }

            constexpr bitflags_uint operator|(const bitflags_uint &rhs) const noexcept {
                auto res = *this;
                res.bits |= rhs.bits;
                return res;
            }

            constexpr bitflags_uint &operator|=(const bitflags_uint &rhs) noexcept {
                bits |= rhs.bits;
                return *this;
            }

            constexpr bitflags_uint operator&(const bitflags_uint &rhs) const noexcept {
                auto res = *this;
                res.bits &= rhs.bits;
                return res;
            }

            constexpr bitflags_uint &operator&=(const bitflags_uint &rhs) noexcept {
                bits &= rhs.bits;
                return *this;
            }

            constexpr bitflags_uint operator^(const bitflags_uint &rhs) const noexcept {
                auto res = *this;
                res.bits ^= rhs.bits;
                return res;
            }

            constexpr bitflags_uint &operator^=(const bitflags_uint &rhs) noexcept {
                bits ^= rhs.bits;
                return *this;
            }

            constexpr bitflags_uint operator~() const noexcept {
                return static_cast<bitflags_uint>(~bits);
            }

            /// @brief Inverts all bits in-place.
            constexpr void flip_all() noexcept { bits = ~bits; }

            [[nodiscard]] constexpr std::uint16_t count() const noexcept {
                return popcount(bits);
            }

            [[nodiscard]] static constexpr bitflags_uint max() noexcept {
                return static_cast<bitflags_uint>(~T{});
            }

            constexpr bool operator==(const bitflags_uint &rhs) const noexcept = default;
        };

        template<std::uint16_t NUM_BYTES>
        requires(jh::detail::multiplication_le(
                static_cast<std::size_t>(NUM_BYTES), std::size_t{8},
                std::numeric_limits<std::size_t>::max(),
                std::numeric_limits<std::size_t>::max()))
        struct bitflags_bytes {
            std::uint8_t data[NUM_BYTES];

            /// @brief Returns the number of bits represented by this byte storage.
            static constexpr std::size_t size() noexcept {
                return static_cast<std::size_t>(NUM_BYTES) * std::size_t{8};
            }

            constexpr void clear() noexcept {
                *this = bitflags_bytes{}; // better than resetting with a for-loop
            }

            constexpr void set(const std::uint16_t bit) noexcept {
                data[bit / 8] |= static_cast<std::uint8_t>(1 << (bit % 8));
            }

            constexpr void clear(const std::uint16_t bit) noexcept {
                data[bit / 8] &= ~static_cast<std::uint8_t>(1 << (bit % 8));
            }

            constexpr void flip(const std::uint16_t bit) noexcept {
                data[bit / 8] ^= static_cast<std::uint8_t>(1 << (bit % 8));
            }

            [[nodiscard]] constexpr bool has(const std::uint16_t bit) const noexcept {
                return (data[bit / 8] & static_cast<std::uint8_t>(1 << (bit % 8))) != 0;
            }

            constexpr void set_all() noexcept { *this = max(); }

            constexpr void reset_all() noexcept { clear(); }

            constexpr bitflags_bytes operator|(const bitflags_bytes &rhs) const noexcept {
                bitflags_bytes out = *this;
                for (std::uint16_t i = 0; i < NUM_BYTES; ++i) out.data[i] |= rhs.data[i];
                return out;
            }

            constexpr bitflags_bytes &operator|=(const bitflags_bytes &rhs) noexcept {
                for (std::uint16_t i = 0; i < NUM_BYTES; ++i) data[i] |= rhs.data[i];
                return *this;
            }

            constexpr bitflags_bytes operator&(const bitflags_bytes &rhs) const noexcept {
                bitflags_bytes out = *this;
                for (std::uint16_t i = 0; i < NUM_BYTES; ++i) out.data[i] &= rhs.data[i];
                return out;
            }

            constexpr bitflags_bytes &operator&=(const bitflags_bytes &rhs) noexcept {
                for (std::uint16_t i = 0; i < NUM_BYTES; ++i) data[i] &= rhs.data[i];
                return *this;
            }

            constexpr bitflags_bytes operator^(const bitflags_bytes &rhs) const noexcept {
                bitflags_bytes out = *this;
                for (std::uint16_t i = 0; i < NUM_BYTES; ++i) out.data[i] ^= rhs.data[i];
                return out;
            }

            constexpr bitflags_bytes &operator^=(const bitflags_bytes &rhs) noexcept {
                for (std::uint16_t i = 0; i < NUM_BYTES; ++i) data[i] ^= rhs.data[i];
                return *this;
            }

            constexpr bitflags_bytes operator~() const noexcept {
                bitflags_bytes out;
                for (std::uint16_t i = 0; i < NUM_BYTES; ++i)
                    out.data[i] = static_cast<std::uint8_t>(~data[i]);
                return out;
            }

            /// @brief Inverts all bits in-place.
            constexpr void flip_all() noexcept {
                for (std::uint16_t i = 0; i < NUM_BYTES; ++i)
                    data[i] = static_cast<std::uint8_t>(~data[i]);
            }

            // Max Size in uint16_t, count <= Max Size
            [[nodiscard]] constexpr std::uint16_t count() const noexcept {
                std::uint16_t total = 0;
                for (std::uint16_t i = 0; i < NUM_BYTES; ++i)
                    total += popcount(data[i]);
                return total;
            }

            [[nodiscard]] static constexpr bitflags_bytes max() noexcept {
                bitflags_bytes out;
                /// should not write memset or will disrupt constexpr semantics (compiler will do memset itself)
                for (std::uint16_t i = 0; i < NUM_BYTES; ++i)
                    out.data[i] = 0xFF;
                return out;
            }

            constexpr bool operator==(const bitflags_bytes &rhs) const noexcept = default;
        };
    } // namespace detail

    /**
     * @brief POD-compatible fixed-size bitflags structure.
     *
     * @tparam N Number of bits. Must be divisible by 8 and &le; 32'768.
     *
     * <b>Storage strategy:</b>
     * <ul>
     *   <li>N = 8,16,32,64 &rarr; backed by a native unsigned integer</li>
     *   <li>Other valid multiples of 8 &rarr; backed by a fixed-size byte array (little-endian)</li>
     * </ul>
     *
     * <h4>Properties:</h4>
     * <ul>
     *   <li>All operations are constexpr-compatible and noexcept</li>
     *   <li><code>.set()</code>, <code>.clear()</code>, <code>.flip()</code>, <code>.has()</code> are unchecked</li>
     *   <li>Bitwise operators (<code>|</code>, <code>&amp;</code>, <code>^</code>, <code>~</code>) supported</li>
     *   <li><code>.count()</code> returns the number of bits set</li>
     *   <li><code>.set_all()</code> / <code>.reset_all()</code> / <code>.flip_all()</code> available</li>
     *   <li><code>.bits</code> member (native) or <code>.data</code> (byte-array)</li>
     * </ul>
     *
     * <h4>Design Constraints:</h4>
     * <ul>
     *   <li>Fully inline layout, no heap or dynamic allocation</li>
     *   <li>Cannot exceed 4KB total memory usage</li>
     *   <li>No virtual functions, no RTTI, trivially copyable</li>
     * </ul>
     *
     * @note This is a POD type. Suitable for:
     * <ul>
     *   <li>Memory-mapped files or sockets</li>
     *   <li><code>std::memcpy</code> or binary serialization</li>
     *   <li>constexpr and <code>static_assert</code> contexts</li>
     * </ul>
     *
     * @warning This structure is low-level. All operations assume caller correctness.
     */
    template<std::uint16_t N> requires (N > 0 && N % 8 == 0 && N <= 8 * max_pod_bitflags_bytes)
    struct bitflags final : detail::bitflags_bytes<N / 8> {
    }; ///< @brief Generic fallback specialization for non-native sizes (e.g. 24, 120 bits, etc).

    /// @brief Specialization for 8-bit bitflags.
    template<>
    struct bitflags<8> final : detail::bitflags_uint<std::uint8_t> {
    };

    /// @brief Specialization for 16-bit bitflags.
    template<>
    struct bitflags<16> final : detail::bitflags_uint<std::uint16_t> {
    };

    /// @brief Specialization for 32-bit bitflags.
    template<>
    struct bitflags<32> final : detail::bitflags_uint<std::uint32_t> {
    };

    /// @brief Specialization for 64-bit bitflags.
    template<>
    struct bitflags<64> final : detail::bitflags_uint<std::uint64_t> {
    };

    template<std::uint16_t N>
    requires (is_native_bitflags<N>)
    [[nodiscard]] constexpr bitflags<N>
    /// @brief Computes the bitwise union of two flag sets.
    operator|(const bitflags<N>& lhs, const bitflags<N>& rhs) noexcept {
        bitflags<N> out{};
        out.bits = lhs.bits | rhs.bits;
        return out;
    }

    template<std::uint16_t N>
    requires (is_native_bitflags<N>)
    [[nodiscard]] constexpr bitflags<N>
    /// @brief Computes the bitwise intersection of two flag sets.
    operator&(const bitflags<N>& lhs, const bitflags<N>& rhs) noexcept {
        bitflags<N> out{};
        out.bits = lhs.bits & rhs.bits;
        return out;
    }

    template<std::uint16_t N>
    requires (is_native_bitflags<N>)
    [[nodiscard]] constexpr bitflags<N>
    /// @brief Computes the bitwise exclusive-or of two flag sets.
    operator^(const bitflags<N>& lhs, const bitflags<N>& rhs) noexcept {
        bitflags<N> out{};
        out.bits = lhs.bits ^ rhs.bits;
        return out;
    }

    template<std::uint16_t N>
    requires (is_native_bitflags<N>)
    [[nodiscard]] constexpr bitflags<N>
    /// @brief Inverts every bit in a flag set.
    operator~(const bitflags<N>& v) noexcept {
        bitflags<N> out{};
        out.bits = ~v.bits;
        return out;
    }

    /**
     * @brief Serialize a <code>bitflags&lt;N&gt;</code> into a little-endian byte array (snapshot).
     * @note The output is always little-endian, regardless of host architecture.
     */
    template<std::uint16_t N>
    requires (N % 8 == 0)
    [[nodiscard]] constexpr array<std::uint8_t, N / 8> to_bytes(bitflags<N> f) noexcept {
        if constexpr (is_native_bitflags<N>) {
            return uint_to_bytes(f.bits);
        } else {
            array<std::uint8_t, N / 8> out{};
            for (std::uint16_t i = 0; i < N / 8; ++i)
                out[i] = f.data[i];
            return out;
        }
    }

    /**
     * @brief Deserialize a <code>bitflags&lt;N&gt;</code> from a byte array (snapshot).
     * @note Only the array's raw content is used. No semantic validation is performed.
     */
    template<std::uint16_t N>
    constexpr bitflags<N> from_bytes(array<std::uint8_t, N / 8> arr) noexcept {
        if constexpr (is_native_bitflags<N>) {
            return static_cast<bitflags<N>>(detail::bitflags_uint{.bits = bytes_to_uint<N / 8>(arr)});
        } else {
            bitflags<N> out{};
            for (std::uint16_t i = 0; i < N / 8; ++i)
                out.data[i] = arr[i];
            return out;
        }
    }
} // namespace jh::pod
