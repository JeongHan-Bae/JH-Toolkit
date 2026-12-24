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
 * @file platform.h
 * @author JeongHan-Bae <a href="mailto:mastropseudo&#64;gmail.com">&lt;mastropseudo\@gmail.com&gt;</a>
 * @brief Base platform checks and macros for all modules.
 *
 * <p>
 * Accepts target-native integer widths and excludes unsupported compilers (MSVC).
 * Provides compiler, architecture, OS, and endianness detection macros.
 * </p><p>
 * This header is implicitly included in most internal components to guard
 * against undefined behavior on unsupported platforms or toolchains.
 * </p><p>
 * <strong>Macros &gt; constexpr:</strong> better and leaner for compilation and branch optimization.</p>
 *
 * <h4>Macro Design Philosophy</h4>
 * <p>
 * This header defines a minimal and precise set of <code>IS_*</code> macros
 * to identify platform, compiler, architecture, and endianness traits.
 * </p>
 *
 * <ul>
 *   <li>Purely semantic (e.g., <code>IS_LINUX == 1</code> means target is Linux)</li>
 *   <li>Zero-side-effect (no redefinitions, no overrides)</li>
 *   <li>Safe for co-existence (as long as the same macro has the same meaning)</li>
 * </ul>
 *
 * @note
 * <p>
 * <strong>These macros are intentionally simple:</strong>
 * <ul>
 *   <li>No namespace pollution</li>
 *   <li>No extra logic or branching</li>
 *   <li>No dependency on other libraries</li>
 * </ul>
 * <br>
 * This avoids undefined behavior even when included alongside
 * other headers or libraries that define the same macros consistently.
 * <br>
 * <strong>Rule:</strong>
 * If another library defines the same <code>IS_XXX</code> macro
 * with the same meaning, it's harmless.
 * </p>
 */

#pragma once

// Macros are preferred over constexpr here for:
// - Zero runtime cost
// - Preprocessor-level branching (#if)
// - No symbol pollution
// - Better compile-time stripping and leaner binaries

// === Compiler Detection ===

#if defined(__clang__)
  #define IS_CLANG 1
#else
  #define IS_CLANG 0
#endif // branches: Clang compiler identification and fallback

#if defined(__GNUC__) && !defined(__clang__)
  #define IS_GCC 1
  #define JH_GCC_VERSION (__GNUC__ * 10000 + __GNUC_MINOR__ * 100 + __GNUC_PATCHLEVEL__)
#else
  #define IS_GCC 0
  #define JH_GCC_VERSION 0
#endif // branches: GCC compiler identification and fallback

#define JH_GCC_LE_13 (IS_GCC && JH_GCC_VERSION < 140000)

#if defined(_MSC_VER) && !defined(__clang__) && !defined(__GNUC__)
  #define IS_MSVC 1
#else
  #define IS_MSVC 0
#endif // branches: MSVC compiler identification and fallback

#if IS_MSVC
    #pragma message("\uD83D\uDEAB MSVC is not supported.")
    #pragma message("MSVC is currently unsupported due to poor and incomplete support for C++17/20.")
    #pragma message("This includes broken handling of concepts, inconsistent SFINAE behavior,")
    #pragma message("and unstable headers/linking across versions.")
    #pragma message("")
    #pragma message("\u27A1 Recommended alternatives:")
    #pragma message(" - GCC 15+ on POSIX, or MSYS2 UCRT64 GCC 15+ on Windows")
    #pragma message(" - upstream LLVM Clang 20+ on POSIX")
    #pragma message("")
    #pragma message("\u2757 If you're on Windows, try:")
    #pragma message(" - MSYS2 UCRT64 with GCC 15+: https://www.msys2.org/")
    #pragma message(" - WSL2 + Ubuntu with GCC 15+")
    #pragma message("")
    #error "MSVC is not supported. Please use GCC or Clang."
#endif // guard: reject unsupported MSVC compilation

// Memory sizes and indices use std::size_t and follow the target ABI width.
// Fixed-width serialized fields, bit storage, and shared counters declare their width explicitly.

// === Architecture Detection ===

// Posix Check
#if defined(__linux__) || defined(__unix__) || defined(__APPLE__)
#  define IS_POSIX 1
#else
#  define IS_POSIX 0
#endif // branches: POSIX platform detection and fallback

// Make the POSIX capability macros visible before checking timeout support.
#if IS_POSIX
#  include <unistd.h>
#endif // guard: POSIX headers are only available on POSIX targets

#if defined(_POSIX_TIMEOUTS) && (_POSIX_TIMEOUTS >= 200112L)
#  define HAS_POSIX_1B 1
#else
#  define HAS_POSIX_1B 0
#endif // branches: POSIX timeout support detection and fallback

#if defined(__x86_64__) || defined(_M_X64)
#define IS_AMD64 1
#else
#define IS_AMD64 0
#endif // branches: x64 architecture detection and fallback

#if defined(__i386__) || defined(_M_IX86)
#define IS_X86 1
#else
#define IS_X86 0
#endif // branches: x86 architecture detection and fallback

#if defined(__aarch64__) || defined(_M_ARM64)
#define IS_AARCH64 1
#else
#define IS_AARCH64 0
#endif // branches: ARM64 architecture detection and fallback

// x86 Mix
#define IS_X86_FAMILY (IS_X86 || IS_AMD64)

// Toolchain on Windows
#if defined(_WIN32) || defined(_WIN64)
#  define IS_WINDOWS 1

#  if defined(__MINGW32__) || defined(__MINGW64__)
#    define IS_MINGW 1
#  else
#    define IS_MINGW 0
#  endif // branches: MinGW runtime detection and fallback

#  if defined(__clang__)
#    define IS_CLANG_ON_WINDOWS 1
#  else
#    define IS_CLANG_ON_WINDOWS 0
#  endif // branches: Clang-on-Windows detection and fallback

#else
#  define IS_WINDOWS 0
#  define IS_MINGW 0
#  define IS_CLANG_ON_WINDOWS 0
#endif // branches: Windows platform and compiler selection

// **Notice**: IS_MINGW and IS_CLANG_ON_WINDOWS depends on IS_WINDOWS

#if defined(__linux__)
#define IS_LINUX 1
// NOTE:
// RISC-V targets commonly use the Linux toolchain prefix (e.g., riscv64-unknown-linux-gnu),
// so they are correctly identified as Linux platforms.
// No separate `IS_RISCV` is needed &mdash; the architecture should be inferred from ISA macros (e.g. __riscv).
// This header is for ***BASIC* platform check
#else
#define IS_LINUX 0
#endif // branches: Linux platform detection and fallback

#if defined(__APPLE__)
#  include <TargetConditionals.h>
#  define IS_APPLE 1
#else
#  define IS_APPLE 0
#endif // branches: Apple platform detection and fallback

#define IS_DARWIN IS_APPLE

#if defined(__FreeBSD__)
# define IS_FREEBSD 1
#else
# define IS_FREEBSD 0
#endif // branches: FreeBSD platform detection and fallback

#if IS_APPLE && defined(TARGET_OS_OSX) && TARGET_OS_OSX
#  define IS_OS_X 1
#else
#  define IS_OS_X 0
#endif // branches: macOS target detection and fallback

#define IS_MACOS IS_OS_X

#if defined(__EMSCRIPTEN__)
# define IS_WASM 1
#else
# define IS_WASM 0
#endif // branches: Emscripten platform detection and fallback

// Safe in all modern gcc/clang-based platform, no need of endian headers
#if defined(__BYTE_ORDER__) && defined(__ORDER_BIG_ENDIAN__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
#  define IS_BIG_ENDIAN 1
#else
#  define IS_BIG_ENDIAN 0
#endif // branches: endianness detection and fallback

#define IS_LITTLE_ENDIAN (!IS_BIG_ENDIAN)
