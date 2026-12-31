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
 * @file occ_box.h
 * @author JeongHan-Bae <a href="mailto:mastropseudo&#64;gmail.com">&lt;mastropseudo\@gmail.com&gt;</a>
 * @brief A generic container abstraction based on
 *        <strong>OCC (Optimistic Concurrency Control)</strong>.
 *
 * <h3>Concurrency control models</h3>
 * <ul>
 *   <li><strong>LBCC (Lock-Based Concurrency Control)</strong><br/>
 *       Built-in support in C++ (<code>std::mutex</code>, <code>std::shared_mutex</code>).<br/>
 *       Flexible, efficient, but requires careful lock ordering to avoid deadlocks.<br/>
 *       No wrapper provided in this library.</li>
 *
 *   <li><strong>MVCC (Multi-Version Concurrency Control)</strong><br/>
 *       Used in databases for snapshot isolation.<br/>
 *       Requires version chains, garbage collection, and complex rules.<br/>
 *       Not suitable for lightweight, in-memory concurrency here.</li>
 *
 *   <li><strong>OCC (Optimistic Concurrency Control)</strong><br/>
 *       Implemented here as <code>occ_box&lt;T&gt;</code>.<br/>
 *       Works for arbitrary copy/move-constructible types.<br/>
 *       Provides optimistic reads and atomic replacement writes.</li>
 * </ul>
 *
 * <h3>Read cost model</h3>
 * A single <code>read()</code> operation typically incurs:
 * <ul>
 *   <li>Two atomic loads of <code>shared_ptr&lt;state&gt;</code> (before/after validation).</li>
 *   <li>Two pointer dereferences (state &rarr; data &rarr; object).</li>
 *   <li>One function invocation (the user lambda).</li>
 *   <li>By default (<code>MultiOperation == true</code>),
 *       one extra atomic load of the commit gate is performed during validation.</li>
 * </ul>
 * Reads obtain atomic snapshots, never block writes at the OCC protocol level, and retry if a concurrent commit
 * changes the <code>state</code> pointer between the two loads.
 *
 * <h3>Write semantics</h3>
 * <ul>
 *   <li><code>write()</code> always creates a fresh copy of the object,
 *       applies the user lambda, and conditionally replaces the State.</li>
 *   <li><code>write_ptr()</code> allows the caller to supply a new
 *       <code>shared_ptr&lt;T&gt;</code>, avoiding deep copy overhead
 *       for large or expensive-to-copy objects.</li>
 *   <li>Both guarantee atomic replacement:
 *       no reader ever observes a partially written object.</li>
 * </ul>
 *
 * <h3>try_* methods and retries</h3>
 * <ul>
 *   <li><code>retries == 0</code> is equivalent to <code>1</code> (a single attempt).</li>
 *   <li>Bounded methods make no more than the requested number of formal attempts.</li>
 *   <li>The callback may run more than once when an attempt conflicts, so it must
 *       not rely on externally visible side effects occurring exactly once.</li>
 * </ul>
 *
 * <h3>Atomicity and contention</h3>
 * <ul>
 *   <li><strong>Strong atomicity</strong>: a single-box write conditionally replaces its
 *       state (data + version); multi-box publication uses commit gates.</li>
 *   <li>Readers are always safe: they either succeed with a consistent snapshot
 *       or retry internally.</li>
 *   <li>Writers never expose intermediate states.</li>
 *   <li>High-frequency writes may increase retries, but safety is never compromised.</li>
 * </ul>
 * <h4>Multi-operation policy</h4>
 * <ul>
 *   <li>If <code>MultiOperation</code> is <strong>true</strong> (default):
 *     <ul>
 *       <li><code>occ_box</code> supports consistent multi-box read, write, and read-write transactions.</li>
 *       <li>Each box carries an atomic commit gate for single and multi-box writers.</li>
 *       <li>Conflicting writers retry or return failure; readers retry while a multi-box commit is active.</li>
 *     </ul>
 *   </li>
 *   <li>If <code>MultiOperation</code> is <strong>false</strong>:
 *     <ul>
 *       <li>MultiOperation transaction functions are disabled for the specialization.</li>
 *       <li><code>occ_box</code> omits its commit gate, reducing object size.</li>
 *       <li>Single-box OCC still works, with lighter <code>read()</code> cost.</li>
 *     </ul>
 *   </li>
 * </ul>
 *
 * <h3>Design intent</h3>
 * <ul>
 *   <li>Versioned immutable snapshots and atomic replacement for single- and multi-box operations.</li>
 *   <li>Explicit retry results and caller-defined contention handling.</li>
 * </ul>
 *
 * @version <pre>1.4.x</pre>
 * @date <pre>2025</pre>
 */

#pragma once

/**
 * @brief Select the default <code>MultiOperation</code> template argument for <code>occ_box</code>.
 *
 * <p><b>Default:</b> 1 (enabled)</p>
 *
 * <p>
 * If not defined manually, it defaults to:
 * </p>
 * <pre>
 * #define JH_OCC_ENABLE_MULTI_OPERATION 1
 * </pre>
 *
 * <p>
 * Define this before including <code>&lt;jh/concurrent/occ_box.h&gt;</code> or
 * <code>&lt;jh/concurrency&gt;</code> in a translation unit to select the default
 * template argument there. The class body does not depend on this macro; the
 * value selects <code>occ_box&lt;T, true&gt;</code> or
 * <code>occ_box&lt;T, false&gt;</code> at each use of <code>occ_box&lt;T&gt;</code>.
 * Different values in different translation units therefore select different
 * template specializations. Objects of those specializations are different
 * types and disabled specializations cannot join a MultiOperation transaction.
 * </p>
 *
 * <p><b>Configuration methods:</b></p>
 * <ul>
 *   <li>
 *     Source-level (before any include of the library header):
 *     <pre>
 *     #define JH_OCC_ENABLE_MULTI_OPERATION 0
 *     </pre>
 *   </li>
 *   <li>
 *     CMake:
 *     <pre>
 *     add_library(project_config INTERFACE)
 *     target_compile_definitions(project_config INTERFACE JH_OCC_ENABLE_MULTI_OPERATION=0)
 *     target_link_libraries(each_consumer PRIVATE project_config)
 *     </pre>
 *   </li>
 *   <li>
 *     Compiler flag:
 *     <pre>
 *     -DJH_OCC_ENABLE_MULTI_OPERATION=0
 *     </pre>
 *   </li>
 * </ul>
 *
 * <p><b>When set to 1:</b></p>
 * <ul>
 *   <li>Enables multi-box read, write, and read-write transactions.</li>
 *   <li>Allows multiple <code>occ_box</code> instances to commit atomically
 *       as a single transaction (multi-operation).</li>
 *   <li>Single-box logic and correctness guarantees remain unchanged.</li>
 *   <li>Adds a small additional read-path overhead (one extra atomic load).</li>
 * </ul>
 *
 * <p><b>When set to 0:</b></p>
 * <ul>
 *   <li><code>occ_box&lt;T, false&gt;</code> cannot participate in MultiOperation transactions.</li>
 *   <li>The default <code>occ_box&lt;T&gt;</code> provides single-box OCC;
 *       explicit <code>occ_box&lt;T, true&gt;</code> remains available.</li>
 *   <li>No transactional coordination overhead is introduced.</li>
 * </ul>
 */
#ifndef JH_OCC_ENABLE_MULTI_OPERATION
#define JH_OCC_ENABLE_MULTI_OPERATION 1
#endif // guard: default multi-operation feature setting

#include "jh/atomic/shared_ptr.h"
#include "jh/metax/adl_apply.h"

#include <memory>
#include <atomic>
#include <array>
#include <concepts>
#include <cstdint>
#include <functional>
#include <type_traits>
#include <optional>
#include <thread>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <exception>
#include <algorithm>
#include <cstddef>

namespace jh::conc {
    namespace detail {

        enum class commit_gate : unsigned char {
            idle, single, multi
        };

        enum class commit_result : unsigned char {
            success, gate_busy, stale_snapshot
        };

        template<typename H>
        concept valid_retry_hook =
            std::same_as<std::remove_cvref_t<H>, std::nullptr_t> ||
            (std::invocable<H &> && std::same_as<std::invoke_result_t<H &>, void>);

        template<typename H>
        [[nodiscard]] constexpr bool has_retry_hook(const H &hook) noexcept {
            using type = std::remove_cvref_t<H>;
            if constexpr (std::same_as<type, std::nullptr_t>) return false;
            else if constexpr (std::is_pointer_v<type>) return hook != nullptr;
            else if constexpr (std::same_as<type, std::function<void()>>) return static_cast<bool>(hook);
            else return true;
        }

        template<typename H, typename Cleanup>
        bool run_retry_hook(H &hook, Cleanup &&cleanup) {
            if constexpr (!std::same_as<std::remove_cvref_t<H>, std::nullptr_t>) {
                if (has_retry_hook(hook)) {
                    std::invoke(std::forward<Cleanup>(cleanup));
                    std::invoke(hook);
                    return true;
                }
            }
            return false;
        }

        template<bool Enabled>
        struct commit_gate_storage final {
        };

        template<>
        struct commit_gate_storage<true> final {
            mutable std::atomic<commit_gate> flag{commit_gate::idle};
            std::atomic<std::uint64_t> publication_epoch{0};
        };

        struct transaction_access;

        template<std::size_t N>
        class multi_operation_guard final {
            std::array<std::atomic<commit_gate> *, N> gates_;
            std::size_t acquired_ = 0;

        public:
            explicit multi_operation_guard(std::array<std::atomic<commit_gate> *, N> gates) noexcept
                    : gates_(gates) {}

            multi_operation_guard(const multi_operation_guard &) = delete;

            multi_operation_guard &operator=(const multi_operation_guard &) = delete;

            bool acquire() noexcept {
                for (; acquired_ < N; ++acquired_) {
                    auto expected = commit_gate::idle;
                    if (!gates_[acquired_]->compare_exchange_strong(
                            expected, commit_gate::multi, std::memory_order_acq_rel)) {
                        return false;
                    }
                }
                return true;
            }

            void release() noexcept {
                for (std::size_t i = 0; i < acquired_; ++i) {
                    gates_[i]->store(commit_gate::idle, std::memory_order_release);
                }
                acquired_ = 0;
            }

            ~multi_operation_guard() { release(); }
        };

        template<typename WriteSet, typename Operations, std::size_t... I>
        bool apply_to_impl(WriteSet &&,
                           Operations &&,
                           std::index_sequence<I...>);

        template<typename WriteSet, typename Operations, std::size_t... I>
        bool apply_to_ptr_impl(WriteSet &&,
                               Operations &&,
                               std::index_sequence<I...>);

    } // namespace detail

    /**
     * @brief Generic container providing <strong>Optimistic Concurrency Control (OCC)</strong>.
     *
     * @tparam T Value type, must be copy- and move-constructible.
     *
     * <h4>Semantics</h4>
     * <ul>
     *   <li>Encapsulates an immutable published value of type <code>T</code> with atomic versioned state.</li>
     *   <li>Reads use atomic snapshots and may retry; the underlying atomic smart pointer is not guaranteed lock-free.</li>
     *   <li>Writes are commit-replace: each update creates a fresh state and conditionally replaces it.</li>
     *   <li>No reader ever observes a partially written value.</li>
     * </ul>
     *
     * <h4>Retry model</h4>
     * <ul>
     *   <li>Bounded <code>try_*()</code> APIs make at most N formal attempts; Gate contention may reuse a write candidate.</li>
     *   <li><code>retries == 0</code> is equivalent to one attempt.</li>
     *   <li>Backoff and jitter strategies can be layered on top (see examples).</li>
     * </ul>
     * @note A nonempty Retry Hook runs only between failed formal attempts when another
     *       attempt remains. It runs without a Gate, after the failed candidate and
     *       snapshot are released, and before the next stable snapshot is captured.
     *       Hook exceptions propagate. An absent or empty Hook preserves Gate Busy
     *       candidate reuse. A Hook requires a new candidate on the next attempt.
     *
     * @tparam MultiOperation Whether this specialization supports multi-box commits.
     *         Its default is selected by <code>JH_OCC_ENABLE_MULTI_OPERATION</code>.
     * @note When <code>MultiOperation</code> is <code>true</code> (default),
     *       single and multi-box commits reserve a gate before changing state.
     *       A conflicting operation retries or reports failure.
     */
    template<typename T, bool MultiOperation = JH_OCC_ENABLE_MULTI_OPERATION> requires (std::is_copy_constructible_v<T> &&
                                                                                  std::is_move_constructible_v<T>)
    class occ_box final {
        /**
         * @brief Internal immutable state wrapper.
         *
         * Holds the version counter and the managed value.
         */
        struct state final {
            std::uint64_t version;       ///< Monotonic version number, increments on each commit.
            std::shared_ptr<const T> data; ///< Published immutable snapshot.
        };

        /// Current atomic state (shared and versioned).
        jh::atomic::shared_ptr<state> state_;
        [[no_unique_address]] detail::commit_gate_storage<MultiOperation> gate_;

        struct stable_snapshot {
            std::shared_ptr<state> value;
            std::uint64_t epoch;
        };

        [[nodiscard]] std::optional<stable_snapshot> try_load_stable_state() const noexcept {
            if constexpr (!MultiOperation) {
                return stable_snapshot{state_.load(std::memory_order_acquire), 0};
            } else {
                const auto before = gate_.publication_epoch.load(std::memory_order_seq_cst);
                if (before & 1U) return std::nullopt;
                auto value = state_.load(std::memory_order_seq_cst);
                const auto after = gate_.publication_epoch.load(std::memory_order_seq_cst);
                if (before != after) return std::nullopt;
                return stable_snapshot{std::move(value), after};
            }
        }

        [[nodiscard]] stable_snapshot load_stable_state() const noexcept {
            for (;;) {
                auto snapshot = try_load_stable_state();
                if (snapshot) return std::move(*snapshot);
                std::this_thread::yield();
            }
        }

        [[nodiscard]] bool still_valid(const stable_snapshot &snapshot) const noexcept {
            if constexpr (!MultiOperation)
                return state_.load(std::memory_order_acquire) == snapshot.value;
            else
                return state_.load(std::memory_order_seq_cst) == snapshot.value &&
                       gate_.publication_epoch.load(std::memory_order_seq_cst) == snapshot.epoch;
        }

        detail::commit_result try_commit_state(std::shared_ptr<state> &expected,
                                               std::shared_ptr<state> desired) noexcept {
            if constexpr (MultiOperation) {
                auto idle = detail::commit_gate::idle;
                if (!gate_.flag.compare_exchange_strong(idle, detail::commit_gate::single,
                                                        std::memory_order_acq_rel)) {
                    return detail::commit_result::gate_busy;
                }
                const bool committed = state_.compare_exchange_strong(
                        expected, std::move(desired),
                        std::memory_order_seq_cst, std::memory_order_seq_cst);
                gate_.flag.store(detail::commit_gate::idle, std::memory_order_release);
                return committed ? detail::commit_result::success : detail::commit_result::stale_snapshot;
            } else {
                const bool committed = state_.compare_exchange_strong(
                        expected, std::move(desired),
                        std::memory_order_acq_rel, std::memory_order_acquire);
                return committed ? detail::commit_result::success : detail::commit_result::stale_snapshot;
            }
        }

        void assign_snapshot(const std::shared_ptr<state> &source) {
            for (;;) {
                auto old = load_stable_state().value;
                auto desired = std::make_shared<state>(state{old->version + 1, source->data});
                for (;;) {
                    auto expected = old;
                    switch (try_commit_state(expected, desired)) {
                        case detail::commit_result::success: return;
                        case detail::commit_result::stale_snapshot: break;
                        case detail::commit_result::gate_busy:
                            if (state_.load(std::memory_order_acquire) == old) {
                                std::this_thread::yield();
                                continue;
                            }
                            break;
                    }
                    break;
                }
            }
        }

        /// @brief Grant internal helpers access to <code>state_</code> for multi-box atomic commit.
        template<typename WriteSet, typename Operations, std::size_t... I>
        friend bool detail::apply_to_impl(WriteSet &&,
                                          Operations &&,
                                          std::index_sequence<I...>);

        /// @brief Same as <code>detail::apply_to_impl</code>, but for pointer-based updates (<code>apply_to_ptr_impl</code>).
        template<typename WriteSet, typename Operations, std::size_t... I>
        friend bool detail::apply_to_ptr_impl(WriteSet &&,
                                              Operations &&,
                                              std::index_sequence<I...>);

        friend struct detail::transaction_access;

    public:
        /// @brief Reports whether this specialization includes multi-box commit support.
        static constexpr bool multi_operation_enabled = MultiOperation;

        /// @brief Copy constructor: loads the source snapshot into a new box.
        occ_box(const occ_box &other) noexcept {
            auto st = other.load_stable_state().value;
            state_.store(st, std::memory_order_release);
        }

        /// @brief Assigns one stable source snapshot through a fresh target State and advances the target version.
        occ_box &operator=(const occ_box &other) {
            if (this != &other) {
                auto st = other.load_stable_state().value;
                assign_snapshot(st);
            }
            return *this;
        }

        /// @brief Move constructor: publishes the source snapshot without clearing it.
        occ_box(occ_box &&other) noexcept {
            auto st = other.load_stable_state().value;
            state_.store(st, std::memory_order_release);
        }

        /// @brief Assigns one stable source snapshot without clearing the source or reusing its State wrapper.
        occ_box &operator=(occ_box &&other) {
            if (this != &other) {
                auto st = other.load_stable_state().value;
                assign_snapshot(st);
            }
            return *this;
        }

        using value_type = T;

        /**
         * @brief Construct a new occ_box from an existing shared_ptr<T>.
         *
         * @param ptr Non-null shared pointer to an already-constructed T. Mutable aliases must stop modifying it after publication.
         *
         * Takes ownership by wrapping it into the initial state
         * with version = 0.
         * @throws std::invalid_argument If <code>ptr</code> is null.
         */
        explicit occ_box(std::shared_ptr<T> ptr) {
            if (!ptr) throw std::invalid_argument("occ_box: null initial pointer");
            state_.store(
                    std::make_shared<state>(state{0, std::move(ptr)}),
                    std::memory_order_release
            );
        }

        /// @brief Constructs a box from a non-null immutable snapshot.
        explicit occ_box(std::shared_ptr<const T> ptr) {
            if (!ptr) throw std::invalid_argument("occ_box: null initial pointer");
            state_.store(std::make_shared<state>(state{0, std::move(ptr)}),
                         std::memory_order_release);
        }

        /**
         * @brief Construct a new occ_box by forwarding arguments to T.
         *
         * @tparam Args Argument types for T's constructor.
         * @param args Arguments perfectly forwarded to T's constructor.
         *
         * Initializes the internal state with version = 0
         * and a freshly constructed <code>std::shared_ptr<T></code>.
         */
        template<typename... Args>
        explicit occ_box(Args &&... args) {
            auto init = std::make_shared<T>(std::forward<Args>(args)...);
            state_.store(
                    std::make_shared<state>(state{0, std::move(init)}),
                    std::memory_order_release
            );
        }

        /**
         * @brief Blocking read with optimistic validation.
         *
         * @tparam F Callable type, must accept <code>const T&</code> and optional extra args.
         * @tparam RetryHook Optional no-argument, void-returning callback invoked between failed attempts.
         * @tparam Args Additional argument types.
         *
         * @param f User-provided callable, invoked with the current value.
         * @param retry_hook Optional retry callback; null or empty callbacks are skipped.
         * @param args Optional extra arguments invoked as stable lvalues on each callback execution.
         *
         * @return <code>R</code>, the value returned by the callable, provided the read
         *         passes optimistic validation (snapshot is consistent).
         *
         * <h4>Semantics</h4>
         * <ul>
         *   <li>Performs a load-invoke-validate sequence under optimistic concurrency.</li>
         *   <li>If the state changes between two atomic loads, the read retries internally.</li>
         *   <li>Readers do not reserve the commit gate, but may retry during a multi-box commit.</li>
         * </ul>
         *
         * <h4>Why void is disallowed</h4>
         * <p>
         * Returning <code>void</code> is forbidden because <code>read()</code>
         * must conceptually produce a value from the snapshot.
         * Allowing <code>void</code> would encourage using this API
         * solely for side effects, which violates the read model.
         * </p>
         *
         * <h4>Permitted side effects</h4>
         * <p>
         * Minor auxiliary effects (e.g. updating a <code>duration&amp;</code>
         * for backoff logic, or writing to a log) are acceptable,
         * provided they do not alter application state or depend
         * on non-idempotent behavior.
         * </p>
         * <p>
         * For output purposes, prefer returning a value
         * (e.g. a <code>std::string</code> built from an <code>ostringstream</code>)
         * instead of directly printing inside <code>read()</code>.
         * </p>
         */
        template<typename F, typename RetryHook = std::nullptr_t, typename... Args>
        requires detail::valid_retry_hook<RetryHook> &&
                 std::invocable<F &, const T &, Args &...> &&
                 (!std::same_as<std::invoke_result_t<F &, const T &, Args &...>, void>)
        [[nodiscard]] auto read(F &&f, RetryHook &&retry_hook = nullptr, Args &&... args) const {
            while (true) {
                {
                    auto snapshot = load_stable_state();
                    auto result = std::invoke(f, *snapshot.value->data, args...);
                    if (still_valid(snapshot)) return result;
                }
                if constexpr (!std::same_as<std::remove_cvref_t<RetryHook>, std::nullptr_t>)
                    detail::run_retry_hook(retry_hook, [] {});
            }
        }

        /**
         * @brief Read with a bounded number of optimistic attempts.
         *
         * @tparam F Callable type, must accept <code>const T&</code> and optional extra args.
         * @tparam RetryHook Optional no-argument, void-returning callback invoked between failed attempts.
         * @tparam Args Additional argument types.
         *
         * @param f User-provided callable, invoked with the current value.
         * @param retries Maximum number of attempts (0 treated as 1).
         * @param retry_hook Optional retry callback; null or empty callbacks are skipped.
         * @param args Optional extra arguments invoked as stable lvalues on each callback execution.
         *
         * @return <code>std::optional&lt;R&gt;</code>, where <code>R</code> is the callable's return type.
         *         Returns <code>std::nullopt</code> if all retries fail validation.
         *
         * <h4>Semantics</h4>
         * <ul>
         *   <li>Performs optimistic load-invoke-validate like <code>read()</code>.</li>
         *   <li>Unlike <code>read()</code>, it gives up after at most <code>retries</code> attempts.</li>
         *   <li>Retry count <code>0</code> is normalized to one attempt.</li>
         * </ul>
         *
         * <h4>Purity rule</h4>
         * <p>
         * Pure side-effect-only operations are disallowed:
         * this method must conceptually produce a value from the snapshot.
         * Minor auxiliary effects (e.g. backoff instrumentation, logging) are acceptable
         * if they do not alter application state.
         * </p>
         *
         * @note <code>retries</code> must be explicitly specified if extra
         *       <code>args...</code> are provided, since <code>args</code>
         *       always follow it in the parameter list.
         *
         * @see read()
         */
        template<typename F, typename RetryHook = std::nullptr_t, typename... Args>
        requires detail::valid_retry_hook<RetryHook> &&
                 std::invocable<F &, const T &, Args &...> &&
                 (!std::same_as<std::invoke_result_t<F &, const T &, Args &...>, void>)
        [[nodiscard]] auto try_read(
                F &&f, std::uint16_t retries = 1,
                RetryHook &&retry_hook = nullptr, Args &&... args) const
        -> std::optional<std::invoke_result_t<F &, const T &, Args &...>> {
            using R = std::invoke_result_t<F &, const T &, Args &...>;
            const auto attempts = retries == 0 ? 1U : static_cast<unsigned int>(retries);
            for (unsigned int i = 0; i < attempts; ++i) {
                {
                    auto snapshot = try_load_stable_state();
                    if (snapshot) {
                        R result = std::invoke(f, *snapshot->value->data, args...);
                        if (still_valid(*snapshot)) return result;
                    }
                }
                if constexpr (!std::same_as<std::remove_cvref_t<RetryHook>, std::nullptr_t>)
                    if (i + 1 < attempts) detail::run_retry_hook(retry_hook, [] {});
            }
            return std::nullopt;
        }

        /**
         * @brief Blocking write with optimistic commit-replace semantics.
         *
         * @tparam F Callable type, must accept <code>T&</code> and optional extra args.
         * @tparam RetryHook Optional no-argument, void-returning callback invoked between failed attempts.
         * @tparam Args Additional argument types.
         *
         * @param f User-provided callable, applied to a fresh copy of the object.
         * @param retry_hook Optional retry callback; null or empty callbacks are skipped.
         * @param args Optional extra arguments invoked as stable lvalues on each callback execution.
         *
         * @return void
         *
         * <h4>Semantics</h4>
         * <ul>
         *   <li>Performs a load-copy-invoke-CAS loop until commit succeeds.</li>
         *   <li>Always copies the current object before applying <code>f</code>.</li>
         *   <li>Guarantees atomic replacement: readers never see a partially written object.</li>
         * </ul>
         *
         * <h4>Performance notes</h4>
         * <ul>
         *   <li>Safe under high contention: even if writes are very frequent, each commit
         *       is strictly atomic and never exposes torn or inconsistent states.</li>
         *   <li>Excessive use may hurt performance due to repeated deep copies and CAS retries,
         *       but correctness and race-freedom are guaranteed.</li>
         *   <li>Prefer embedding repeated logic inside <code>f</code> rather than
         *       invoking <code>write()</code> repeatedly in a loop.</li>
         *   <li>If deep copies are undesirable, consider <code>write_ptr()</code>
         *       to construct and install a new object directly.</li>
         * </ul>
         *
         * <h4>Return semantics</h4>
         * <p>
         * This method always returns <code>void</code>.
         * The write is guaranteed to complete before returning.
         * It is best suited for critical update paths where completion is mandatory.
         * </p>
         *
         * <h4>Fairness</h4>
         * <p>
         * On most POSIX platforms, the scheduler tends to grant forward progress,
         * so livelock is practically avoided.
         * However, applications should not over-rely on this property.
         * </p>
         *
         * @see write_ptr()
         */
        template<typename F, typename RetryHook = std::nullptr_t, typename... Args>
        requires detail::valid_retry_hook<RetryHook> &&
                 std::invocable<F &, T &, Args &...> &&
                 std::same_as<std::invoke_result_t<F &, T &, Args &...>, void>
        void write(F &&f, RetryHook &&retry_hook = nullptr, Args &&... args) {
            while (true) {
                auto old = load_stable_state().value;
                auto new_data = std::make_shared<T>(*old->data);
                std::invoke(f, *new_data, args...);

                auto new_state = std::make_shared<state>(state{old->version + 1, std::move(new_data)});
                bool call_hook = false;
                for (;;) {
                    auto expected = old;
                    const auto result = try_commit_state(expected, new_state);
                    if constexpr (!std::same_as<std::remove_cvref_t<RetryHook>, std::nullptr_t>) {
                        if (result != detail::commit_result::success && detail::has_retry_hook(retry_hook)) {
                            call_hook = true;
                            break;
                        }
                    }
                    switch (result) {
                        case detail::commit_result::success: return;
                        case detail::commit_result::stale_snapshot: break;
                        case detail::commit_result::gate_busy:
                            if (state_.load(std::memory_order_acquire) == old) {
                                std::this_thread::yield();
                                continue;
                            }
                            break;
                    }
                    break;
                }
                if constexpr (!std::same_as<std::remove_cvref_t<RetryHook>, std::nullptr_t>) {
                    if (call_hook) detail::run_retry_hook(retry_hook, [&] {
                        new_state.reset();
                        old.reset();
                    });
                }
            }
        }

        /**
         * @brief Write with a bounded number of optimistic attempts.
         *
         * @tparam F Callable type, must accept <code>T&</code> and optional extra args.
         * @tparam RetryHook Optional no-argument, void-returning callback invoked between failed attempts.
         * @tparam Args Additional argument types.
         *
         * @param f User-provided callable, applied to a freshly copied value.
         * @param retries Maximum number of attempts (0 treated as 1).
         * @param retry_hook Optional retry callback; null or empty callbacks are skipped.
         * @param args Optional extra arguments invoked as stable lvalues on each callback execution.
         *
         * @return <code>true</code> if the update is committed successfully,
         *         <code>false</code> if all attempts fail due to contention.
         *
         * <h4>Semantics</h4>
         * <ul>
         *   <li>A stale State requires a new copy and callback; a busy Gate can reuse
         *       the existing candidate while its source State remains current.</li>
         *   <li>Fails if another writer replaces the state before CAS succeeds.</li>
         *   <li>Unlike <code>write()</code>, this method does not spin indefinitely:
         *       it retries at most <code>retries</code> times.</li>
         * </ul>
         *
         * <h4>Copy semantics</h4>
         * <p>
         * Each newly prepared candidate deep-copies the underlying value.
         * If deep copies are undesirable, consider
         * <code>try_write_ptr()</code> to construct and install a new
         * object directly.
         * </p>
         *
         * <h4>Usage note</h4>
         * <p>
         * For retryable operations or performance-sensitive paths,
         * prefer <code>try_write()</code> or <code>try_write_ptr()</code>
         * over their blocking counterparts, since they allow graceful
         * failure handling under contention.
         * </p>
         *
         * @note <code>retries</code> must be explicitly specified if extra
         *       <code>args...</code> are provided, since <code>args</code>
         *       always follow it in the parameter list.
         *
         * @see write()
         */
        template<typename F, typename RetryHook = std::nullptr_t, typename... Args>
        requires detail::valid_retry_hook<RetryHook> &&
                 std::invocable<F &, T &, Args &...> &&
                 std::same_as<std::invoke_result_t<F &, T &, Args &...>, void>
        [[nodiscard]] bool try_write(F &&f, std::uint16_t retries = 1,
                                     RetryHook &&retry_hook = nullptr, Args &&... args) {
            std::shared_ptr<state> old, new_state;
            const auto attempts = retries == 0 ? 1U : static_cast<unsigned int>(retries);
            for (unsigned int i = 0; i < attempts; ++i) {
                if (!new_state) {
                    auto captured = try_load_stable_state();
                    if (!captured) {
                        if constexpr (!std::same_as<std::remove_cvref_t<RetryHook>, std::nullptr_t>) {
                            if (i + 1 < attempts) detail::run_retry_hook(retry_hook, [&] {
                                old.reset();
                                new_state.reset();
                            });
                        }
                        continue;
                    }
                    old = std::move(captured->value);
                    auto new_data = std::make_shared<T>(*old->data);
                    std::invoke(f, *new_data, args...);
                    new_state = std::make_shared<state>(state{old->version + 1, std::move(new_data)});
                }
                detail::commit_result result;
                {
                    auto expected = old;
                    result = try_commit_state(expected, new_state);
                }
                if (result == detail::commit_result::success) return true;
                if (i + 1 == attempts) return false;
                if constexpr (!std::same_as<std::remove_cvref_t<RetryHook>, std::nullptr_t>) {
                    if (detail::run_retry_hook(retry_hook, [&] {
                        new_state.reset();
                        old.reset();
                    })) continue;
                }
                if (result == detail::commit_result::stale_snapshot ||
                    state_.load(std::memory_order_acquire) != old) new_state.reset();
            }
            return false;
        }

        /**
         * @brief Blocking write using pointer replacement.
         *
         * @tparam F Callable type, must accept <code>const std::shared_ptr&lt;const T&gt;&</code>
         *           and optional extra args, and return a non-null pointer convertible to <code>std::shared_ptr&lt;const T&gt;</code>.
         * @tparam RetryHook Optional no-argument, void-returning callback invoked between failed attempts.
         * @tparam Args Additional argument types.
         *
         * @param f User-provided callable, invoked with the old shared_ptr.
         *          Must return a new <code>shared_ptr</code> holding the replacement object.
         * @param retry_hook Optional retry callback; null or empty callbacks are skipped.
         * @param args Optional extra arguments invoked as stable lvalues on each callback execution.
         *
         * @return void
         *
         * <h4>Semantics</h4>
         * <ul>
         *   <li>Mechanism is the same as <code>write()</code>, but avoids deep copies.</li>
         *   <li>Each newly prepared candidate invokes the user function to construct a brand-new object
         *       and commits it atomically via CAS.</li>
         *   <li>Retries indefinitely until success.</li>
         * </ul>
         *
         * <h4>Recommended scenarios</h4>
         * <ul>
         *   <li>When the object contains fields that can be safely discarded
         *       (e.g. large buffers or caches you don't need to preserve).</li>
         *   <li>When the object has resizable members (like <code>std::vector</code>
         *       or <code>std::string</code>), and constructing directly at the new
         *       size is cheaper than copying and then resizing.</li>
         * </ul>
         *
         * @see write(), try_write_ptr()
         */
        template<typename F, typename RetryHook = std::nullptr_t, typename... Args>
        requires detail::valid_retry_hook<RetryHook> &&
                 std::invocable<F &, const std::shared_ptr<const T> &, Args &...> &&
                 std::convertible_to<std::invoke_result_t<F &, const std::shared_ptr<const T> &, Args &...>, std::shared_ptr<const T>>
        void write_ptr(F &&f, RetryHook &&retry_hook = nullptr, Args &&... args) {
            while (true) {
                auto old = load_stable_state().value;
                std::shared_ptr<const T> new_data = std::invoke(f, old->data, args...);
                if (!new_data) throw std::invalid_argument("occ_box: null candidate pointer");
                auto new_state = std::make_shared<state>(state{old->version + 1, std::move(new_data)});
                bool call_hook = false;
                for (;;) {
                    auto expected = old;
                    const auto result = try_commit_state(expected, new_state);
                    if constexpr (!std::same_as<std::remove_cvref_t<RetryHook>, std::nullptr_t>) {
                        if (result != detail::commit_result::success && detail::has_retry_hook(retry_hook)) {
                            call_hook = true;
                            break;
                        }
                    }
                    switch (result) {
                        case detail::commit_result::success: return;
                        case detail::commit_result::stale_snapshot: break;
                        case detail::commit_result::gate_busy:
                            if (state_.load(std::memory_order_acquire) == old) {
                                std::this_thread::yield();
                                continue;
                            }
                            break;
                    }
                    break;
                }
                if constexpr (!std::same_as<std::remove_cvref_t<RetryHook>, std::nullptr_t>) {
                    if (call_hook) detail::run_retry_hook(retry_hook, [&] {
                        new_state.reset();
                        old.reset();
                    });
                }
            }
        }

        /**
         * @brief Pointer-based write with a bounded number of optimistic attempts.
         *
         * @tparam F Callable type, must accept <code>const std::shared_ptr&lt;const T&gt;&</code>
         *           and optional extra args, and return a non-null pointer convertible to <code>std::shared_ptr&lt;const T&gt;</code>.
         * @tparam RetryHook Optional no-argument, void-returning callback invoked between failed attempts.
         * @tparam Args Additional argument types.
         *
         * @param f User-provided callable, invoked with the old shared_ptr.
         *          Must return a new <code>shared_ptr</code> holding the replacement object.
         * @param retries Maximum number of attempts (0 treated as 1).
         * @param retry_hook Optional retry callback; null or empty callbacks are skipped.
         * @param args Optional extra arguments invoked as stable lvalues on each callback execution.
         *
         * @return <code>true</code> if the update is committed successfully,
         *         <code>false</code> if all attempts fail due to contention.
         *
         * <h4>Semantics</h4>
         * <ul>
         *   <li>Similar to <code>try_write()</code>, but avoids copying the old object.</li>
         *   <li>Each newly prepared candidate calls the user function to produce a fresh object
         *       and tries to commit it with CAS.</li>
         *   <li>Stops after at most <code>retries</code> attempts.</li>
         * </ul>
         *
         * <h4>Recommended scenarios</h4>
         * <ul>
         *   <li>When replacing large objects where copying is wasteful.</li>
         *   <li>When constructing a new object directly is cheaper than mutating a copy
         *       (e.g. resizing a string or vector before applying logic).</li>
         * </ul>
         *
         * @note <code>retries</code> must be explicitly specified if extra
         *       <code>args...</code> are provided, since <code>args</code>
         *       always follow it in the parameter list.
         *
         * @see try_write(), write_ptr()
         */
        template<typename F, typename RetryHook = std::nullptr_t, typename... Args>
        requires detail::valid_retry_hook<RetryHook> &&
                 std::invocable<F &, const std::shared_ptr<const T> &, Args &...> &&
                 std::convertible_to<std::invoke_result_t<F &, const std::shared_ptr<const T> &, Args &...>, std::shared_ptr<const T>>
        [[nodiscard]] bool try_write_ptr(F &&f, std::uint16_t retries = 1,
                                         RetryHook &&retry_hook = nullptr, Args &&... args) {
            std::shared_ptr<state> old, new_state;
            const auto attempts = retries == 0 ? 1U : static_cast<unsigned int>(retries);
            for (unsigned int i = 0; i < attempts; ++i) {
                if (!new_state) {
                    auto captured = try_load_stable_state();
                    if (!captured) {
                        if constexpr (!std::same_as<std::remove_cvref_t<RetryHook>, std::nullptr_t>) {
                            if (i + 1 < attempts) detail::run_retry_hook(retry_hook, [&] {
                                old.reset();
                                new_state.reset();
                            });
                        }
                        continue;
                    }
                    old = std::move(captured->value);
                    std::shared_ptr<const T> new_data = std::invoke(f, old->data, args...);
                    if (!new_data) throw std::invalid_argument("occ_box: null candidate pointer");
                    new_state = std::make_shared<state>(state{old->version + 1, std::move(new_data)});
                }
                detail::commit_result result;
                {
                    auto expected = old;
                    result = try_commit_state(expected, new_state);
                }
                if (result == detail::commit_result::success) return true;
                if (i + 1 == attempts) return false;
                if constexpr (!std::same_as<std::remove_cvref_t<RetryHook>, std::nullptr_t>) {
                    if (detail::run_retry_hook(retry_hook, [&] {
                        new_state.reset();
                        old.reset();
                    })) continue;
                }
                if (result == detail::commit_result::stale_snapshot ||
                    state_.load(std::memory_order_acquire) != old) new_state.reset();
            }
            return false;
        }

        /**
         * @brief Get the current version counter of the box.
         *
         * @return The version number associated with the current state.
         *
         * <h4>Semantics</h4>
         * <ul>
         *   <li>Each successful commit increments the version counter.</li>
         *   <li>The counter is of type <code>std::uint64_t</code> and may wrap
         *       around on overflow.</li>
         *   <li>To detect change, compare versions with <code>!=</code> rather
         *       than ordering (<code>&gt;</code>/<code>&lt;</code>).</li>
         *   <li>The version counter advances exactly once per successful commit,
         *       with no data races or partial state exposure.</li>
         * </ul>
         */
        [[nodiscard]] std::uint64_t get_version() const noexcept {
            return load_stable_state().value->version;
        }
    };

    namespace detail {

        struct transaction_access final {
            template<typename Box>
            static auto gate(Box &box) noexcept -> std::atomic<commit_gate> * {
                return &box.gate_.flag;
            }

            template<typename Box>
            static std::shared_ptr<void> snapshot(const Box &box) noexcept {
                return box.state_.load(std::memory_order_seq_cst);
            }

            template<typename Box>
            static const auto &data(const std::shared_ptr<void> &snapshot) noexcept {
                using state_type = typename std::remove_cvref_t<Box>::state;
                return *static_cast<const state_type *>(snapshot.get())->data;
            }

            template<typename Box, typename Data>
            static std::shared_ptr<void> make_state(const std::shared_ptr<void> &old, Data &&data) {
                using state_type = typename std::remove_cvref_t<Box>::state;
                const auto version = static_cast<const state_type *>(old.get())->version + 1;
                return std::make_shared<state_type>(state_type{version, std::forward<Data>(data)});
            }

            template<typename Box>
            static bool validate(const Box &box, const std::shared_ptr<void> &old) noexcept {
                return box.state_.load(std::memory_order_seq_cst).get() == old.get();
            }

            template<typename Box>
            static void epoch_add(Box &box) noexcept {
                box.gate_.publication_epoch.fetch_add(1, std::memory_order_seq_cst);
            }

            template<typename Box>
            static void store(Box &box, std::shared_ptr<void> next) noexcept {
                using state_type = typename std::remove_cvref_t<Box>::state;
                box.state_.store(std::static_pointer_cast<state_type>(std::move(next)),
                                 std::memory_order_seq_cst);
            }

            template<typename Box>
            static bool cas(Box &box, const std::shared_ptr<void> &old,
                            const std::shared_ptr<void> &next) noexcept {
                using state_type = typename std::remove_cvref_t<Box>::state;
                auto expected = std::static_pointer_cast<state_type>(old);
                return box.state_.compare_exchange_strong(
                        expected, std::static_pointer_cast<state_type>(next),
                        std::memory_order_seq_cst, std::memory_order_seq_cst);
            }
        };

        template<typename>
        struct is_occ_box : std::false_type {};

        template<typename T, bool Enabled>
        struct is_occ_box<occ_box<T, Enabled>> : std::true_type {};

        template<typename T>
        inline constexpr bool is_occ_box_v = is_occ_box<std::remove_cvref_t<T>>::value;

        template<typename>
        struct is_reference_wrapper : std::false_type {};

        template<typename T>
        struct is_reference_wrapper<std::reference_wrapper<T>> : std::true_type {};

        template<typename T>
        inline constexpr bool is_reference_wrapper_v = is_reference_wrapper<std::remove_cvref_t<T>>::value;

        template<typename Element>
        constexpr decltype(auto) box_ref(Element &&element) noexcept {
            if constexpr (is_reference_wrapper_v<Element>) return element.get();
            else return std::forward<Element>(element);
        }

        template<typename S, std::size_t I>
        using box_at_t = decltype(box_ref(get<I>(std::declval<S>())));

        template<typename S, std::size_t I, bool Writable>
        concept valid_box_at = requires(S &&set) {
            { box_ref(get<I>(std::forward<S>(set))) } noexcept;
            requires std::is_lvalue_reference_v<std::tuple_element_t<I, std::remove_cvref_t<S>>> ||
                     is_reference_wrapper_v<std::tuple_element_t<I, std::remove_cvref_t<S>>>;
            requires std::is_lvalue_reference_v<box_at_t<S, I>>;
            requires is_occ_box_v<box_at_t<S, I>>;
            requires !Writable || !std::is_const_v<std::remove_reference_t<box_at_t<S, I>>>;
            requires std::remove_cvref_t<box_at_t<S, I>>::multi_operation_enabled;
        };

        template<typename S, bool Writable>
        consteval bool valid_box_set() {
            if constexpr (!jh::concepts::tuple_like<S>) return false;
            else if constexpr (std::tuple_size_v<std::remove_cvref_t<S>> == 0) return false;
            else return []<std::size_t... I>(std::index_sequence<I...>) {
                return (valid_box_at<S, I, Writable> && ...);
            }(std::make_index_sequence<std::tuple_size_v<std::remove_cvref_t<S>>>{});
        }

        template<typename Set, std::size_t... I>
        consteval bool nothrow_get_set(std::index_sequence<I...>) {
            return (requires { { get<I>(std::declval<Set>()) } noexcept; } && ...);
        }

        template<std::size_t I, typename S>
        constexpr decltype(auto) get_box(S &&set)
        noexcept(noexcept(box_ref(get<I>(std::forward<S>(set))))) {
            return box_ref(get<I>(std::forward<S>(set)));
        }

        template<typename Set, std::size_t... I>
        bool distinct_boxes(Set &&set, std::index_sequence<I...>) {
            std::array<const void *, sizeof...(I)> addresses{
                    static_cast<const void *>(&get_box<I>(std::forward<Set>(set)))...};
            std::sort(addresses.begin(), addresses.end(), std::less<const void *>{});
            for (std::size_t i = 1; i < addresses.size(); ++i)
                if (addresses[i - 1] == addresses[i]) return false;
            return true;
        }

        template<std::size_t Capacity>
        class transaction_gate_guard final {
            std::array<std::atomic<commit_gate> *, Capacity> gates_;
            std::size_t unique_;
            std::size_t acquired_ = 0;

        public:
            explicit transaction_gate_guard(std::array<std::atomic<commit_gate> *, Capacity> gates) noexcept
                    : gates_(std::move(gates)), unique_(Capacity) {
                std::sort(gates_.begin(), gates_.end(), std::less<std::atomic<commit_gate> *>{});
                unique_ = static_cast<std::size_t>(std::unique(gates_.begin(), gates_.end()) - gates_.begin());
            }

            transaction_gate_guard(const transaction_gate_guard &) = delete;
            transaction_gate_guard &operator=(const transaction_gate_guard &) = delete;

            bool acquire() noexcept {
                for (; acquired_ < unique_; ++acquired_) {
                    auto expected = commit_gate::idle;
                    if (!gates_[acquired_]->compare_exchange_strong(
                            expected, commit_gate::multi, std::memory_order_acq_rel)) return false;
                }
                return true;
            }

            std::size_t index(std::atomic<commit_gate> *gate) const noexcept {
                return static_cast<std::size_t>(std::lower_bound(
                        gates_.begin(), gates_.begin() + unique_, gate,
                        std::less<std::atomic<commit_gate> *>{}) - gates_.begin());
            }

            void release() noexcept {
                for (std::size_t i = 0; i < acquired_; ++i)
                    gates_[i]->store(commit_gate::idle, std::memory_order_release);
                acquired_ = 0;
            }

            ~transaction_gate_guard() { release(); }
        };

        template<typename Set, std::size_t... I>
        auto box_gates(Set &&set, std::index_sequence<I...>) {
            return jh::meta::adl_apply([](auto &&... elements) {
                return std::array<std::atomic<commit_gate> *, sizeof...(I)>{
                        transaction_access::gate(box_ref(std::forward<decltype(elements)>(elements)))...};
            }, std::forward<Set>(set));
        }

        template<typename Guard, typename Set, std::size_t Capacity, std::size_t... I>
        void capture_set(const Guard &guard, Set &&set,
                         std::array<std::shared_ptr<void>, Capacity> &snapshots,
                         std::index_sequence<I...>) {
            jh::meta::adl_apply([&](auto &&... elements) {
                (([&] {
                    auto &box = box_ref(std::forward<decltype(elements)>(elements));
                    auto &slot = snapshots[guard.index(transaction_access::gate(box))];
                    if (!slot) slot = transaction_access::snapshot(box);
                }()), ...);
            }, std::forward<Set>(set));
        }

        template<typename Guard, typename Box, std::size_t Capacity>
        const std::shared_ptr<void> &old_state(const Guard &guard, Box &box,
                                                const std::array<std::shared_ptr<void>, Capacity> &snapshots) noexcept {
            return snapshots[guard.index(transaction_access::gate(box))];
        }
        /**
         * @brief Internal helper for multi-box apply (by copy semantics).
         *
         * Captures current states, makes deep copies, applies user functions,
         * validates consistency, and publishes the prepared states after validation.
         *
         * @return true if commit succeeds, false otherwise.
         *
         * @note Intended for internal use only. Users should call
         *       <code>apply_to()</code> instead.
         */
        template<typename WriteSet, typename Operations, std::size_t... I>
        bool apply_to_impl(WriteSet &&boxes_tuple,
                           Operations &&funcs,
                           std::index_sequence<I...>) {
            multi_operation_guard<sizeof...(I)> guard(
                    std::array<std::atomic<commit_gate> *, sizeof...(I)>{
                            &get_box<I>(std::forward<WriteSet>(boxes_tuple)).gate_.flag...});
            if (!guard.acquire()) return false;

            auto old_states = std::tuple{
                    get_box<I>(std::forward<WriteSet>(boxes_tuple)).state_.load(std::memory_order_acquire)...};
            auto new_data = std::tuple{
                    std::make_shared<typename std::remove_cvref_t<box_at_t<WriteSet, I>>::value_type>(
                            *get<I>(old_states)->data)...};
            (get<I>(std::forward<Operations>(funcs))(*get<I>(new_data)), ...);
            auto new_states = std::tuple{
                    std::make_shared<typename std::remove_cvref_t<box_at_t<WriteSet, I>>::state>(
                            typename std::remove_cvref_t<box_at_t<WriteSet, I>>::state{
                                    get<I>(old_states)->version + 1,
                                    std::move(get<I>(new_data))})...};

            const bool valid = ((get_box<I>(std::forward<WriteSet>(boxes_tuple)).state_.load(
                    std::memory_order_seq_cst) == get<I>(old_states)) && ...);
            if (!valid)
                throw std::logic_error("occ_box: State changed while transaction Gates are held");

            (get_box<I>(std::forward<WriteSet>(boxes_tuple)).gate_.publication_epoch.fetch_add(
                    1, std::memory_order_seq_cst), ...);
            (get_box<I>(std::forward<WriteSet>(boxes_tuple)).state_.store(
                    std::move(get<I>(new_states)), std::memory_order_seq_cst), ...);
            (get_box<I>(std::forward<WriteSet>(boxes_tuple)).gate_.publication_epoch.fetch_add(
                    1, std::memory_order_seq_cst), ...);
            guard.release();
            return true;
        }

        /**
         * @brief Internal helper for multi-box apply (by pointer semantics).
         *
         * Captures current states, invokes user functions to produce new
         * <code>shared_ptr&lt;T&gt;</code>, validates consistency, and
         * commits via CAS.
         *
         * @return true if commit succeeds, false otherwise.
         *
         * @note Intended for internal use only. Users should call
         *       <code>apply_to()</code> instead.
         */
        template<typename WriteSet, typename Operations, std::size_t... I>
        bool apply_to_ptr_impl(WriteSet &&boxes_tuple,
                               Operations &&funcs,
                               std::index_sequence<I...>) {
            multi_operation_guard<sizeof...(I)> guard(
                    std::array<std::atomic<commit_gate> *, sizeof...(I)>{
                            &get_box<I>(std::forward<WriteSet>(boxes_tuple)).gate_.flag...});
            if (!guard.acquire()) return false;

            auto old_states = std::tuple{
                    get_box<I>(std::forward<WriteSet>(boxes_tuple)).state_.load(std::memory_order_acquire)...};
            auto new_data = std::tuple{
                    std::shared_ptr<const typename std::remove_cvref_t<box_at_t<WriteSet, I>>::value_type>(
                            get<I>(std::forward<Operations>(funcs))(get<I>(old_states)->data))...};
            if (!(static_cast<bool>(get<I>(new_data)) && ...))
                throw std::invalid_argument("occ_box: null transaction candidate");

            auto new_states = std::tuple{
                    std::make_shared<typename std::remove_cvref_t<box_at_t<WriteSet, I>>::state>(
                            typename std::remove_cvref_t<box_at_t<WriteSet, I>>::state{
                                    get<I>(old_states)->version + 1,
                                    std::move(get<I>(new_data))})...};
            const bool valid = ((get_box<I>(std::forward<WriteSet>(boxes_tuple)).state_.load(
                    std::memory_order_seq_cst) == get<I>(old_states)) && ...);
            if (!valid)
                throw std::logic_error("occ_box: State changed while transaction Gates are held");

            (get_box<I>(std::forward<WriteSet>(boxes_tuple)).gate_.publication_epoch.fetch_add(
                    1, std::memory_order_seq_cst), ...);
            (([&] {
                auto expected = get<I>(old_states);
                if (!get_box<I>(std::forward<WriteSet>(boxes_tuple)).state_.compare_exchange_strong(
                        expected, get<I>(new_states),
                        std::memory_order_seq_cst, std::memory_order_seq_cst)) std::terminate();
            }()), ...);
            (get_box<I>(std::forward<WriteSet>(boxes_tuple)).gate_.publication_epoch.fetch_add(
                    1, std::memory_order_seq_cst), ...);
            return true;
        }

        /// @brief Concept: callable taking <code>T&</code> and returning <code>void</code>.
        template<typename F, typename T>
        concept single_arg_void_func = requires(F &&function, T &value) {
            { std::forward<F>(function)(value) } -> std::same_as<void>;
        };

        /// @brief Concept: callable taking an immutable shared snapshot and returning a convertible non-null shared pointer.
        template<typename F, typename T>
        concept ptr_func = requires(F &&function, const std::shared_ptr<const T> &snapshot) {
            { std::forward<F>(function)(snapshot) } -> std::convertible_to<std::shared_ptr<const T>>;
        };

        template<typename WriteSet, typename Operations, std::size_t... I>
        consteval bool value_operations(std::index_sequence<I...>) {
            return (single_arg_void_func<
                    decltype(get<I>(std::declval<Operations>())),
                    typename std::remove_cvref_t<box_at_t<WriteSet, I>>::value_type> && ...);
        }

        template<typename WriteSet, typename Operations, std::size_t... I>
        consteval bool pointer_operations(std::index_sequence<I...>) {
            return (ptr_func<
                    decltype(get<I>(std::declval<Operations>())),
                    typename std::remove_cvref_t<box_at_t<WriteSet, I>>::value_type> && ...);
        }

        template<typename WriteSet, typename Operations>
        consteval bool valid_apply_to() {
            if constexpr (!valid_box_set<WriteSet, true>() || !jh::concepts::tuple_like<Operations>) return false;
            else if constexpr (std::tuple_size_v<std::remove_cvref_t<WriteSet>> !=
                               std::tuple_size_v<std::remove_cvref_t<Operations>>) return false;
            else {
                using indices = std::make_index_sequence<std::tuple_size_v<std::remove_cvref_t<WriteSet>>>;
                return nothrow_get_set<Operations>(indices{}) &&
                       (value_operations<WriteSet, Operations>(indices{}) ||
                        pointer_operations<WriteSet, Operations>(indices{}));
            }
        }

    } // namespace detail

    /**
     * @brief Apply functions to multiple <code>occ_box</code>es atomically.
     *
     * <h3>Choosing between copy-based and shared_ptr-based apply_to</h3>
     *
     * <ul>
     *   <li><strong>Copy-based</strong>
     *     <ul>
     *       <li>Each box value is deep-copied before applying the function.</li>
     *       <li>Best suited for small or trivially copyable types.</li>
     *       <li>Ensures that modifications are isolated until commit.</li>
     *       <li>Functions must be of type <code>void(T&)</code>.</li>
     *     </ul>
     *   </li>
     *
     *   <li><strong>Shared_ptr-based</strong>
     *     <ul>
     *       <li>The function constructs a new pointer convertible to <code>shared_ptr&lt;const T&gt;</code>
     *           instead of copying the old object.</li>
     *       <li>Best for large or complex types where deep copies are expensive.</li>
     *       <li>When mixing small and large objects in one transaction,
     *           prefer the shared_ptr-based version for consistency and speed.</li>
     *       <li>Functions must be of type
     *           <code>std::shared_ptr&lt;const T&gt;(const std::shared_ptr&lt;const T&gt;&)</code>.</li>
     *     </ul>
     *   </li>
     * </ul>
     *
     * <p>
     * Both styles are mutually exclusive for a single transaction.
     * Attempting to mix them will fail at compile time.
     * </p>
     *
     * @tparam WriteSet Nonempty tuple-like collection of mutable MultiOperation Boxes.
     * @tparam Operations Tuple-like collection of matching functions (one per Box).
     *
     * @param writes   Box references or reference wrappers; duplicate Box identities are rejected.
     * @param funcs    Functions accessed only after all Gates are acquired.
     *
     * @return <code>true</code> if commit succeeds, <code>false</code> otherwise.
     * @throws std::invalid_argument If the same Box occurs more than once or a pointer callback returns null.
     * @throws std::logic_error If State changes while all transaction Gates are held.
     * @note All participating Gates are held during callback preparation. All publication Epochs
     *       become odd before any State publication and return even after every State publishes.
     * @note Every box must have <code>MultiOperation == true</code>. Boxes with
     *       different policy values and mixed value/pointer operation styles
     *       are rejected by the constraints.
     * @note Tuple-like <code>get&lt;I&gt;</code> on the write and callback collections
     *       must be declared <code>noexcept</code>; otherwise constraints reject the call.
     * @note Repeated <code>get&lt;I&gt;</code> calls on the write set must identify the same Box
     *       throughout an attempt; changing its identity has undefined behavior.
     */
    template<typename WriteSet, typename Operations>
    requires (detail::valid_apply_to<WriteSet, Operations>())
    bool apply_to(WriteSet &&writes, Operations &&funcs) {
        using indices = std::make_index_sequence<std::tuple_size_v<std::remove_cvref_t<WriteSet>>>;
        if (!detail::distinct_boxes(std::forward<WriteSet>(writes), indices{}))
            throw std::invalid_argument("occ_box: duplicate transaction participant");
        if constexpr (detail::value_operations<WriteSet, Operations>(indices{}))
            return detail::apply_to_impl(std::forward<WriteSet>(writes),
                    std::forward<Operations>(funcs), indices{});
        else
            return detail::apply_to_ptr_impl(std::forward<WriteSet>(writes),
                    std::forward<Operations>(funcs), indices{});
    }

    /**
     * @brief Attempt a multi-Box write transaction a bounded number of times.
     * @tparam WriteSet Nonempty tuple-like collection of mutable MultiOperation Box references.
     * @tparam Operations Tuple-like collection of matching value or pointer callbacks.
     * @tparam RetryHook Optional no-argument, void-returning callback.
     * @param writes Write participants; duplicate Box identities throw before Gate acquisition.
     * @param funcs Business callbacks, accessed only after all Gates are acquired.
     * @param retries Maximum attempts; zero is treated as one.
     * @param retry_hook Callback run between failed Gate attempts without holding any Gate.
     * @return <code>true</code> on commit, <code>false</code> when every attempt meets a busy Gate.
     * @throws std::invalid_argument For duplicate write targets or a null pointer candidate.
     * @throws std::logic_error If State changes while all transaction Gates are held.
     * @note A failed Gate attempt does not consume any business Callable. A Callable may be
     *       invoked once only after all Gates are acquired; its exception propagates.
     * @note Tuple-like <code>get&lt;I&gt;</code> on the write and callback collections
     *       must be declared <code>noexcept</code>; otherwise constraints reject the call.
     * @note Each write-set index must identify the same Box throughout an attempt;
     *       changing its identity has undefined behavior.
     */
    template<typename WriteSet, typename Operations, typename RetryHook = std::nullptr_t>
    requires (detail::valid_apply_to<WriteSet, Operations>()) && detail::valid_retry_hook<RetryHook>
    bool try_apply_to(WriteSet &&writes, Operations &&funcs, std::uint16_t retries,
                      RetryHook &&retry_hook = nullptr) {
        const auto attempts = retries == 0 ? 1U : static_cast<unsigned int>(retries);
        for (unsigned int i = 0; i < attempts; ++i) {
            if (apply_to(std::forward<WriteSet>(writes), std::forward<Operations>(funcs))) return true;
            if (i + 1 < attempts) detail::run_retry_hook(retry_hook, [] {});
        }
        return false;
    }

    namespace detail {
        template<typename ReadSet, typename F, std::size_t... I>
        consteval bool valid_read_result(std::index_sequence<I...>) {
            if constexpr (!(valid_box_at<ReadSet, I, false> && ...)) return false;
            else if constexpr (!std::is_invocable_v<
                    F, const typename std::remove_cvref_t<box_at_t<ReadSet, I>>::value_type &...>) return false;
            else {
                using result_type = std::invoke_result_t<
                        F, const typename std::remove_cvref_t<box_at_t<ReadSet, I>>::value_type &...>;
                return std::is_object_v<result_type> &&
                       !std::is_array_v<result_type> &&
                       !std::same_as<std::remove_cv_t<result_type>, std::in_place_t> &&
                       !std::same_as<std::remove_cv_t<result_type>, std::nullopt_t> &&
                       std::is_move_constructible_v<result_type> &&
                       std::is_destructible_v<result_type>;
            }
        }

        template<typename ReadSet, typename F>
        consteval bool readable_transaction() {
            if constexpr (!valid_box_set<ReadSet, false>()) return false;
            else return valid_read_result<ReadSet, F>(
                    std::make_index_sequence<std::tuple_size_v<std::remove_cvref_t<ReadSet>>>{});
        }

        template<typename ReadSet, typename F, std::size_t... I>
        auto read_from_once(ReadSet &&reads, F &&operation, std::index_sequence<I...>) {
            using result_type = std::invoke_result_t<
                    F, const typename std::remove_cvref_t<box_at_t<ReadSet, I>>::value_type &...>;
            transaction_gate_guard<sizeof...(I)> guard(
                    box_gates(std::forward<ReadSet>(reads), std::index_sequence<I...>{}));
            if (!guard.acquire()) return std::optional<result_type>{};
            std::array<std::shared_ptr<void>, sizeof...(I)> snapshots{};
            capture_set(guard, std::forward<ReadSet>(reads), snapshots, std::index_sequence<I...>{});
            std::optional<result_type> result(std::in_place, std::invoke(
                    std::forward<F>(operation),
                    transaction_access::data<box_at_t<ReadSet, I>>(
                            old_state(guard, get_box<I>(std::forward<ReadSet>(reads)), snapshots))...));
            guard.release();
            return result;
        }

        template<typename Result, typename Box, std::size_t I>
        consteval int output_mode() {
            using result_object = std::remove_cvref_t<Result>;
            if constexpr (!requires { typename std::tuple_element_t<I, result_object>; }) return 0;
            else if constexpr (!requires { { get<I>(std::declval<result_object &&>()) } noexcept; }) return 0;
            else {
                using element = std::tuple_element_t<I, result_object>;
                using value = typename std::remove_cvref_t<Box>::value_type;
                using expression = decltype(get<I>(std::declval<result_object &&>()));
                if constexpr (std::is_reference_v<element>) return 0;
                else if constexpr (std::same_as<std::remove_cvref_t<element>, value>) return 1;
                else if constexpr (is_reference_wrapper_v<element>) return 0;
                else if constexpr (std::convertible_to<expression, std::shared_ptr<const value>>) return 2;
                else if constexpr (std::constructible_from<value, expression>) return 1;
                else return 0;
            }
        }

        template<typename Result, typename WriteSet, std::size_t... I>
        consteval int result_mode(std::index_sequence<I...>) {
            if constexpr (((output_mode<Result, box_at_t<WriteSet, I>, I>() == 1) && ...)) return 1;
            else if constexpr (((output_mode<Result, box_at_t<WriteSet, I>, I>() == 2) && ...)) return 2;
            else return 0;
        }

        template<typename ReadSet, typename WriteSet, typename F,
                 std::size_t... R, std::size_t... W>
        consteval bool valid_from_to_indices(std::index_sequence<R...>, std::index_sequence<W...>) {
            if constexpr (!(valid_box_at<ReadSet, R, false> && ...) ||
                          !(valid_box_at<WriteSet, W, true> && ...)) return false;
            else if constexpr (!std::is_invocable_v<
                    F, const typename std::remove_cvref_t<box_at_t<ReadSet, R>>::value_type &...>) return false;
            else {
                using result = std::invoke_result_t<
                        F, const typename std::remove_cvref_t<box_at_t<ReadSet, R>>::value_type &...>;
                if constexpr (std::is_reference_v<result> || !jh::concepts::tuple_like<result> ||
                              !std::is_move_constructible_v<result> ||
                              !std::is_nothrow_destructible_v<result>) return false;
                else if constexpr (std::tuple_size_v<std::remove_cvref_t<result>> != sizeof...(W)) return false;
                else return result_mode<result, WriteSet>(std::index_sequence<W...>{}) != 0;
            }
        }

        template<typename ReadSet, typename WriteSet, typename F>
        consteval bool valid_from_to() {
            if constexpr (!valid_box_set<ReadSet, false>() || !valid_box_set<WriteSet, true>()) return false;
            else return valid_from_to_indices<ReadSet, WriteSet, F>(
                    std::make_index_sequence<std::tuple_size_v<std::remove_cvref_t<ReadSet>>>{},
                    std::make_index_sequence<std::tuple_size_v<std::remove_cvref_t<WriteSet>>>{});
        }

        template<bool PointerMode, typename Box, typename Element>
        std::shared_ptr<void> prepared_state(const std::shared_ptr<void> &old, Element &&element) {
            using value = typename std::remove_cvref_t<Box>::value_type;
            if constexpr (PointerMode) {
                std::shared_ptr<const value> data = std::forward<Element>(element);
                if (!data) throw std::invalid_argument("occ_box: null transaction candidate");
                return transaction_access::make_state<Box>(old, std::move(data));
            } else {
                auto data = std::make_shared<value>(std::forward<Element>(element));
                return transaction_access::make_state<Box>(
                        old, std::shared_ptr<const value>(std::move(data)));
            }
        }

        template<typename ReadSet, typename WriteSet, typename F,
                 std::size_t... R, std::size_t... W>
        bool apply_from_to_once(ReadSet &&reads, WriteSet &&writes, F &&operation,
                                std::index_sequence<R...>, std::index_sequence<W...>) {
            constexpr auto capacity = sizeof...(R) + sizeof...(W);
            transaction_gate_guard<capacity> guard(
                    std::array<std::atomic<commit_gate> *, capacity>{
                            transaction_access::gate(get_box<R>(std::forward<ReadSet>(reads)))...,
                            transaction_access::gate(get_box<W>(std::forward<WriteSet>(writes)))...});
            if (!guard.acquire()) return false;

            std::array<std::shared_ptr<void>, capacity> snapshots{};
            capture_set(guard, std::forward<ReadSet>(reads), snapshots, std::index_sequence<R...>{});
            capture_set(guard, std::forward<WriteSet>(writes), snapshots, std::index_sequence<W...>{});

            auto result = std::invoke(std::forward<F>(operation),
                    transaction_access::data<box_at_t<ReadSet, R>>(
                            old_state(guard, get_box<R>(std::forward<ReadSet>(reads)), snapshots))...);
            using result_type = decltype(result);
            constexpr bool pointer_mode = result_mode<result_type, WriteSet>(std::index_sequence<W...>{}) == 2;
            std::array<std::shared_ptr<void>, sizeof...(W)> next{};
            ((next[W] = prepared_state<pointer_mode, box_at_t<WriteSet, W>>(
                    old_state(guard, get_box<W>(std::forward<WriteSet>(writes)), snapshots),
                    get<W>(std::move(result)))), ...);

            const bool valid = (transaction_access::validate(
                    get_box<W>(std::forward<WriteSet>(writes)),
                    old_state(guard, get_box<W>(std::forward<WriteSet>(writes)), snapshots)) && ...);
            if (!valid) throw std::logic_error("occ_box: State changed while transaction Gates are held");

            (transaction_access::epoch_add(get_box<W>(std::forward<WriteSet>(writes))), ...);
            if constexpr (pointer_mode) {
                (([&] {
                    if (!transaction_access::cas(get_box<W>(std::forward<WriteSet>(writes)),
                            old_state(guard, get_box<W>(std::forward<WriteSet>(writes)), snapshots),
                            next[W])) std::terminate();
                }()), ...);
            } else {
                (transaction_access::store(get_box<W>(std::forward<WriteSet>(writes)),
                                           std::move(next[W])), ...);
            }
            (transaction_access::epoch_add(get_box<W>(std::forward<WriteSet>(writes))), ...);
            if constexpr (!pointer_mode) guard.release();
            return true;
        }
    } // namespace detail

    /**
     * @brief Read one consistent snapshot across a nonempty tuple-like collection of MultiOperation boxes.
     * @tparam ReadSet Tuple-like collection of Box references or reference wrappers; const Boxes are accepted.
     * @tparam F Callable accepting the Box values as const references and returning an optional-storable object.
     * @param reads Read participants; repeated Box identities are allowed and share one snapshot.
     * @param operation Business computation invoked once only after all Gates are acquired.
     * @return The computed value, or <code>std::nullopt</code> if a Gate is busy.
     * @note Returned non-owning views may become invalid after the transaction releases its Gates.
     * @note Tuple-like <code>get&lt;I&gt;</code> on the read collection must be declared
     *       <code>noexcept</code>; otherwise constraints reject the call.
     * @note Each read-set index must identify the same Box throughout an attempt;
     *       changing its identity has undefined behavior.
     */
    template<typename ReadSet, typename F>
    requires (detail::readable_transaction<ReadSet, F>())
    auto read_from(ReadSet &&reads, F &&operation) {
        return detail::read_from_once(std::forward<ReadSet>(reads), std::forward<F>(operation),
                std::make_index_sequence<std::tuple_size_v<std::remove_cvref_t<ReadSet>>>{});
    }

    /**
     * @brief Retry a consistent multi-Box read a bounded number of times.
     * @tparam ReadSet Tuple-like collection of readable MultiOperation Boxes.
     * @tparam F Callable invoked at most once, after all Gates are acquired.
     * @tparam RetryHook Optional no-argument, void-returning callback invoked between failed attempts.
     * @param reads Read participants.
     * @param operation Business computation.
     * @param retries Maximum attempts; zero is treated as one.
     * @param retry_hook Optional callback invoked with no Gate held, never after the final attempt.
     * @return The computed value, or <code>std::nullopt</code> when every attempt meets a busy Gate.
     * @note The result must be an optional-storable non-reference object. Non-owning results
     *       do not keep the captured State alive after the transaction ends.
     * @note Tuple-like <code>get&lt;I&gt;</code> on the read collection must be declared
     *       <code>noexcept</code>; otherwise constraints reject the call.
     * @note Each read-set index must identify the same Box throughout an attempt;
     *       changing its identity has undefined behavior.
     */
    template<typename ReadSet, typename F, typename RetryHook = std::nullptr_t>
    requires (detail::readable_transaction<ReadSet, F>()) && detail::valid_retry_hook<RetryHook>
    auto try_read_from(ReadSet &&reads, F &&operation, std::uint16_t retries,
                       RetryHook &&retry_hook = nullptr) {
        const auto attempts = retries == 0 ? 1U : static_cast<unsigned int>(retries);
        for (unsigned int i = 0; i < attempts; ++i) {
            auto result = detail::read_from_once(std::forward<ReadSet>(reads), std::forward<F>(operation),
                    std::make_index_sequence<std::tuple_size_v<std::remove_cvref_t<ReadSet>>>{});
            if (result || i + 1 == attempts) return result;
            detail::run_retry_hook(retry_hook, [] {});
        }
        using result_type = decltype(detail::read_from_once(std::forward<ReadSet>(reads),
                std::forward<F>(operation),
                std::make_index_sequence<std::tuple_size_v<std::remove_cvref_t<ReadSet>>>{}));
        return result_type{};
    }

    /**
     * @brief Apply one consistent read-write transaction across nonempty tuple-like Box sets.
     * @tparam ReadSet Read participants; const Boxes and repeated Box identities are accepted.
     * @tparam WriteSet Mutable write participants; duplicate Box identities are rejected.
     * @tparam F One callable accepting the read values as const references and returning one
     *         non-reference tuple-like output element per write Box. Its result destructor
     *         must be non-throwing.
     * @param reads Read participants in callable argument order.
     * @param writes Write participants in result element order.
     * @param operation Business computation invoked once after every unique Gate is acquired.
     * @return <code>true</code> after all writes publish, <code>false</code> if a Gate is busy.
     * @throws std::invalid_argument For duplicate write targets or a null pointer output.
     * @throws std::logic_error If State changes while all transaction Gates are held.
     * @note Read and write sets may overlap; the shared Box uses one Gate and one old State.
     *       Outputs are wholly prepared before any publication Epoch becomes odd.
     * @note Tuple-like <code>get&lt;I&gt;</code> on the read, write, and result
     *       collections must be declared <code>noexcept</code> for the categories used.
     * @note Each read-set and write-set index must identify the same Box throughout an
     *       attempt; changing its identity has undefined behavior.
     */
    template<typename ReadSet, typename WriteSet, typename F>
    requires (detail::valid_from_to<ReadSet, WriteSet, F>())
    bool apply_from_to(ReadSet &&reads, WriteSet &&writes, F &&operation) {
        using read_indices = std::make_index_sequence<std::tuple_size_v<std::remove_cvref_t<ReadSet>>>;
        using write_indices = std::make_index_sequence<std::tuple_size_v<std::remove_cvref_t<WriteSet>>>;
        if (!detail::distinct_boxes(std::forward<WriteSet>(writes), write_indices{}))
            throw std::invalid_argument("occ_box: duplicate transaction write target");
        return detail::apply_from_to_once(std::forward<ReadSet>(reads),
                std::forward<WriteSet>(writes), std::forward<F>(operation),
                read_indices{}, write_indices{});
    }

    /**
     * @brief Retry a consistent multi-Box read-write transaction a bounded number of times.
     * @tparam ReadSet Nonempty tuple-like collection of readable MultiOperation Boxes.
     * @tparam WriteSet Nonempty tuple-like collection of mutable MultiOperation Boxes.
     * @tparam F One callable invoked at most once, after all Gates are acquired.
     *         Its tuple-like result must have a non-throwing destructor.
     * @tparam RetryHook Optional no-argument, void-returning callback.
     * @param reads Read participants.
     * @param writes Write participants.
     * @param operation Business computation.
     * @param retries Maximum attempts; zero is treated as one.
     * @param retry_hook Callback run between failed Gate attempts without holding any Gate.
     * @return <code>true</code> after all writes publish, <code>false</code> when all attempts meet a busy Gate.
     * @throws std::invalid_argument For duplicate write targets or a null pointer output.
     * @throws std::logic_error If State changes while all transaction Gates are held.
     * @note A failed Gate attempt does not invoke or consume the business Callable. Its
     *       exception propagates after a successful Gate acquisition and is not retried.
     * @note Tuple-like <code>get&lt;I&gt;</code> on the read, write, and result
     *       collections must be declared <code>noexcept</code> for the categories used.
     * @note Each read-set and write-set index must identify the same Box throughout an
     *       attempt; changing its identity has undefined behavior.
     */
    template<typename ReadSet, typename WriteSet, typename F, typename RetryHook = std::nullptr_t>
    requires (detail::valid_from_to<ReadSet, WriteSet, F>()) && detail::valid_retry_hook<RetryHook>
    bool try_apply_from_to(ReadSet &&reads, WriteSet &&writes, F &&operation,
                            std::uint16_t retries, RetryHook &&retry_hook = nullptr) {
        const auto attempts = retries == 0 ? 1U : static_cast<unsigned int>(retries);
        for (unsigned int i = 0; i < attempts; ++i) {
            if (apply_from_to(std::forward<ReadSet>(reads), std::forward<WriteSet>(writes),
                              std::forward<F>(operation))) return true;
            if (i + 1 < attempts) detail::run_retry_hook(retry_hook, [] {});
        }
        return false;
    }

} // namespace jh::conc
