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
 * @file fifo_admission.h
 * @brief MCS ordered admission for short registration sections.
 * @author JeongHan-Bae <a href="mailto:mastropseudo&#64;gmail.com">&lt;mastropseudo\@gmail.com&gt;</a>
 *
 * <h3>Observable FIFO admission order</h3>
 * <p>A regular <code>std::mutex</code> orders its synchronization operations,
 * but does not expose an ordering of waiting requests or promise that
 * ownership follows request order. In contrast, C++20 gives operations
 * modifying the same atomic object a modification order that this
 * implementation can use to establish an admission order.</p>
 *
 * <p>For a blocking request, MCS admission atomically exchanges its node
 * into <code>tail_</code>. The value returned by
 * <code>tail_.exchange()</code> identifies its predecessor. That returned
 * address is used to link predecessor and successor; each predecessor grants
 * admission only to its linked successor. Successful
 * <code>try_guard()</code> instead changes an empty tail with
 * compare-exchange and cannot bypass an existing chain.</p>
 *
 * <p><b>Atomic modification order determines admission order; the MCS
 * handoff protocol enforces that order.</b> FIFO refers to the linearization
 * order of atomic enqueue operations, not the physical time at which threads
 * entered <code>guard()</code>.</p>
 *
 * <p>Each MCS node uses C++20 binary semaphores to signal predecessor linkage
 * and admission grant. Semaphore release and acquire allow the node owner to
 * finish the handoff before destroying its embedded node.</p>
 */

#pragma once

#include <atomic>
#include <semaphore>

namespace jh::sync {

    /**
     * @brief Orders short admission sections by the atomic tail modification order.
     *
     * @note Under this API's contract, destroying this object while a Guard
     * or call using it remains active is undefined behavior.
     * @note A standard semaphore may report a system error. Admission and
     * Guard destruction are <code>noexcept</code>; such a failure terminates
     * the process rather than unwinding a linked MCS node.
     */
    class fifo_admission final {
        struct node {
            std::atomic<node *> next{nullptr};
            std::binary_semaphore linked{0};
            std::binary_semaphore granted{0};
        };

    public:
        /// @brief Non-movable RAII ownership of one MCS admission position.
        class guard_type final {
            friend class fifo_admission;

        public:
            guard_type(const guard_type &) = delete;

            guard_type &operator=(const guard_type &) = delete;

            guard_type(guard_type &&) = delete;

            guard_type &operator=(guard_type &&) = delete;

            /// @brief Releases admission, granting it to the successor when present.
            ~guard_type() noexcept {
                if (!owner_) return;
                node *successor = node_.next.load(std::memory_order_acquire);
                if (!successor) {
                    node *expected = &node_;
                    if (owner_->tail_.compare_exchange_strong(expected, nullptr,
                                                              std::memory_order_acq_rel,
                                                              std::memory_order_acquire))
                        return;
                }
                // The successor's release must finish before this node is destroyed.
                node_.linked.acquire();
                successor = node_.next.load(std::memory_order_acquire);
                successor->granted.release();
            }

            /// @brief Reports whether this guard owns admission.
            [[nodiscard]] explicit operator bool() const noexcept { return owner_ != nullptr; }

        private:
            explicit guard_type(fifo_admission &owner, bool try_only) noexcept {
                if (try_only) {
                    node *expected = nullptr;
                    if (owner.tail_.compare_exchange_strong(expected, &node_,
                                                            std::memory_order_acq_rel,
                                                            std::memory_order_relaxed))
                        owner_ = &owner;
                    return;
                }
                node *predecessor = owner.tail_.exchange(&node_, std::memory_order_acq_rel);
                owner_ = &owner;
                if (predecessor) {
                    predecessor->next.store(&node_, std::memory_order_release);
                    predecessor->linked.release();
                    node_.granted.acquire();
                }
            }

            fifo_admission *owner_ = nullptr;
            node node_;
        };

        /// @brief Constructs an empty admission gate.
        fifo_admission() noexcept = default;

        fifo_admission(const fifo_admission &) = delete;

        fifo_admission &operator=(const fifo_admission &) = delete;

        fifo_admission(fifo_admission &&) = delete;

        fifo_admission &operator=(fifo_admission &&) = delete;

        /**
         * @brief Waits for the next MCS admission position.
         * @note Initialize a local Guard directly from the returned prvalue.
         */
        [[nodiscard]] guard_type guard() noexcept { return guard_type(*this, false); }

        /// @brief Attempts admission immediately; returns an empty guard on failure.
        [[nodiscard]] guard_type try_guard() noexcept { return guard_type(*this, true); }

    private:
        std::atomic<node *> tail_{nullptr};
    };

} // namespace jh::sync
