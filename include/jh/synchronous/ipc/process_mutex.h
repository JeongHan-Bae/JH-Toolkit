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
 * @file process_mutex.h
 * @brief Cross-platform process-wide named mutex with timed try_lock.
 *
 * <h3>Overview</h3>
 * <p>
 * <code>jh::sync::ipc::process_mutex</code> is a cross-platform, process-wide synchronization primitive
 * identified by a <strong>compile-time string literal</strong>. Each unique literal corresponds to a unique
 * OS-level named semaphore.
 * </p>
 *
 * <h3>Implementation</h3>
 * <ol>
 *   <li><strong>POSIX (Linux &amp; generic UNIX)</strong>:
 *       created/opened via <code>sem_open</code>, synchronized with <code>sem_wait</code>, <code>sem_post</code>.
 *       <ul>
 *         <li>POSIX + Realtime Extension (e.g. Linux/glibc):
 *             timed waiting via <strong>POSIX.1b</strong> API <code>sem_timedwait</code>.</li>
 *         <li>Pure POSIX platforms (e.g. Darwin/macOS, some BSDs):
 *             the SDK does not declare <code>sem_timedwait</code>. Timed waiting is emulated with
 *             <strong>sem_trywait + exponential backoff sleep</strong> to approximate semantics.</li>
 *       </ul>
 *   </li>
 *   <li><strong>Windows / MSYS2</strong>:
 *       implemented via Win32 API (<code>CreateSemaphore</code>, <code>WaitForSingleObject</code>,
 *       <code>ReleaseSemaphore</code>).</li>
 * </ol>
 *
 * <h3>Naming rules</h3>
 * <ul>
 *   <li>Allowed characters: <code>[A-Za-z0-9_.-]</code>.</li>
 *   <li>No leading slash (<code>'/'</code>); it is automatically added when required
 *       by the underlying platform namespace.</li>
 *   <li>Name length limits are <strong>platform-specific</strong>:
 *     <ul>
 *       <li><b>FreeBSD / Darwin (macOS)</b>: maximum base name length = <b>30</b>
 *           (POSIX limit is 31 bytes including the leading '/').</li>
 *       <li><b>Linux / Windows / WASM</b>: extended portable limit = <b>128</b>.</li>
 *     </ul>
 *     The limit is automatically enforced at <em>compile time</em> by
 *     <code>jh::sync::ipc::limits::valid_object_name</code>.
 *   </li>
 *   <li>Prefixes are applied automatically:
 *     <ul>
 *       <li><b>POSIX</b>: <code>"/"</code> is prepended internally (per POSIX naming convention).</li>
 *       <li><b>Windows</b>:
 *         <ul>
 *           <li>C++ literal name: <code>"Local&bsol;&bsol;name"</code></li>
 *           <li>Runtime Win32 object: <code>Local&bsol;name</code></li>
 *         </ul>
 *       </li>
 *     </ul>
 *   </li>
 * </ul>
 * <p>
 * Because the name is a <strong>compile-time constant</strong>,
 * invalid or overly long identifiers produce a <strong>compile-time error</strong>,
 * ensuring deterministic and portable IPC behavior across all supported platforms.
 * </p>
 *
 * <h3>unlink semantics</h3>
 * <ul>
 *   <li><strong>POSIX (Linux &amp; UNIX)</strong>:
 *       <ul>
 *         <li><code>sem_unlink()</code> removes the name from the namespace immediately,
 *             but does <strong>not</strong> destroy existing semaphore objects.</li>
 *         <li>Any process that already opened the semaphore can continue using it.</li>
 *         <li>The actual semaphore is destroyed only after all processes close their descriptors
 *             via <code>sem_close()</code>.</li>
 *         <li>A later <code>sem_open()</code> with <code>O_CREAT</code> may create
 *             a new semaphore under that name while earlier handles still refer
 *             to the old object.</li>
 *       </ul>
 *   </li>
 *   <li><strong>Windows / MSYS2</strong>:
 *       no <code>unlink()</code> concept. Named semaphores persist while any process holds an open handle and
 *       are destroyed automatically once the last handle closes.</li>
 * </ul>
 *
 * <h4>Permissions policy (POSIX only)</h4>
 * <ul>
 *   <li>Semaphore permission bits control which users can <strong>open</strong> or <strong>unlink</strong>
 *       the semaphore name.</li>
 *   <li>This library enforces a simple policy:
 *     <ul>
 *       <li>If <code>JH_PROCESS_MUTEX_SHARED</code> is <strong>false</strong> (default):
 *           the mode is <code>0644</code> (only the creating user can unlink; others can open read-only).</li>
 *       <li>If <code>JH_PROCESS_MUTEX_SHARED</code> is <strong>true</strong>:
 *           the mode is <code>0666</code> (any user can open and unlink).</li>
 *     </ul>
 *   </li>
 *   <li>This affects only the <em>namespace</em> (open/unlink); locking semantics are unaffected.</li>
 *   <li>On Windows, <code>mode_t</code> does not exist; access control is managed internally
 *       by the Win32 API and is unaffected by this policy.</li>
 * </ul>
 *
 * <h3>Standards note</h3>
 * <ul>
 *   <li><code>sem_open</code>, <code>sem_wait</code>, <code>sem_post</code>, <code>sem_unlink</code> are
 *       part of the <strong>POSIX base standard</strong>.</li>
 *   <li><code>sem_timedwait</code> belongs to the <strong>POSIX Realtime Extension (POSIX.1b)</strong>.
 *       Linux/glibc exposes it widely. On pure POSIX systems (Darwin, BSD), it is not available, so
 *       this library emulates timed waits via backoff loop.</li>
 * </ul>
 */

#pragma once

#ifndef JH_PROCESS_MUTEX_SHARED
#define JH_PROCESS_MUTEX_SHARED false
#endif // guard: default process-mutex sharing policy

#include "jh/metax/t_str.h"
#include "jh/macros/platform.h"
#include "jh/synchronous/ipc/ipc_limits.h"

#include <algorithm>  // for std::min
#include <string>
#include <stdexcept>
#include <chrono>
#include <cstdint>
#include <thread>

#if IS_WINDOWS
#include <windows.h>
#else

#include <semaphore.h>
#include <fcntl.h>
#include <cerrno>

#endif // branches: Windows and POSIX semaphore implementations

#if !IS_WINDOWS

#include <sys/stat.h>

namespace jh::sync::ipc::detail {
    static constexpr mode_t process_mutex_permissions =
            JH_PROCESS_MUTEX_SHARED ? static_cast<mode_t>(0666) : static_cast<mode_t>(0644);
} // namespace jh::sync::ipc::detail
#endif // guard: POSIX semaphore helper definitions


namespace jh::sync::ipc {

    /**
     * @brief Cross-platform named process-wide mutex primitive.
     *
     * <h4>Overview</h4>
     * <p>
     * <code>jh::sync::ipc::process_mutex</code> is a low-level inter-process synchronization
     * primitive that mirrors the behavior of <code>std::timed_mutex</code>, extended to
     * operate across process boundaries via OS-level named semaphores.
     * Each unique template literal <code>S</code> defines a globally visible named mutex.
     * </p>
     *
     * <h4>Semantic model</h4>
     * <ul>
     *   <li>Acts as an <strong>IPC primitive</strong> &mdash; not a composition of higher-level constructs.</li>
     *   <li>Provides the same contract as <code>std::timed_mutex</code>:
     *     <ul>
     *       <li>Exclusive ownership semantics (single holder at a time).</li>
     *       <li>Non-recursive &mdash; attempting to lock twice without unlocking causes deadlock.</li>
     *       <li>Unlocking without ownership or multiple consecutive unlocks is <b>undefined behavior</b>.</li>
     *     </ul>
     *   </li>
     *   <li>Integrates with RAII-style locking utilities such as
     *       <code>std::lock_guard</code>, <code>std::unique_lock</code>,
     *       or equivalent user-defined wrappers.</li>
     *   <li>Supports <code>try_lock()</code>, <code>try_lock_for()</code>,
     *       and <code>try_lock_until()</code> for timed acquisition.</li>
     * </ul>
     *
     * <strong>Cross-platform behavior</strong>
     * <ul>
     *   <li><b>POSIX</b>: implemented via <code>sem_open()</code>, <code>sem_wait()</code>, and <code>sem_post()</code>.</li>
     *   <li><b>Windows / MSYS2</b>: implemented via <code>CreateSemaphore()</code> and
     *       <code>WaitForSingleObject()</code>.</li>
     *   <li>All standard privilege levels are sufficient; administrative rights are <b>not</b> required.</li>
     * </ul>
     *
     * <h4>Error and UB conditions</h4>
     * <ul>
     *   <li>Calling <code>unlock()</code> without owning the mutex, or calling it multiple times, is undefined behavior.</li>
     *   <li>Calling <code>lock()</code> twice without an intervening <code>unlock()</code> causes deadlock.</li>
     *   <li>POSIX may silently ignore double-unlock; Windows may terminate the process.</li>
     * </ul>
     *
     * <h4>Usage recommendation</h4>
     * <p>
     * Use RAII-style management whenever possible:
     * @code
     * auto& m = jh::sync::ipc::process_mutex<"example">::instance();
     * std::lock_guard guard(m); // automatically unlocks on scope exit
     * @endcode
     * <p>
     * This ensures exception safety and correct pairing of <code>lock()</code>/<code>unlock()</code>.
     * </p>
     *
     * @tparam S Bare name string (letters, digits, dot, dash, underscore).
     * @tparam HighPriv If true, exposes <code>unlink()</code> for POSIX.
     */
    template<jh::meta::TStr S, bool HighPriv = false> requires (limits::valid_object_name<S, limits::max_name_length>())
    class process_mutex final {
    private:
#if IS_WINDOWS
        HANDLE handle_{}; ///< OS handle for Windows
        static constexpr auto full_name_ = jh::meta::TStr{"Local\\"} + S;
#else
        sem_t *sem_{}; ///< POSIX semaphore handle
        static constexpr auto full_name_ = jh::meta::TStr{"/"} + S;
#endif // branches: Windows and POSIX semaphore implementations

    public:
        /// @brief Get OS-visible name.
        static constexpr const char *name() noexcept { return full_name_.val(); }

        /// @brief Singleton instance.
        static process_mutex &instance() {
            static process_mutex inst;
            return inst;
        }

        /// @brief Deleted copy constructor.
        process_mutex(const process_mutex &) = delete;

        /// @brief Deleted copy assignment.
        process_mutex &operator=(const process_mutex &) = delete;

        /// @brief Deleted move constructor.
        process_mutex(process_mutex &&) = delete;

        /// @brief Deleted move assignment.
        process_mutex &operator=(process_mutex &&) = delete;

        /**
         * @brief Acquire the lock (blocking).
         *
         * <h4>Semantics</h4>
         * <p>
         * Blocks the calling thread or process until the mutex becomes available.
         * Once acquired, the caller obtains exclusive ownership of the
         * process-wide synchronization primitive.
         * </p>
         *
         * <h4>Reentrancy</h4>
         * <p>
         * This mutex is <strong>non-recursive</strong>.
         * Calling <code>lock()</code> twice from the same thread or process
         * without a corresponding <code>unlock()</code> causes a <b>self-deadlock</b>,
         * identical to the behavior of <code>std::timed_mutex</code>.
         * </p>
         *
         * <h4>Contract</h4>
         * <ul>
         *   <li>Each <code>lock()</code> call must eventually be paired with <code>unlock()</code>.</li>
         *   <li>Re-locking a held mutex results in deadlock.</li>
         *   <li>Unlocking without ownership is undefined behavior.</li>
         * </ul>
         *
         * <h4>Usage recommendation</h4>
         * <p>
         * When using <code>process_mutex</code> within a lexical scope,
         * prefer RAII-style management with <code>std::lock_guard</code> or
         * an equivalent wrapper to ensure exception-safe unlock.
         * </p>
         *
         * @throw std::runtime_error if the underlying system call fails unexpectedly.
         */
        void lock() {
#if IS_WINDOWS
            DWORD r = WaitForSingleObject(handle_, INFINITE);
            if (r != WAIT_OBJECT_0) {
                throw std::runtime_error("WaitForSingleObject(INFINITE) failed for " + std::string{name()});
            }
#else
            if (sem_wait(sem_) == -1) {
                throw std::runtime_error("sem_wait failed for " + std::string{name()});
            }
#endif // branches: Windows and POSIX semaphore implementations
        }

        /// @brief Try acquire without blocking.
        bool try_lock() {
#if IS_WINDOWS
            DWORD r = WaitForSingleObject(handle_, 0);
            if (r == WAIT_OBJECT_0) return true;
            if (r == WAIT_TIMEOUT)  return false;
            throw std::runtime_error("WaitForSingleObject(0) failed for " + std::string{name()});
#else
            int rc = sem_trywait(sem_);
            if (rc == 0) return true;
            if (errno == EAGAIN) return false;
            throw std::runtime_error("sem_trywait failed for " + std::string{name()});
#endif // branches: Windows and POSIX semaphore implementations
        }

        /**
         * @brief Attempt to acquire the lock, waiting for a maximum duration.
         *
         * @details
         * On Windows, this maps to <code>WaitForSingleObject</code> with a bounded timeout.
         * On POSIX systems with the <strong>Realtime Extension (POSIX.1b)</strong> (e.g. Linux/glibc),
         * this maps to <code>sem_timedwait</code>.
         * On pure POSIX systems without the extension (e.g. Darwin, BSD), timed waiting is emulated with
         * <strong>sem_trywait + exponential backoff sleep</strong>, which approximates the same semantics
         * while avoiding busy spinning.
         *
         * @tparam Rep Representation type of duration.
         * @tparam Period Period type of duration.
         * @param d Duration to wait.
         * @return <strong>true</strong> if lock acquired, <strong>false</strong> if timed out.
         * @throw std::runtime_error if the underlying system call fails unexpectedly.
         *
         * @note See @c try_lock_until for details.
         */
        template<typename Rep, typename Period>
        bool try_lock_for(const std::chrono::duration<Rep, Period> &d) {
            if (d <= d.zero()) return try_lock();
#if IS_WINDOWS
            constexpr auto max_ms = std::chrono::milliseconds{0xFFFFFFFEu};
            auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(d);
            if (ms > max_ms) ms = max_ms;
            DWORD r = WaitForSingleObject(handle_, static_cast<DWORD>(ms.count()));
            if (r == WAIT_OBJECT_0) return true;
            if (r == WAIT_TIMEOUT)  return false;
            throw std::runtime_error("WaitForSingleObject(ms) failed for " + std::string{name()});
#else
            return try_lock_until(std::chrono::system_clock::now() + d);
#endif // branches: Windows and POSIX semaphore implementations
        }

        /**
         * @brief Attempt to acquire the lock until an absolute time point.
         *
         * @details
         * Windows uses <code>WaitForSingleObject</code> with a computed relative timeout.
         * POSIX with the <strong>Realtime Extension (POSIX.1b)</strong> (e.g. Linux/glibc) uses
         * <code>sem_timedwait</code> with an absolute <code>timespec</code>.
         * Pure POSIX systems without the extension (e.g. Darwin, BSD) emulate timed waiting
         * via <strong>sem_trywait + exponential backoff sleep</strong>, preserving observable
         * semantics (success/timeout) without excessive CPU usage.
         *
         * @tparam Clock Clock type.
         * @tparam Duration Duration type.
         * @param tp Absolute time point at which the attempt should time out.
         * @return <strong>true</strong> if lock acquired, <strong>false</strong> if timed out.
         * @throw std::runtime_error if the underlying system call fails unexpectedly.
         *
         * @note Backoff is doubled each iteration, capped at 5 ms, to balance responsiveness and CPU usage.
         */
        template<typename Clock, typename Duration>
        bool try_lock_until(const std::chrono::time_point<Clock, Duration> &tp) {
            if (tp <= Clock::now()) return try_lock();
#if IS_WINDOWS
            auto rel = tp - Clock::now();
            return try_lock_for(rel);
#elif HAS_POSIX_1B
            auto sys_tp = time_point_cast<std::chrono::system_clock::duration>(
                tp - Clock::now() + std::chrono::system_clock::now()
            );
            auto secs = time_point_cast<std::chrono::seconds>(sys_tp);
            auto nsec = std::chrono::duration_cast<std::chrono::nanoseconds>(sys_tp - secs);

            timespec ts{};
            ts.tv_sec  = static_cast<time_t>(secs.time_since_epoch().count());
            ts.tv_nsec = static_cast<long>(nsec.count());

            if (sem_timedwait(sem_, &ts) == 0) return true;
            if (errno == ETIMEDOUT) return false;
            throw std::runtime_error("sem_timedwait failed for " + std::string{name()});
#else
            auto backoff = std::chrono::microseconds(100);;
            while (Clock::now() < tp) {
                if (sem_trywait(sem_) == 0) return true;
                if (errno != EAGAIN) {
                    throw std::runtime_error("sem_trywait failed for " + std::string{name()});
                }
                std::this_thread::sleep_for(backoff);
                backoff = std::min(backoff * 2,
                                   std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::milliseconds(5)));
            }
            return false;
#endif // branches: Windows timed wait, POSIX timed wait, and polling fallback
        }

        /**
         * @brief Release the lock.
         *
         * <h4>Semantics</h4>
         * <p>
         * Releases ownership of the process-wide mutex.
         * This operation must only be called by a participant that currently
         * holds the lock; calling <code>unlock()</code> without prior ownership
         * or invoking it multiple times consecutively constitutes
         * <strong>undefined behavior</strong>.
         * </p>
         *
         * <h4>Error model</h4>
         * <ul>
         *   <li>On POSIX systems, improper unlocking may silently fail or leave the
         *       semaphore count inconsistent.</li>
         *   <li>On Windows, calling <code>ReleaseSemaphore()</code> from a thread that
         *       does not own the lock may raise a runtime error or terminate the process.</li>
         * </ul>
         *
         * <h4>Contract</h4>
         * <ul>
         *   <li>The caller is responsible for ensuring lock ownership before calling <code>unlock()</code>.</li>
         *   <li>Repeated unlocking or unlocking without acquisition is <b>UB</b>.</li>
         *   <li>If required, ownership can be tracked manually (e.g. via <code>thread_local</code> flags
         *       or process-scoped state) depending on usage scope.</li>
         * </ul>
         *
         * @throw std::runtime_error if the underlying system call fails unexpectedly.
         */
        void unlock() {
#if IS_WINDOWS
            if (!ReleaseSemaphore(handle_, 1, nullptr)) {
                throw std::runtime_error("ReleaseSemaphore failed for " + std::string{name()});
            }
#else
            if (sem_post(sem_) == -1) {
                throw std::runtime_error("sem_post failed for " + std::string{name()});
            }
#endif // branches: Windows and POSIX semaphore implementations
        }

        /**
         * @brief Remove the semaphore name from the namespace (POSIX only).
         *
         * <h4>Semantics</h4>
         * <ul>
         *   <li>On POSIX systems, this calls <code>sem_unlink()</code> with the
         *       internally constructed name.</li>
         *   <li>If the semaphore exists and is successfully unlinked:
         *       <ul>
         *         <li>The name is removed immediately from the namespace.</li>
         *         <li>Existing open handles (in this or other processes) remain valid
         *             until they are closed via <code>sem_close()</code>.</li>
         *         <li>The semaphore object is destroyed only when the last handle closes.</li>
         *       </ul></li>
         *   <li>If the semaphore name does not exist (<code>errno == ENOENT</code>):
         *       the call is silently ignored. No exception is thrown.</li>
         *   <li>If <code>sem_unlink()</code> fails for any other reason
         *       (e.g. permissions, resource errors), an exception is thrown.</li>
         * </ul>
         *
         * <h4>Idempotency</h4>
         * <p>
         * This operation is explicitly <strong>idempotent</strong>: calling
         * <code>unlink()</code> multiple times is safe. Once the semaphore is removed,
         * subsequent calls are treated as no-ops.
         * </p>
         *
         * <h4>Windows</h4>
         * <p>
         * On Windows / MSYS2, there is no unlink concept. Named semaphores are automatically
         * destroyed by the OS when the last handle is closed.
         * </p>
         */
        static void unlink() requires(HighPriv) {
#if IS_WINDOWS
            // no unlink
#else
            if (::sem_unlink(name()) == -1) {
                if (errno == ENOENT) {
                    // semaphore does not exist, safe to ignore
                    return;
                }
                throw std::runtime_error(
                        "sem_unlink failed for " + std::string{name()} +
                        " (errno=" + std::to_string(errno) + ")"
                );
            }
#endif // branches: Windows no-op and POSIX semaphore unlink
        }

        /// Disabled if HighPriv == false. Non-privileged mutexes cannot call unlink().
        static void unlink() requires (!HighPriv) = delete;

    private:
        /// Private constructor: initialize handle.
        process_mutex() {
#if IS_WINDOWS
            handle_ = CreateSemaphoreA(nullptr, 1, 1, name());
            if (!handle_) {
                throw std::runtime_error("CreateSemaphoreA failed for " + std::string{name()});
            }
#else
            sem_ = sem_open(name(), O_CREAT, detail::process_mutex_permissions, 1);
            if (sem_ == SEM_FAILED) {
                throw std::runtime_error("sem_open failed for " + std::string{name()});
            }
#endif // branches: Windows and POSIX semaphore implementations
        }

        /// Private destructor: close handle.
        ~process_mutex() noexcept {
#if IS_WINDOWS
            if (handle_) CloseHandle(handle_);
#else
            if (sem_) sem_close(sem_);
#endif // branches: Windows and POSIX semaphore implementations
        }
    };

} // namespace jh::sync::ipc
