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
 * @file fifo_mutex.h
 * @brief Mutex with MCS ordered FIFO handoff.
 * @author JeongHan-Bae <a href="mailto:mastropseudo&#64;gmail.com">&lt;mastropseudo\@gmail.com&gt;</a>
 */

#pragma once

#include "jh/detail/fifo_queue.h"

namespace jh::sync {

    /**
     * @brief Grants the lock in MCS admission order to registered waiters.
     * @note The caller must own the lock when unlocking. Destroy this object
     * only after all ownership and calls using it have ended.
     */
    class fifo_mutex final {
    public:
        /// @brief Constructs an unlocked FIFO mutex.
        fifo_mutex() = default;

        fifo_mutex(const fifo_mutex &) = delete;

        fifo_mutex &operator=(const fifo_mutex &) = delete;

        fifo_mutex(fifo_mutex &&) = delete;

        fifo_mutex &operator=(fifo_mutex &&) = delete;

        /// @brief Waits until this thread owns the mutex.
        void lock() { queue_.lock(); }

        /// @brief Attempts acquisition without waiting for admission or queue access.
        [[nodiscard]] bool try_lock() { return queue_.try_lock(); }

        /**
         * @brief Hands ownership to the oldest live waiter or makes the mutex available.
         * @note Failure to acquire the internal queue mutex terminates because
         * this operation is <code>noexcept</code>.
         */
        void unlock() noexcept { queue_.unlock(); }

        /// @brief Returns a snapshot of live requests waiting for this mutex.
        [[nodiscard]] std::size_t waiting_count() const { return queue_.waiting_count(); }

    private:
        detail::fifo_queue queue_;
    };

} // namespace jh::sync
