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
 * @file tuple.h
 * @brief Implementation of POD-compatible tuple, pair and array bindings.
 *
 * @details
 * <p>
 * This header defines <code>jh::pod::tuple&lt;Ts...&gt;</code> and its
 * interoperability with <code>std::tuple_size</code> and
 * <code>std::tuple_element</code>. It also provides <code>jh::pod::get</code>
 * overloads for <code>tuple</code>, <code>pair</code>, and
 * <code>array</code> so that they can participate in structured bindings
 * and tuple-like generic programming.
 * </p>
 * <p>
 * The implementation is based on recursive aggregate composition:
 * every element is stored inside a trivial wrapper
 * <code>tuple_field&lt;I, T&gt;</code>, and each layer of
 * <code>tuple_impl</code> provides one field and a sublayer for the rest.
 * This ensures that the resulting type remains a true POD while
 * supporting element-wise access.
 * </p>
 *
 * <h3>Design Philosophy & Principles</h3>
 * The <code>jh::pod::tuple</code> in version <b>1.3.4</b> and later is a
 * <b>true POD-based tuple</b>, replacing the transitional implementation used
 * between 1.3.0-1.3.3.
 *
 * <p>
 * It achieves <b>std::tuple-like behavior</b> &mdash; supporting <code>make_tuple</code>,
 * <code>get&lt;&gt;</code>, packing, and unpacking &mdash; through <b>composition instead of inheritance</b>.
 * Each element is recursively composed inside a <code>tuple_field&lt;I, T&gt;</code> wrapper,
 * ensuring complete triviality and standard layout.
 * </p>
 *
 * <p>
 * Because every layer is a deducible aggregate, the resulting <code>tuple</code>
 * is a <b>pure POD type</b>. Optimizers can often treat <code>get&lt;I&gt;(tuple)</code>
 * as a direct <b>offset-based access</b> into a contiguous memory block.
 * In effect, the memory layout of <code>jh::pod::tuple</code> is equivalent to
 * a manually defined POD struct with unnamed, ordered fields.
 * </p>
 *
 * <p>
 * Note that this version uses <b>ADL-based</b> access:
 * <code>get&lt;I&gt;(tuple)</code> rather than <code>tuple.get&lt;I&gt;()</code>.
 * </p>
 *
 * <h4>Value and Reference Unpacking</h4>
 *
 * <ul>
 *   <li><code>auto</code> structured bindings own a copy of the tuple and access
 *       its elements through references to that copy.</li>
 *   <li><code>auto&amp;</code> bindings reference mutable elements of the original tuple.</li>
 *   <li><code>const auto&amp;</code> bindings reference const elements of the original tuple.</li>
 * </ul>
 *
 * <p>
 * Indexed access follows the value category of the tuple, as with
 * <code>std::tuple</code>. After an element is used as the source of a move
 * assignment into another object, the tuple is valid but in an unspecified
 * state with respect to that moved-from element.
 * </p>
 *
 * <h4>Example</h4>
 *
 * @code
 * #include &lt;jh/pod&gt;
 * using namespace jh::pod;
 *
 * int main() {
 *     auto t = make_tuple(7, 3.14f);
 *     std::cout << t << std::endl;     // prints: (7, 3.14)
 * }
 * @endcode
 *
 *
 * <h4>Initialization</h4>
 * With explicit element types, direct aggregate initialization is stable on
 * GCC 15 and later and upstream LLVM Clang 20 and later; recent GCC 13
 * and 14 releases also accept it:
 * @code
 * jh::pod::tuple&lt;int, float&gt; t{7, 3.14f};
 * @endcode
 *
 * A deduction guide also supports direct initialization without explicit
 * element types:
 * @code
 * jh::pod::tuple t{7, 3.14f};
 * auto other = jh::pod::tuple{7, 3.14f};
 * @endcode
 * Older GCC 13 and 14 releases may reject these direct forms; use
 * <code>make_tuple</code> on those toolchains:
 * @code
 * auto t = jh::pod::make_tuple(7, 3.14f);
 * @endcode
 *
 * @note
 * The output operator (<code>operator&lt;&lt;</code>) for <code>tuple</code>,
 * <code>pair</code> and <code>array</code> is provided in
 * <code>&lt;jh/pods/stringify.h&gt;</code>. After including it, all
 * these POD containers can be directly printed using <code>std::ostream</code>.
 *
 * @see jh::pod::pair
 * @see jh::pod::array
 */

#pragma once

#include <tuple>
#include <utility>
#include <type_traits>
#include <iostream>
#include "jh/pods/pod_like.h"
#include "jh/pods/pair.h"
#include "jh/pods/array.h"

namespace jh::pod {
    namespace detail {
        template<std::size_t, typename T>
        struct tuple_field final {
            T value;
        };

        template<typename IndexSeq, jh::pod::cv_free_pod_like... Ts>
        struct tuple_impl;

        template<std::size_t I, typename T, std::size_t... Is, typename... Rest>
        struct tuple_impl<std::index_sequence<I, Is...>, T, Rest...> {
            tuple_field<I, T> field;
            tuple_impl<std::index_sequence<Is...>, Rest...> rest;
        };

        template<>
        struct tuple_impl<std::index_sequence<>> {
        };

        template<std::size_t I, typename IndexSeq, typename... Ts>
        constexpr decltype(auto) get(tuple_impl<IndexSeq, Ts...> &t) noexcept {
            if constexpr (I == 0)
                return (t.field.value);
            else
                return get<I - 1>(t.rest);
        }

        template<std::size_t I, typename IndexSeq, typename... Ts>
        constexpr decltype(auto) get(const tuple_impl<IndexSeq, Ts...> &t) noexcept {
            if constexpr (I == 0)
                return (t.field.value);
            else
                return get<I - 1>(t.rest);
        }

    } // namespace detail

    /**
     * @brief POD-compatible tuple type supporting structured bindings and tuple-like utilities.
     *
     * @details
     * The <code>jh::pod::tuple&lt;Ts...&gt;</code> template implements a recursive aggregate
     * where each element is stored in a <code>tuple_field&lt;I, T&gt;</code> layer.
     * This ensures full POD compliance while supporting element-wise access through
     * <code>jh::pod::get</code>, and interoperability with <code>std::tuple_size</code>
     * and <code>std::tuple_element</code>.
     *
     * <ul>
     *   <li>Fully trivial and standard layout &mdash; memcpy-safe</li>
     *   <li>Usable in structured bindings</li>
     *   <li>Compatible with <code>jh::pod::pair</code> and <code>jh::pod::array</code></li>
     * </ul>
     *
     * @tparam Ts Parameter pack of element types; each must satisfy
     *            <code>cv_free_pod_like</code>.
     *
     * @note <code>make_tuple</code> remains available on older GCC 13 and 14
     *       releases that reject direct aggregate initialization.
     *
     * @see jh::pod::make_tuple
     * @see jh::pod::get
     */
    template<jh::pod::cv_free_pod_like... Ts>
    struct tuple final : detail::tuple_impl<std::index_sequence_for<Ts...>, Ts...> {
    };

    /// @brief Deduces POD element types for direct aggregate initialization.
    template<jh::pod::cv_free_pod_like... Ts>
    tuple(Ts...) -> tuple<Ts...>;

    /// @brief Returns a mutable reference to the indexed element of a mutable POD tuple.
    template<std::size_t I, typename... Ts>
    constexpr decltype(auto) get(tuple<Ts...> &t) noexcept {
        return get<I>(static_cast<detail::tuple_impl<std::index_sequence_for<Ts...>, Ts...> &>(t));
    }

    /// @brief Returns a const reference to the indexed element of a const POD tuple.
    template<std::size_t I, typename... Ts>
    constexpr decltype(auto) get(const tuple<Ts...> &t) noexcept {
        return get<I>(static_cast<const detail::tuple_impl<std::index_sequence_for<Ts...>, Ts...> &>(t));
    }

    /**
     * @brief Returns an rvalue reference to the indexed element of a mutable POD tuple.
     * @note After a caller uses the element as the source of a move assignment
     *       into another object, the tuple is valid but in an unspecified state
     *       with respect to that element.
     */
    template<std::size_t I, typename... Ts>
    constexpr decltype(auto) get(tuple<Ts...> &&t) noexcept {
        return std::move(get<I>(t));
    }

    /**
     * @brief Returns a const rvalue reference to the indexed element of a const POD tuple.
     * @note A reference obtained from a temporary tuple expires with that tuple.
     */
    template<std::size_t I, typename... Ts>
    constexpr decltype(auto) get(const tuple<Ts...> &&t) noexcept {
        return std::move(get<I>(t));
    }

    /// @brief Returns the indexed element of a mutable POD pair.
    template<std::size_t I, typename T1, typename T2>
    requires (I < 2)
    constexpr decltype(auto) get(jh::pod::pair<T1, T2>& p) noexcept {
        if constexpr (I == 0) return (p.first);
        else return (p.second);
    }

    /// @brief Returns the indexed element of a const POD pair.
    template<std::size_t I, typename T1, typename T2>
    requires (I < 2)
    constexpr decltype(auto) get(const jh::pod::pair<T1, T2>& p) noexcept {
        if constexpr (I == 0) return (p.first);
        else return (p.second);
    }

    /// @brief Returns the indexed element of a mutable POD array.
    template<std::size_t I, typename T, std::size_t N>
    requires (I < N)
    constexpr decltype(auto) get(jh::pod::array<T, N>& a) noexcept {
        return (a.data[I]);
    }

    /// @brief Returns the indexed element of a const POD array.
    template<std::size_t I, typename T, std::size_t N>
    requires (I < N)
    constexpr decltype(auto) get(const jh::pod::array<T, N>& a) noexcept {
        return a.data[I];
    }

} // namespace jh::pod

namespace std {
    template<typename... Ts>
    struct tuple_size<jh::pod::tuple<Ts...>> : integral_constant<size_t, sizeof...(Ts)> {
    };

    template<size_t I, typename... Ts>
    requires (I < sizeof...(Ts))
    struct tuple_element<I, jh::pod::tuple<Ts...>> {
        using type [[maybe_unused]] = typename tuple_element<I, tuple<Ts...>>
        ::type;
    };

    template<typename T1, typename T2>
    struct tuple_size<jh::pod::pair<T1, T2>> : std::integral_constant<std::size_t, 2> {};

    /// @brief Provides the standard tuple element type for a POD pair.
    template<std::size_t I, typename T1, typename T2>
    requires (I < 2)
    struct tuple_element<I, jh::pod::pair<T1, T2>> {
        using type = std::conditional_t<I == 0, T1, T2>;
    };

    template<typename T, std::size_t N>
    struct tuple_size<jh::pod::array<T, N>> : std::integral_constant<std::size_t, N> {};

    /// @brief Provides the standard tuple element type for a POD array.
    template<std::size_t I, typename T, std::size_t N>
    requires (I < N)
    struct tuple_element<I, jh::pod::array<T, N>> {
        using type = T;
    };
} // namespace std

namespace jh::pod {

    /**
     * @brief Constructs a POD-compatible tuple from given arguments.
     *
     * @details
     * This is the general-purpose tuple construction interface aligned with
     * <code>std::make_tuple</code>, but restricted to POD-compatible types.
     * Each element is assigned by index, ensuring consistent aggregate
     * initialization semantics across compilers.
     *
     * <ul>
     *   <li>Deduces element types on toolchains that reject direct aggregate initialization</li>
     *   <li>Preserves POD guarantees of <code>jh::pod::tuple</code></li>
     *   <li>Automatically decays arguments to their underlying types</li>
     * </ul>
     *
     * @note
     * Arrays and string literals decay to pointers when passed by value.
     * To preserve the complete POD content and avoid type decay,
     * wrap them explicitly with <code>jh::pod::array&lt;T, N&gt;</code> or
     * <code>jh::pod::array&lt;char, N&gt;</code> when constructing tuples.
     *
     * @tparam Ts Variadic list of POD-compatible argument types.
     * @param args The values to store in the tuple.
     * @return A <code>jh::pod::tuple</code> containing the given values.
     *
     * @see jh::pod::tuple
     */
    template <typename... Ts>
    requires (jh::pod::cv_free_pod_like<std::decay_t<Ts>> && ...)
    constexpr auto make_tuple([[maybe_unused]] Ts&&... args) noexcept {
        using tuple_t = tuple<std::decay_t<Ts>...>;
        tuple_t t{};
        [&]<std::size_t... Is>(std::index_sequence<Is...>) {
            ((get<Is>(t) = std::forward<Ts>(args)), ...);
        }(std::index_sequence_for<Ts...>{});
        return t;
    }

    /// @brief Compares two POD tuples element by element for equality.
    template<typename... Ts>
    constexpr bool operator==(const tuple<Ts...>& lhs, const tuple<Ts...>& rhs) noexcept {
        bool result = true;
        [&]<std::size_t... Is>(std::index_sequence<Is...>) {
            ((result = result && (get<Is>(lhs) == get<Is>(rhs))), ...);
        }(std::index_sequence_for<Ts...>{});
        return result;
    }

    /// @brief Compares two POD tuples element by element for inequality.
    template<typename... Ts>
    constexpr bool operator!=(const tuple<Ts...>& lhs, const tuple<Ts...>& rhs) noexcept {
        return !(lhs == rhs);
    }
} // namespace jh::pod
