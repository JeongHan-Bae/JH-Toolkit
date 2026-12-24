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
 * @file fifo_timed_mutex.h
 * @brief FIFO mutex with timed cancellation of queued requests.
 * @author JeongHan-Bae <a href="mailto:mastropseudo&#64;gmail.com">&lt;mastropseudo\@gmail.com&gt;</a>
 */

#pragma once

#include "jh/detail/fifo_queue.h"
#include "jh/detail/checked_arithmetic.h"
#include <chrono>
#include <cmath>
#include <limits>
#include <type_traits>

namespace jh::sync {

    /**
     * @brief Grants the lock in MCS admission order and permits timed cancellation.
     * @note The caller must own the lock when unlocking. Destroy this object
     * only after all ownership and calls using it have ended.
     */
    class fifo_timed_mutex final {
    public:
        /// @brief Constructs an unlocked timed FIFO mutex.
        fifo_timed_mutex() = default;

        fifo_timed_mutex(const fifo_timed_mutex &) = delete;

        fifo_timed_mutex &operator=(const fifo_timed_mutex &) = delete;

        fifo_timed_mutex(fifo_timed_mutex &&) = delete;

        fifo_timed_mutex &operator=(fifo_timed_mutex &&) = delete;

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

        /**
         * @brief Attempts ownership, timing the wait after FIFO registration.
         * @tparam Clock Clock used by the deadline.
         * @tparam Duration Deadline duration type.
         * @param deadline Absolute timeout for waiting; an immediately available
         * mutex can still be acquired after the deadline has passed.
         * @return Whether ownership was acquired.
         * @details
         * <p>If the deadline has passed at entry, this operation makes one
         * nonblocking <code>try_lock()</code> attempt, which may succeed.
         * Otherwise it acquires MCS admission and checks the deadline again
         * before granting a newly available business lock. If that check
         * observes expiry, it returns <code>false</code>.</p>
         * <p>Once registered in the FIFO queue, grant and timeout cancellation
         * are decided under the same queue mutex. A grant decided first returns
         * <code>true</code> even if the deadline has passed by the time the
         * waiter resumes. A cancellation decided first returns
         * <code>false</code>.</p>
         * @note Admission may delay return beyond the deadline; time can also
         * advance after the final deadline check.
         */
        template<typename Clock, typename Duration>
        [[nodiscard]] bool try_lock_until(const std::chrono::time_point<Clock, Duration> &deadline) {
            return queue_.try_lock_until(deadline);
        }

        /**
         * @brief Uses a relative deadline for queued waiting; nonpositive or NaN durations try immediately.
         * @tparam Rep Duration representation.
         * @tparam Period Duration period.
         * @param duration Maximum time to wait.
         * @return Whether ownership was acquired.
         * @note Positive durations use a steady-clock deadline. Durations
         * larger than the representable remaining time are capped at the
         * clock's maximum time point. Grant and cancellation follow the
         * <code>try_lock_until()</code> rules.
         */
        template<typename Rep, typename Period>
        [[nodiscard]] bool try_lock_for(const std::chrono::duration<Rep, Period> &duration) {
            using clock = std::chrono::steady_clock;
            if constexpr (std::is_floating_point_v<Rep>) {
                if (std::isnan(duration.count())) return try_lock();
            }
            if (duration <= duration.zero()) return try_lock();
            const auto now = clock::now();
            const auto remaining = clock::time_point::max() - now;
            using seconds = std::chrono::duration<long double>;
            const auto now_seconds = seconds(now.time_since_epoch()).count();
            const auto requested_seconds = seconds(duration).count();
            const auto max_seconds = seconds(clock::time_point::max().time_since_epoch()).count();
            if (!jh::detail::addition_lt(now_seconds, requested_seconds,
                                         std::numeric_limits<long double>::max(), max_seconds))
                return try_lock_until(clock::time_point::max());
            auto delta = std::chrono::duration_cast<clock::duration>(duration);
            if (delta <= clock::duration::zero()) delta = clock::duration{1};
            if (delta >= remaining) return try_lock_until(clock::time_point::max());
            return try_lock_until(now + delta);
        }

    private:
        detail::fifo_queue queue_;
    };

} // namespace jh::sync
