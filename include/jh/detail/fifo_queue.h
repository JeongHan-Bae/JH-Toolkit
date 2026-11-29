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
 * @file fifo_queue.h
 * @brief Shared FIFO registration, handoff, and cancellation machinery.
 * @author JeongHan-Bae <a href="mailto:mastropseudo&#64;gmail.com">&lt;mastropseudo\@gmail.com&gt;</a>
 */

#pragma once

#include "jh/synchronous/fifo_admission.h"
#include <chrono>
#include <condition_variable>
#include <deque>
#include <exception>
#include <mutex>
#include <cstddef>

namespace jh::sync::detail {

    struct fifo_waiter {
        std::condition_variable cv;
        bool granted = false;
        fifo_waiter **slot = nullptr;
    };

    class fifo_queue {
    public:
        fifo_queue() = default;

        fifo_queue(const fifo_queue &) = delete;

        fifo_queue &operator=(const fifo_queue &) = delete;

        void lock() {
            fifo_waiter client;
            {
                auto admission_guard = admission_.guard();
                std::lock_guard queue_guard(queue_mutex_);
                if (!locked_) {
                    locked_ = true;
                    return;
                }
                enqueue(client);
            }
            auto queue_guard = lock_registered_waiter();
            try {
                client.cv.wait(queue_guard, [&] { return client.granted; });
            } catch (...) {
                if (!client.granted) *client.slot = nullptr;
                else {
                    queue_guard.unlock();
                    unlock();
                }
                throw;
            }
        }

        [[nodiscard]] bool try_lock() {
            auto admission_guard = admission_.try_guard();
            if (!admission_guard) return false;
            std::unique_lock queue_guard(queue_mutex_, std::try_to_lock);
            if (!queue_guard || locked_ || !queue_.empty()) return false;
            locked_ = true;
            return true;
        }

        template<typename Clock, typename Duration>
        [[nodiscard]] bool try_lock_until(const std::chrono::time_point<Clock, Duration> &deadline) {
            if (deadline <= Clock::now()) return try_lock();
            fifo_waiter client;
            {
                auto admission_guard = admission_.guard();
                std::lock_guard queue_guard(queue_mutex_);
                if (deadline <= Clock::now()) return false;
                if (!locked_) {
                    locked_ = true;
                    return true;
                }
                enqueue(client);
            }
            auto queue_guard = lock_registered_waiter();
            try {
                if (client.cv.wait_until(queue_guard, deadline, [&] { return client.granted; }))
                    return true;
            } catch (...) {
                if (!client.granted) *client.slot = nullptr;
                else {
                    queue_guard.unlock();
                    unlock();
                }
                throw;
            }
            *client.slot = nullptr;
            return false;
        }

        void unlock() noexcept {
            std::lock_guard queue_guard(queue_mutex_);
            while (!queue_.empty()) {
                fifo_waiter *next = queue_.front();
                queue_.pop_front();
                if (!next) continue;
                next->granted = true;
                next->cv.notify_one();
                return;
            }
            locked_ = false;
        }

        [[nodiscard]] std::size_t waiting_count() const {
            std::lock_guard queue_guard(queue_mutex_);
            std::size_t count = 0;
            for (const fifo_waiter *waiter : queue_)
                if (waiter) ++count;
            return count;
        }

    private:
        [[nodiscard]] std::unique_lock<std::mutex> lock_registered_waiter() noexcept {
            std::unique_lock queue_guard(queue_mutex_, std::defer_lock);
            try {
                queue_guard.lock();
            } catch (...) {
                // The queue still contains a pointer to this thread's stack waiter.
                std::terminate();
            }
            return queue_guard;
        }

        void enqueue(fifo_waiter &client) {
            queue_.push_back(&client);
            client.slot = &queue_.back();
        }

        fifo_admission admission_;
        mutable std::mutex queue_mutex_;
        std::deque<fifo_waiter *> queue_;
        bool locked_ = false;
    };

} // namespace jh::sync::detail
