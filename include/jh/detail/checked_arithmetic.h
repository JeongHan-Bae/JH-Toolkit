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
 * @file checked_arithmetic.h
 * @brief Compile-time friendly predicates for checked arithmetic.
 * @author JeongHan-Bae <a href="mailto:mastropseudo&#64;gmail.com">&lt;mastropseudo\@gmail.com&gt;</a>
 */

#pragma once

#include <concepts>
#include <utility>

namespace jh::detail {
    template<typename T>
    concept addition_bound_value = requires(T a, T b, T type_max, T target) {
        { b >= T{0}} -> std::convertible_to<bool>;
        { b > type_max } -> std::convertible_to<bool>;
        { type_max - b } -> std::convertible_to<T>;
        { a > type_max - b } -> std::convertible_to<bool>;
        { a <= type_max - b } -> std::convertible_to<bool>;
        { a + b } -> std::convertible_to<T>;
        { a + b < target } -> std::convertible_to<bool>;
        { a + b <= target } -> std::convertible_to<bool>;
    };

    template<typename T>
    concept multiplication_bound_value = requires(T a, T b, T type_max, T target) {
        { a >= T{0}} -> std::convertible_to<bool>;
        { b >= T{0}} -> std::convertible_to<bool>;
        { b > type_max } -> std::convertible_to<bool>;
        { b > T{0}} -> std::convertible_to<bool>;
        { type_max / b } -> std::convertible_to<T>;
        { a > type_max / b } -> std::convertible_to<bool>;
        { a * b } -> std::convertible_to<T>;
        { a * b < target } -> std::convertible_to<bool>;
        { a * b <= target } -> std::convertible_to<bool>;
    };

    template<addition_bound_value T>
    [[nodiscard]] constexpr bool addition_representable(T a, T b, T type_max)
    noexcept(noexcept(std::declval<T>() >= T{0}) &&
             noexcept(std::declval<T>() > std::declval<T>()) &&
             noexcept(std::declval<T>() - std::declval<T>()) &&
             noexcept(std::declval<T>() > std::declval<T>() - std::declval<T>()) &&
             noexcept(std::declval<T>() <= std::declval<T>() - std::declval<T>())) {
        if (!(b >= T{0}) || b > type_max) return false;
        return a <= type_max - b;
    }

    template<multiplication_bound_value T>
    [[nodiscard]] constexpr bool multiplication_representable(T a, T b, T type_max)
    noexcept(noexcept(std::declval<T>() >= T{0}) &&
             noexcept(std::declval<T>() > std::declval<T>()) &&
             noexcept(std::declval<T>() / std::declval<T>()) &&
             noexcept(std::declval<T>() > std::declval<T>() / std::declval<T>()) &&
             noexcept(std::declval<T>() <= std::declval<T>() / std::declval<T>())) {
        if (!(a >= T{0}) || !(b >= T{0}) || b > type_max) return false;
        return !(b > T{0}) || a <= type_max / b;
    }

    /**
     * @brief Checks whether a nonnegative addition is representable and below a target.
     * @param a First addend.
     * @param b Nonnegative addend.
     * @param type_max Maximum representable value for the arithmetic type.
     * @param target Exclusive upper bound for the sum.
     * @return Whether <code>a + b</code> is representable and less than <code>target</code>.
     */
    template<addition_bound_value T>
    [[nodiscard]] constexpr bool addition_lt(T a, T b, T type_max, T target)
    noexcept(noexcept(addition_representable(a, b, type_max)) &&
             noexcept(std::declval<T>() + std::declval<T>() < std::declval<T>())) {
        return addition_representable(a, b, type_max) && a + b < target;
    }

    /**
     * @brief Checks whether a nonnegative addition is representable and at most a target.
     * @param a First addend.
     * @param b Nonnegative addend.
     * @param type_max Maximum representable value for the arithmetic type.
     * @param target Inclusive upper bound for the sum.
     * @return Whether <code>a + b</code> is representable and no greater than <code>target</code>.
     */
    template<addition_bound_value T>
    [[nodiscard]] constexpr bool addition_le(T a, T b, T type_max, T target)
    noexcept(noexcept(addition_representable(a, b, type_max)) &&
             noexcept(std::declval<T>() + std::declval<T>() <= std::declval<T>())) {
        return addition_representable(a, b, type_max) && a + b <= target;
    }

    /**
     * @brief Checks whether a nonnegative multiplication is representable and below a target.
     * @param a First factor.
     * @param b Nonnegative factor.
     * @param type_max Maximum representable value for the arithmetic type.
     * @param target Exclusive upper bound for the product.
     * @return Whether <code>a * b</code> is representable and less than <code>target</code>.
     */
    template<multiplication_bound_value T>
    [[nodiscard]] constexpr bool multiplication_lt(T a, T b, T type_max, T target)
    noexcept(noexcept(multiplication_representable(a, b, type_max)) &&
             noexcept(std::declval<T>() * std::declval<T>() < std::declval<T>())) {
        return multiplication_representable(a, b, type_max) && a * b < target;
    }

    /**
     * @brief Checks whether a nonnegative multiplication is representable and at most a target.
     * @param a First factor.
     * @param b Nonnegative factor.
     * @param type_max Maximum representable value for the arithmetic type.
     * @param target Inclusive upper bound for the product.
     * @return Whether <code>a * b</code> is representable and no greater than <code>target</code>.
     */
    template<multiplication_bound_value T>
    [[nodiscard]] constexpr bool multiplication_le(T a, T b, T type_max, T target)
    noexcept(noexcept(multiplication_representable(a, b, type_max)) &&
             noexcept(std::declval<T>() * std::declval<T>() <= std::declval<T>())) {
        return multiplication_representable(a, b, type_max) && a * b <= target;
    }
} // namespace jh::detail
