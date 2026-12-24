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
 * @file process_cond_var.h
 * @brief Cross-process condition variable primitive implemented via shared memory or named events.
 *
 * <h3>Overview</h3>
 * <p>
 * <code>jh::sync::ipc::process_cond_var</code> is an inter-process signaling primitive
 * modeled after <code>pthread_cond_t</code> / <code>std::condition_variable_any</code>.
 * It provides a minimal, globally visible synchronization point usable across processes,
 * implemented entirely via OS-named IPC mechanisms.
 * </p>
 *
 * <h3>Platform implementation</h3>
 * <ul>
 *   <li><b>POSIX (Linux / BSD / Darwin)</b>:
 *     <ul>
 *       <li>Backed by <code>shm_open</code> + <code>mmap</code> + <code>pthread_cond_t</code>.</li>
 *       <li>Condition and mutex objects are marked <code>PTHREAD_PROCESS_SHARED</code>.</li>
 *       <li>All processes share the same shared-memory segment; no privilege escalation required.</li>
 *     </ul>
 *   </li>
 *   <li><b>Windows / MSYS2</b>:
 *     <ul>
 *       <li>Backed by <code>CreateEventA</code> and <code>WaitForSingleObject</code>.</li>
 *       <li>Uses <code>Global&bsol;&bsol;</code> namespace for inter-process visibility.</li>
 *       <li>Creating <code>Global&bsol;&bsol;</code> named events can require
 *           elevated privilege under the Windows API permission model.</li>
 *     </ul>
 *   </li>
 * </ul>
 *
 * <h3>Platform scope</h3>
 * <p>The C++ API has the same shape on POSIX and Windows. The Windows notification
 * behavior is limited by the named-event API used here.</p>
 *
 * <h4>Notification semantics</h4>
 * <ul>
 *   <li><b>POSIX</b>: <code>notify_all(n)</code> signals up to <code>n</code> waiting processes
 *       (default 32). Exceeding waiters remain blocked until the next call.</li>
 *   <li><b>Windows</b>: there is no native multi-waiter broadcast.
 *       <code>notify_all()</code> simulates this behavior by setting the event for
 *       approximately 1 ms. The event does not report how many waiters wake
 *       during that interval, so a requested wake count is not guaranteed.</li>
 *   <li>For deterministic coordination across multiple listeners, users should
 *       layer a <code>process_counter</code> to implement precise wake control.</li>
 * </ul>
 *
 * <h3>Privilege requirement</h3>
 * <p>
 * On POSIX systems, <code>process_cond_var</code> requires no special privileges.
 * On Windows, creating the <code>Global&bsol;&bsol;</code> object can require
 * elevated privilege under the OS API permission model. The same concern
 * applies to <code>process_counter</code>.
 * </p>
 *
 * <h3>Design guarantees</h3>
 * <ul>
 *   <li><strong>Global visibility</strong>: all processes referencing the same name participate in the same wait-set.</li>
 *   <li><strong>Process-safe</strong>: internally protected by <code>pthread_mutex_t</code> or event handle.</li>
 *   <li><strong>Primitive-level abstraction</strong>: can be freely composed with other IPC primitives
 *       (<code>process_mutex</code>, <code>process_counter</code>) to form higher-level protocols.</li>
 *   <li><strong>Portable API</strong>: interface parity across POSIX and Windows, despite differing kernel behavior.</li>
 * </ul>
 *
 * <h3>Unlink semantics</h3>
 * <ul>
 *   <li><b>POSIX</b>: invokes <code>shm_unlink()</code> on the internal shared-memory segment.</li>
 *   <li><b>Windows</b>: no explicit unlink; event objects are destroyed when the last handle closes.</li>
 *   <li>As with other IPC primitives, the operation is idempotent &mdash; redundant calls are no-ops.</li>
 * </ul>
 *
 * <h4>Usage note</h4>
 * <p>
 * <code>process_cond_var</code> is an <strong>IPC primitive</strong>.
 * It does not guarantee fairness or broadcast consistency across all platforms.
 * Developers are encouraged to compose it with <code>process_mutex</code> or
 * <code>process_counter</code> when building higher-level coordination patterns.
 * </p>
 */

#pragma once

#include "jh/metax/t_str.h"
#include "jh/detail/checked_arithmetic.h"
#include "jh/macros/platform.h"
#include "jh/synchronous/ipc/process_mutex.h"
#include "jh/synchronous/ipc/ipc_limits.h"

#include <chrono>
#include <algorithm>
#include <cmath>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <string>

#if IS_WINDOWS
#include <windows.h>
#else

#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <cstring>
#include <pthread.h>

#endif // branches: Windows event and POSIX shared-memory condition-variable paths

namespace jh::sync::ipc {

    /**
     * @brief Cross-process condition variable primitive (POSIX / Win32).
     *
     * Provides a minimal inter-process signaling mechanism modeled after
     * <code>pthread_cond_t</code>. It allows processes to coordinate via named
     * OS-level synchronization objects (shared memory or named events).
     *
     * <h4>Design goals</h4>
     * <ul>
     *   <li>Safe across processes and threads.</li>
     *   <li>Consistent API between POSIX and Windows.</li>
     *   <li>Usable as a building block for higher-level IPC synchronization constructs.</li>
     * </ul>
     *
     * <h4>Platform behavior</h4>
     * <ul>
     *   <li><b>POSIX</b>:
     *     <ul>
     *       <li>Backed by <code>pthread_cond_t</code> and <code>pthread_mutex_t</code>
     *           stored in shared memory.</li>
     *       <li>Both are configured as <code>PTHREAD_PROCESS_SHARED</code>.</li>
     *     </ul>
     *   </li>
     *   <li><b>Windows</b>:
     *     <ul>
     *       <li>Backed by a named <code>Event</code> object in the
     *           <code>Global&bsol;&bsol;</code> namespace.</li>
     *       <li>Creation can require elevated privilege under the Windows API permission model.</li>
     *     </ul>
     *   </li>
     * </ul>
     *
     * <h4>Notification model</h4>
     * <ul>
     *   <li><b>POSIX</b>: <code>notify_all(n)</code> wakes up to <code>n</code> waiting
     *       processes (default 32).</li>
     *   <li><b>Windows</b>: lacks a true broadcast primitive; <code>notify_all()</code>
     *       simulates one by setting the event for approximately 1&nbsp;ms.</li>
     * </ul>
     *
     * <h4>Internal synchronization objects</h4>
     * <ul>
     *   <li><b>Condition mutex</b>: an internal <code>pthread_mutex_t</code> (POSIX only)
     *       protecting access to the condition variable state.</li>
     *   <li><b>Initialization mutex</b>: <code>process_mutex&lt;S&gt;</code> &mdash; ensures one-time
     *       initialization of the shared memory region and condition object attributes
     *       (<code>PTHREAD_PROCESS_SHARED</code> flags, <code>initialized</code> guard, etc.).</li>
     * </ul>
     *
     * <p>
     * The initialization mutex <code>process_mutex&lt;S&gt;</code> is automatically created
     * within the same namespace as the condition itself. If the user manually declares a
     * <code>process_mutex&lt;S&gt;</code> elsewhere, it will conflict with the internal
     * synchronization of <code>process_cond_var&lt;S&gt;</code>. Therefore, avoid defining
     * any <code>process_mutex</code> with the same template literal <code>S</code>.
     * </p>
     *
     * <h4>Privilege and unlink semantics</h4>
     * <ul>
     *   <li><b>POSIX</b>: supports explicit <code>unlink()</code>; removes both the shared
     *       condition object and the initialization lock.</li>
     *   <li><b>Windows</b>: no unlink; the event handle is released automatically when the
     *       last process closes it.</li>
     *   <li>Operations are idempotent; redundant unlink calls are safe.</li>
     * </ul>
     *
     * <h4>Usage notes</h4>
     * <ul>
     *   <li>Acts as a process-visible condition primitive; intended to be composed with
     *       <code>process_mutex</code> or <code>process_counter</code> for complex protocols.</li>
     *   <li>Semantics (especially broadcast fairness) are platform-dependent.</li>
     *   <li>Windows implementation provides approximate equivalence, not strict parity.</li>
     * </ul>
     */
    template<jh::meta::TStr S, bool HighPriv = false> requires (limits::valid_object_name<S, limits::max_name_length>())
    class process_cond_var final {
    private:
#if IS_WINDOWS
        static constexpr auto shm_name_  = jh::meta::TStr{"Global\\"} + S;
        HANDLE event_ = nullptr;
#else
        static constexpr auto shm_name_ = jh::meta::TStr{"/"} + S;
        static constexpr mode_t shm_mode = JH_PROCESS_MUTEX_SHARED ? 0666 : 0644;

        struct cond_data final {
            bool initialized;
            pthread_mutex_t mutex;
            pthread_cond_t cond;
        };

        class scoped_fd final {
            int fd_;

        public:
            explicit scoped_fd(const int fd) noexcept : fd_(fd) {}
            scoped_fd(const scoped_fd &) = delete;
            scoped_fd &operator=(const scoped_fd &) = delete;

            ~scoped_fd() noexcept { close(); }

            [[nodiscard]] int get() const noexcept { return fd_; }

            void close() noexcept {
                if (fd_ < 0) return;
                const int owned_fd = fd_;
                fd_ = -1;
                ::close(owned_fd);
            }
        };

        cond_data *data_ = nullptr;
#endif // branches: Windows event and POSIX shared-memory condition-variable paths

#if IS_WINDOWS
        static constexpr DWORD max_timeout_ms_ = 0xFFFFFFFEu;

        template<typename Clock, typename Duration>
        static long double deadline_remaining_seconds(
                const std::chrono::time_point<Clock, Duration> &tp) noexcept {
            const long double deadline_seconds =
                    std::chrono::duration<long double>{tp.time_since_epoch()}.count();
            const long double now_seconds =
                    std::chrono::duration<long double>{Clock::now().time_since_epoch()}.count();
            return deadline_seconds - now_seconds;
        }

        template<typename Clock, typename Duration>
        static DWORD timeout_chunk(const std::chrono::time_point<Clock, Duration> &tp) noexcept {
            const long double remaining_seconds = deadline_remaining_seconds(tp);
            if (!(remaining_seconds > 0.0L)) return 0;
            const long double remaining_ms = remaining_seconds * 1000.0L;
            if (!jh::detail::addition_le(0.0L, remaining_ms,
                                         std::numeric_limits<long double>::max(),
                                         static_cast<long double>(max_timeout_ms_)))
                return max_timeout_ms_;
            const long double rounded_ms = std::ceil(remaining_ms);
            if (rounded_ms >= static_cast<long double>(max_timeout_ms_)) return max_timeout_ms_;
            return static_cast<DWORD>(std::max(1.0L, rounded_ms));
        }
#else
        template<typename Clock, typename Duration>
        static timespec deadline_to_timespec(
                const std::chrono::time_point<Clock, Duration> &tp) noexcept {
            using system_clock = std::chrono::system_clock;
            const long double remaining_seconds =
                    std::chrono::duration<long double>{tp.time_since_epoch()}.count() -
                    std::chrono::duration<long double>{Clock::now().time_since_epoch()}.count();
            const long double now_seconds =
                    std::chrono::duration<long double>{system_clock::now().time_since_epoch()}.count();
            const long double system_max_seconds =
                    std::chrono::duration<long double>{system_clock::time_point::max().time_since_epoch()}.count();
            const long double time_t_max_seconds =
                    static_cast<long double>(std::numeric_limits<time_t>::max());
            const long double max_deadline_seconds = std::min(system_max_seconds, time_t_max_seconds);
            long double deadline_seconds = now_seconds;
            if (remaining_seconds > 0.0L) {
                if (jh::detail::addition_le(now_seconds, remaining_seconds,
                                            std::numeric_limits<long double>::max(),
                                            max_deadline_seconds))
                    deadline_seconds = now_seconds + remaining_seconds;
                else
                    deadline_seconds = max_deadline_seconds;
            }

            timespec ts{};
            const long double whole_seconds = std::floor(deadline_seconds);
            const long double time_t_min_seconds =
                    static_cast<long double>(std::numeric_limits<time_t>::lowest());
            if (whole_seconds < time_t_min_seconds) {
                ts.tv_sec = std::numeric_limits<time_t>::lowest();
            } else if (whole_seconds >= time_t_max_seconds) {
                ts.tv_sec = std::numeric_limits<time_t>::max();
            } else {
                ts.tv_sec = static_cast<time_t>(whole_seconds);
                long double nanoseconds = std::ceil((deadline_seconds - whole_seconds) * 1'000'000'000.0L);
                if (nanoseconds >= 1'000'000'000.0L) {
                    if (ts.tv_sec < std::numeric_limits<time_t>::max()) {
                        ++ts.tv_sec;
                        nanoseconds = 0.0L;
                    } else {
                        nanoseconds = 999'999'999.0L;
                    }
                }
                ts.tv_nsec = static_cast<long>(nanoseconds);
            }
            return ts;
        }
#endif // branches: Windows deadline chunking and POSIX timespec conversion

        process_cond_var() {
#if IS_WINDOWS
            event_ = ::CreateEventA(
                nullptr,
                TRUE,
                FALSE,
                shm_name_.val());
            if (!event_)
                throw std::runtime_error("process_cond_var: CreateEventA failed (errno=" +
                                         std::to_string(::GetLastError()) + ")");
#else
            // 1. open shared memory
            const int fd = ::shm_open(shm_name_.val(), O_CREAT | O_RDWR, shm_mode);
            if (fd == -1)
                throw std::runtime_error("process_cond_var: shm_open failed (errno=" + std::to_string(errno) + ")");
            scoped_fd fd_guard{fd};

            // 2. global init guard
            auto &init_guard = process_mutex<S>::instance();
            std::lock_guard lock(init_guard);

            // 3. ensure size
            struct stat st{};
            if (::fstat(fd_guard.get(), &st) == -1)
                throw std::runtime_error("process_cond_var: fstat failed (errno=" + std::to_string(errno) + ")");
            if (st.st_size < 0 || (static_cast<std::size_t>(st.st_size) < sizeof(cond_data)))
                if (::ftruncate(fd_guard.get(), sizeof(cond_data)) == -1)
                    throw std::runtime_error(
                            "process_cond_var: ftruncate failed (errno=" + std::to_string(errno) + ")");

            // 4. mmap
            void *ptr = ::mmap(nullptr, sizeof(cond_data), PROT_READ | PROT_WRITE, MAP_SHARED, fd_guard.get(), 0);
            if (ptr == MAP_FAILED)
                throw std::runtime_error("process_cond_var: mmap failed (errno=" + std::to_string(errno) + ")");
            data_ = static_cast<cond_data *>(ptr);
            fd_guard.close();

            // 5. initialize once
            if (!data_->initialized) {
                pthread_mutexattr_t mattr;
                pthread_condattr_t cattr;

                pthread_mutexattr_init(&mattr);
                pthread_mutexattr_setpshared(&mattr, PTHREAD_PROCESS_SHARED);

                pthread_condattr_init(&cattr);
                pthread_condattr_setpshared(&cattr, PTHREAD_PROCESS_SHARED);

                pthread_mutex_init(&data_->mutex, &mattr);
                pthread_cond_init(&data_->cond, &cattr);
                data_->initialized = true;

                pthread_mutexattr_destroy(&mattr);
                pthread_condattr_destroy(&cattr);
            }
#endif // branches: Windows event and POSIX shared-memory condition-variable paths
        }

        ~process_cond_var() noexcept {
#if IS_WINDOWS
            if (event_) ::CloseHandle(event_);
#else
            if (data_) ::munmap(data_, sizeof(cond_data));
#endif // branches: Windows event and POSIX shared-memory condition-variable paths
        }

    public:
        /// @brief Returns the process-wide condition variable instance.
        static process_cond_var &instance() {
            static process_cond_var inst;
            return inst;
        }

        process_cond_var(const process_cond_var &) = delete;

        process_cond_var &operator=(const process_cond_var &) = delete;

        /**
         * @brief Wait until a signal or broadcast occurs.
         *
         * <h4>Semantics</h4>
         * Blocks the current process until another participant calls
         * <code>notify_one()</code> or <code>notify_all()</code>.
         * Spurious wakeups may occur.
         */
        void wait_signal() noexcept {
#if IS_WINDOWS
            ::WaitForSingleObject(event_, INFINITE);
            // auto-reset manually
            ::ResetEvent(event_);
#else
            pthread_mutex_lock(&data_->mutex);
            pthread_cond_wait(&data_->cond, &data_->mutex);
            pthread_mutex_unlock(&data_->mutex);
#endif // branches: Windows event and POSIX shared-memory condition-variable paths
        }

        /**
         * @brief Wait until signaled or a timeout expires.
         *
         * <h4>Semantics</h4>
         * Suspends execution until the specified absolute time point
         * or until another process issues a notification.
         * Windows divides deadlines longer than one Win32 timeout into
         * successive waits and returns only after notification or the absolute
         * deadline. POSIX deadlines are bounded to the representable
         * <code>system_clock</code>/<code>time_t</code> range before conversion.
         *
         * @tparam Clock    Clock type used to measure time (e.g. <code>std::chrono::steady_clock</code>).
         * @tparam Duration Duration type representing the time resolution.
         * @param tp Absolute time point until which the caller should wait.
         *
         * @return <code>true</code> if signaled before timeout, otherwise <code>false</code>.
         * @details Windows intermediate chunk timeouts continue waiting while the absolute deadline remains in the future.
         */
        template<typename Clock, typename Duration>
        bool wait_until(const std::chrono::time_point<Clock, Duration> &tp) noexcept {
#if IS_WINDOWS
            while (true) {
                const DWORD result = ::WaitForSingleObject(event_, timeout_chunk(tp));
                if (result == WAIT_OBJECT_0) {
                    ::ResetEvent(event_);
                    return true;
                }
                if (result != WAIT_TIMEOUT || !(deadline_remaining_seconds(tp) > 0.0L)) return false;
            }
#else
            const timespec ts = deadline_to_timespec(tp);

            pthread_mutex_lock(&data_->mutex);
            int rc = pthread_cond_timedwait(&data_->cond, &data_->mutex, &ts);
            pthread_mutex_unlock(&data_->mutex);
            return (rc == 0);
#endif // branches: Windows event and POSIX shared-memory condition-variable paths
        }

        /**
         * @brief Wait with a lock that protects the condition predicate.
         *
         * The lock is released atomically with entering the wait and reacquired
         * before this function returns. Callers should update the predicate and
         * notify while holding the same lock to prevent missed notifications.
         *
         * @tparam Lock Lockable type managed by <code>std::unique_lock</code>.
         * @tparam Clock Clock type used by the absolute deadline.
         * @tparam Duration Duration type used by the absolute deadline.
         * @param lock An owning lock protecting the condition predicate.
         * @param tp Absolute time point until which the caller should wait.
         * @return <code>true</code> if signaled before timeout, otherwise <code>false</code>.
         * @throw std::runtime_error If reacquiring the associated process mutex fails.
         */
        template<typename Lock, typename Clock, typename Duration>
        bool wait_until(
            std::unique_lock<Lock> &lock,
            const std::chrono::time_point<Clock, Duration> &tp
        ) {
#if IS_WINDOWS
            while (true) {
                const DWORD timeout = timeout_chunk(tp);
                lock.unlock();
                const DWORD result = ::WaitForSingleObject(event_, timeout);
                const bool signaled = result == WAIT_OBJECT_0;
                if (signaled) ::ResetEvent(event_);
                lock.lock();
                if (signaled) return true;
                if (result != WAIT_TIMEOUT || !(deadline_remaining_seconds(tp) > 0.0L)) return false;
            }
#else
            const timespec ts = deadline_to_timespec(tp);

            pthread_mutex_lock(&data_->mutex);
            lock.unlock();
            const int rc = pthread_cond_timedwait(&data_->cond, &data_->mutex, &ts);
            pthread_mutex_unlock(&data_->mutex);
            lock.lock();
            return rc == 0;
#endif // branches: Windows event and POSIX shared-memory condition-variable paths
        }

        /**
         * @brief Wait while a predicate remains true.
         * @tparam Predicate Callable checked under the condition mutex on POSIX.
         * @param predicate Condition that requires waiting while true.
         *
         * The notifier acquires the same condition mutex before signaling, so
         * a predicate change cannot be lost between its check and the wait.
         * The predicate must read shared state through its own valid synchronization,
         * and the notifier must update that state before calling <code>notify_one()</code>.
         * @throws std::runtime_error If the OS wait operation fails.
         */
        template<typename Predicate>
        void wait_while(Predicate &&predicate) {
#if IS_WINDOWS
            while (predicate()) {
                const DWORD result = ::WaitForSingleObject(event_, INFINITE);
                if (result != WAIT_OBJECT_0)
                    throw std::runtime_error("process_cond_var: WaitForSingleObject failed");
                ::ResetEvent(event_);
            }
#else
            if (pthread_mutex_lock(&data_->mutex) != 0)
                throw std::runtime_error("process_cond_var: pthread_mutex_lock failed");
            try {
                while (predicate()) {
                    if (pthread_cond_wait(&data_->cond, &data_->mutex) != 0)
                        throw std::runtime_error("process_cond_var: pthread_cond_wait failed");
                }
            } catch (...) {
                pthread_mutex_unlock(&data_->mutex);
                throw;
            }
            if (pthread_mutex_unlock(&data_->mutex) != 0)
                throw std::runtime_error("process_cond_var: pthread_mutex_unlock failed");
#endif // branches: Windows event and POSIX shared-memory condition-variable paths
        }

        /**
         * @brief Wait while a predicate remains true, up to an absolute deadline.
         * @tparam Predicate Callable checked under the condition mutex on POSIX.
         * @tparam Clock Deadline clock type.
         * @tparam Duration Deadline duration type.
         * @param predicate Condition that requires waiting while true.
         * @param tp Deadline for the wait.
         * @return Whether the predicate became false by the deadline.
         * @throws std::runtime_error If the OS wait operation fails.
         * @details Windows intermediate chunk timeouts recheck the predicate and continue while the absolute deadline remains in the future.
         * @note The predicate must read synchronized shared state. Update that
         *       state before notification.
         */
        template<typename Predicate, typename Clock, typename Duration>
        bool wait_while_until(Predicate &&predicate,
                              const std::chrono::time_point<Clock, Duration> &tp) {
#if IS_WINDOWS
            while (predicate()) {
                const DWORD timeout = timeout_chunk(tp);
                const DWORD result = ::WaitForSingleObject(event_, timeout);
                if (result == WAIT_TIMEOUT) {
                    if (!(deadline_remaining_seconds(tp) > 0.0L)) return !predicate();
                    continue;
                }
                if (result != WAIT_OBJECT_0)
                    throw std::runtime_error("process_cond_var: WaitForSingleObject failed");
                ::ResetEvent(event_);
            }
            return true;
#else
            const timespec ts = deadline_to_timespec(tp);

            if (pthread_mutex_lock(&data_->mutex) != 0)
                throw std::runtime_error("process_cond_var: pthread_mutex_lock failed");
            bool ready = true;
            try {
                while (predicate()) {
                    const int result = pthread_cond_timedwait(&data_->cond, &data_->mutex, &ts);
                    if (result == ETIMEDOUT) {
                        ready = !predicate();
                        break;
                    }
                    if (result != 0)
                        throw std::runtime_error("process_cond_var: pthread_cond_timedwait failed");
                }
            } catch (...) {
                pthread_mutex_unlock(&data_->mutex);
                throw;
            }
            if (pthread_mutex_unlock(&data_->mutex) != 0)
                throw std::runtime_error("process_cond_var: pthread_mutex_unlock failed");
            return ready;
#endif // branches: Windows event and POSIX shared-memory condition-variable paths
        }

        /**
         * @brief Wake a single waiting process.
         *
         * <h4>Semantics</h4>
         * Releases exactly one participant blocked in <code>wait_signal()</code>
         * or <code>wait_until()</code>.
         */
        void notify_one() noexcept {
#if IS_WINDOWS
            ::SetEvent(event_);
#else
            pthread_mutex_lock(&data_->mutex);
            pthread_cond_signal(&data_->cond);
            pthread_mutex_unlock(&data_->mutex);
#endif // branches: Windows event and POSIX shared-memory condition-variable paths
        }

#if IS_WINDOWS
        /**
         * @brief Wake multiple waiting processes (Windows implementation).
         *
         * <h4>Semantics</h4>
         * Simulates broadcast by setting the named event for ~1&nbsp;ms,
         * allowing multiple waiting participants to resume.
         * This is an engineering approximation &mdash; not a guaranteed broadcast.
         */
        void notify_all(int) noexcept {
            ::SetEvent(event_);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            ::ResetEvent(event_);
        }

        /**
         * @brief Equivalent to <code>notify_all(32)</code>.
         *
         * <h4>Semantics</h4>
         * Maintains API parity with POSIX; count argument is ignored.
         */
        void notify_all() noexcept {
            notify_all(32);
        }
#else

        /**
         * @brief Wake multiple waiting processes (POSIX implementation).
         *
         * <h4>Semantics</h4>
         * Signals up to <code>count</code> waiting participants
         * (<code>pthread_cond_signal</code> loop, default 32).
         * Exceeding waiters remain blocked until the next call.
         *
         * @param count Number of waiting processes to wake (default 32).
         */
        void notify_all(int count = 32) noexcept {
            pthread_mutex_lock(&data_->mutex);
            for (int i = 0; i < count; ++i)
                pthread_cond_signal(&data_->cond);
            pthread_mutex_unlock(&data_->mutex);
        }

#endif // branches: Windows event and POSIX shared-memory condition-variable paths

        /**
         * @brief Remove the condition variable's shared-memory backing (POSIX only).
         *
         * <h4>Semantics</h4>
         * <ul>
         *   <li>Invokes <code>shm_unlink()</code> for the condition segment
         *       (<code>"/"&nbsp;+&nbsp;S</code>), removing the shared memory region.</li>
         *   <li>Also unlinks the associated <code>process_mutex&lt;S&gt;</code>
         *       used for one-time initialization.</li>
         *   <li>Silently ignores <code>ENOENT</code> if the object does not exist.</li>
         *   <li>Throws <code>std::runtime_error</code> for other unlink failures.</li>
         * </ul>
         *
         * <h4>Additional cleanup</h4>
         * <p>
         * The <code>process_cond_var</code> internally creates a helper mutex
         * (<code>process_mutex&lt;S&gt;</code>) for initialization coordination.
         * When <code>unlink()</code> is called, both the shared-memory segment and
         * this mutex are unlinked to prevent stale IPC objects from persisting.
         * </p>
         *
         * <h4>Idempotency</h4>
         * <p>
         * The operation is safe to call multiple times. Once all processes close
         * their mappings, the system automatically reclaims the resources.
         * </p>
         *
         * <h4>Windows</h4>
         * <p>
         * Windows does not support explicit unlink for named event handles.
         * They are destroyed automatically when the final handle is closed.
         * </p>
         */
        static void unlink() requires(HighPriv) {
#if IS_WINDOWS
            // no unlink semantics on Windows
#else
            if (::shm_unlink(shm_name_.val()) == -1 && errno != ENOENT)
                throw std::runtime_error(
                        "shm_unlink failed for " + std::string{shm_name_.val()} +
                        " (errno=" + std::to_string(errno) + ")");
            process_mutex<S, HighPriv>::unlink();
#endif // branches: Windows no-op and POSIX condition-variable unlink
        }

        /// Disabled if HighPriv == false. Non-privileged variants cannot call unlink().
        static void unlink() requires(!HighPriv) = delete;
    };

} // namespace jh::sync::ipc
