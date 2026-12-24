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
 * @file process_counter.h
 * @brief Cross-process shared integer counter implemented via named shared memory.
 *
 * <h3>Overview</h3>
 * <p>
 * <code>jh::sync::ipc::process_counter</code> provides a process-visible 64-bit integer
 * stored in OS-level shared memory and synchronized by a per-instance
 * <code>process_mutex&lt;S + ".loc"&gt;</code>.
 * It behaves as a globally accessible atomic counter with read-modify-write semantics
 * enforced through inter-process locking.
 * </p>
 *
 * <h3>Implementation</h3>
 * <ul>
 *   <li><b>POSIX (Linux / BSD / Darwin)</b>:
 *     <ul>
 *       <li>Backed by <code>shm_open</code> + <code>mmap</code>.</li>
 *       <li>Permissions determined by <code>JH_PROCESS_MUTEX_SHARED</code> (0644 or 0666).</li>
 *       <li>No special privileges required.</li>
 *     </ul>
 *   </li>
 *   <li><b>Windows / MSYS2</b>:
 *     <ul>
 *       <li>Backed by <code>CreateFileMapping</code> + <code>MapViewOfFile</code>.</li>
 *       <li>Objects are created under the <code>Global&bsol;&bsol;</code> namespace for inter-process visibility.</li>
 *       <li>Creating <code>Global&bsol;&bsol;</code> objects can require elevated privilege
 *           under the Windows API permission model.</li>
 *     </ul>
 *   </li>
 * </ul>
 *
 * <h3>Naming rules</h3>
 * <ul>
 *   <li>Allowed characters: <code>[A-Za-z0-9_.-]</code>.</li>
 *   <li>No leading slash (<code>'/'</code>); it is added automatically when required by the OS.</li>
 *   <li>Name length is <strong>platform-dependent</strong>:
 *     <ul>
 *       <li><b>FreeBSD / Darwin</b>: 30 characters (POSIX limit 31 bytes including '/').</li>
 *       <li><b>Linux / Windows</b>: 128 characters (portable engineering limit).</li>
 *     </ul>
 *   </li>
 *   <li>The limit is verified at compile time using
 *       <code>jh::sync::ipc::limits::valid_object_name&lt;S, limits::max_name_length - 4&gt;</code>,
 *       where <code>-4</code> reserves space for the longest internal mutex suffix,
 *       <code>".ini"</code> or <code>".loc"</code>.</li>
 * </ul>
 *
 * <h3>unlink semantics</h3>
 * <ul>
 *   <li><b>POSIX</b>: calls <code>shm_unlink()</code>; existing mappings remain valid
 *       until unmapped by all processes. The operation is idempotent.</li>
 *   <li><b>Windows</b>: no explicit unlink; shared memory is destroyed automatically
 *       when the last handle closes.</li>
 * </ul>
 *
 * <h4>Windows privilege requirement</h4>
 * <p>
 * On Windows, creating the <code>Global&bsol;&bsol;</code> mapping can require
 * elevated privilege. POSIX does not impose an equivalent administrator
 * requirement for same-user IPC.
 * </p>
 *
 */

#pragma once

#include "jh/metax/t_str.h"
#include "jh/macros/platform.h"
#include "jh/synchronous/ipc/process_mutex.h"
#include "jh/synchronous/ipc/ipc_limits.h"

#include <cstring>
#include <cerrno>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <functional>
#include <mutex>

#if IS_WINDOWS
#include <windows.h>
#else

#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

#endif // branches: Windows file-mapping and POSIX shared-memory counter paths

namespace jh::sync::ipc {

    namespace detail {
#if IS_WINDOWS
        class process_counter_mapping_handle final {
            HANDLE handle_;
        public:
            explicit process_counter_mapping_handle(HANDLE handle) noexcept : handle_(handle) {}
            ~process_counter_mapping_handle() noexcept {
                if (handle_) ::CloseHandle(handle_);
            }
            process_counter_mapping_handle(const process_counter_mapping_handle &) = delete;
            process_counter_mapping_handle &operator=(const process_counter_mapping_handle &) = delete;
            [[nodiscard]] HANDLE get() const noexcept { return handle_; }
            [[nodiscard]] HANDLE release() noexcept {
                HANDLE result = handle_;
                handle_ = nullptr;
                return result;
            }
        };

        class process_counter_mapping_view final {
            void *view_ = nullptr;
        public:
            process_counter_mapping_view() noexcept = default;
            ~process_counter_mapping_view() noexcept {
                if (view_) ::UnmapViewOfFile(view_);
            }
            process_counter_mapping_view(const process_counter_mapping_view &) = delete;
            process_counter_mapping_view &operator=(const process_counter_mapping_view &) = delete;
            void reset(void *view) noexcept { view_ = view; }
            [[nodiscard]] void *get() const noexcept { return view_; }
            [[nodiscard]] void *release() noexcept {
                void *result = view_;
                view_ = nullptr;
                return result;
            }
        };

        class process_counter_mapping_guard final {
            process_counter_mapping_handle handle_;
            process_counter_mapping_view view_;
        public:
            process_counter_mapping_guard(const char *name, std::size_t size)
                : handle_(::CreateFileMappingA(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE,
                                               0, static_cast<DWORD>(size), name)),
                  view_() {
                if (!handle_.get())
                    throw std::runtime_error("process_counter: CreateFileMapping failed (errno=" +
                                             std::to_string(::GetLastError()) + ")");
                void *view = ::MapViewOfFile(handle_.get(), FILE_MAP_ALL_ACCESS, 0, 0, size);
                if (!view)
                    throw std::runtime_error("process_counter: MapViewOfFile failed (errno=" +
                                             std::to_string(::GetLastError()) + ")");
                view_.reset(view);
            }
            [[nodiscard]] HANDLE handle() const noexcept { return handle_.get(); }
            [[nodiscard]] void *view() const noexcept { return view_.get(); }
            void release_to(HANDLE &handle, void *&view) noexcept {
                handle = handle_.release();
                view = view_.release();
            }
        };
#else

        class process_counter_shared_memory_fd final {
            int fd_;
        public:
            explicit process_counter_shared_memory_fd(int fd) noexcept: fd_(fd) {}

            ~process_counter_shared_memory_fd() noexcept {
                if (fd_ != -1) ::close(fd_);
            }

            process_counter_shared_memory_fd(const process_counter_shared_memory_fd &) = delete;

            process_counter_shared_memory_fd &operator=(const process_counter_shared_memory_fd &) = delete;

            [[nodiscard]] int get() const noexcept { return fd_; }

            void reset() noexcept {
                if (fd_ != -1) {
                    ::close(fd_);
                    fd_ = -1;
                }
            }
        };

        class process_counter_mapping_view final {
            void *view_ = MAP_FAILED;
            std::size_t size_;
        public:
            explicit process_counter_mapping_view(std::size_t size) noexcept: size_(size) {}

            ~process_counter_mapping_view() noexcept {
                if (view_ != MAP_FAILED) ::munmap(view_, size_);
            }

            process_counter_mapping_view(const process_counter_mapping_view &) = delete;

            process_counter_mapping_view &operator=(const process_counter_mapping_view &) = delete;

            void reset(void *view) noexcept { view_ = view; }

            [[nodiscard]] void *get() const noexcept { return view_; }

            [[nodiscard]] void *release() noexcept {
                void *result = view_;
                view_ = MAP_FAILED;
                return result;
            }
        };

        class process_counter_mapping_guard final {
            process_counter_shared_memory_fd fd_;
            process_counter_mapping_view view_;
        public:
            process_counter_mapping_guard(const char *name, std::size_t size, mode_t mode)
                    : fd_(::shm_open(name, O_CREAT | O_RDWR, mode)), view_(size) {
                if (fd_.get() == -1)
                    throw std::runtime_error("process_counter: shm_open failed (errno=" +
                                             std::to_string(errno) + ")");
                struct stat st{};
                if (::fstat(fd_.get(), &st) == -1)
                    throw std::runtime_error("process_counter: fstat failed (errno=" +
                                             std::to_string(errno) + ")");
                if (st.st_size < 0 || static_cast<std::size_t>(st.st_size) < size)
                    if (::ftruncate(fd_.get(), static_cast<off_t>(size)) == -1)
                        throw std::runtime_error("process_counter: ftruncate failed (errno=" +
                                                 std::to_string(errno) + ")");
                void *view = ::mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd_.get(), 0);
                if (view == MAP_FAILED)
                    throw std::runtime_error("process_counter: mmap failed (errno=" +
                                             std::to_string(errno) + ")");
                view_.reset(view);
            }

            [[nodiscard]] int fd() const noexcept { return fd_.get(); }

            [[nodiscard]] void *view() const noexcept { return view_.get(); }

            void release_to(void *&view) noexcept {
                fd_.reset();
                view = view_.release();
            }
        };

#endif // branches: Windows and POSIX mapping-owner implementations
    } // namespace detail

    /**
     * @brief Cross-process integer counter stored in shared memory (POSIX / Win32).
     *
     * Provides process-visible integer storage with lock-protected modification.
     * Uses OS-named shared memory (POSIX shm or Win32 file mapping) and a dedicated
     * <code>process_mutex&lt;S + ".loc"&gt;</code> for consistency.
     *
     * <h4>Design goals</h4>
     * <ul>
     *   <li>Safe across processes and threads.</li>
     *   <li>Consistent behavior between POSIX (<code>shm_open</code>) and Windows (<code>CreateFileMapping</code>).</li>
     *   <li>Lock-protected read-modify-write semantics.</li>
     * </ul>
     *
     * <h4>Read semantics</h4>
     * <ul>
     *   <li><code>load()</code> &mdash; acquire read that never acquires the mutex itself.
     *       It may observe a slightly stale value. When <code>is_lock_free()</code>
     *       is false, the caller must hold the counter's <code>".loc"</code> mutex
     *       or otherwise prevent concurrent writes.</li>
     *   <li><code>load_strong()</code> &mdash; sequentially consistent read that
     *       never acquires the mutex itself. The same caller synchronization
     *       precondition applies when <code>is_lock_free()</code> is false.</li>
     *   <li><code>load_force()</code> &mdash; acquires the internal mutex before reading.
     *       Ensures full synchronization with all writers; used when
     *       strict atomicity or serialized state inspection is required.</li>
     * </ul>
     *
     * <h4>Write semantics</h4>
     * <ul>
     *   <li>All modification methods (<code>store</code>, <code>fetch_add</code>,
     *       <code>fetch_sub</code>, <code>fetch_apply</code>) acquire the same mutex
     *       to ensure atomicity across processes.</li>
     *   <li>Operations are linearized globally within the named counter scope.</li>
     * </ul>
     *
     * <h4>Semantic clarification</h4>
     * <p>
     * The API intentionally resembles <code>std::atomic&lt;uint64_t&gt;</code>,
     * but this class is not itself an atomic object. When the compiler guarantees
     * always-lock-free 64-bit atomic access, all runtime value accesses use native
     * compiler atomic operations on the shared mapping; read-modify-write operations
     * additionally hold the internal process mutex. Otherwise, writers and
     * <code>load_force()</code> use that mutex, while callers of <code>load()</code>
     * and <code>load_strong()</code> must hold it themselves when writes may overlap.
     * No process-local runtime atomic helper is used.
     * </p>
     * <p>
     * Cross-process atomic behavior relies on the supported platform's native
     * lock-free access to coherent shared memory; the C++ standard does not define
     * synchronization between separate processes.
     * </p>
     * <p>
     * From a design standpoint, <code>process_counter</code> remains a
     * <strong>primitive</strong> rather than a composite abstraction &mdash;
     * it encapsulates synchronization internally and exposes a simple
     * read-modify-write interface suitable for inter-process coordination.
     * </p>
     *
     * <h4>Internal synchronization objects</h4>
     * <ul>
     *   <li><b>Main mutex</b>: <code>process_mutex&lt;S + ".loc"&gt;</code> &mdash; protects all
     *       read-modify-write operations on the counter value.</li>
     *   <li><b>Initialization mutex</b>: <code>process_mutex&lt;S + ".ini"&gt;</code> &mdash; guards the
     *       one-time initialization of the shared memory region (ensures that
     *       <code>initialized</code> flag and <code>value</code> are safely set
     *       by the first process that creates the object).</li>
     * </ul>
     *
     * <p>
     * The counter and its mutexes reserve the object names derived from
     * <code>S</code>: <code>S</code>, <code>S + ".ini"</code>, and
     * <code>S + ".loc"</code>. Do not declare another IPC object using any of
     * these names. The longest generated suffix is four characters, so the
     * counter name is limited to <code>limits::max_name_length - 4</code>.
     * </p>
     *
     * <h4>Usage notes</h4>
     * <ul>
     *   <li>Acts as a globally shared 64-bit counter.</li>
     *   <li>All accesses within the same template literal <code>S</code>
     *       map to the same shared-memory region across all processes.</li>
     *   <li>The counter is lazily initialized once per namespace;
     *       subsequent accesses reuse the same shared mapping.</li>
     * </ul>
     */
    template<jh::meta::TStr S, bool HighPriv = false> requires (limits::valid_object_name<S,
            limits::max_name_length - 4>())
    class process_counter final {
    private:

#if IS_WINDOWS
        static constexpr auto shm_name_  = jh::meta::TStr{"Global\\"} + S;
#else
        static constexpr auto shm_name_ = jh::meta::TStr{"/"} + S;
        static constexpr mode_t shm_mode = JH_PROCESS_MUTEX_SHARED ? 0666 : 0644;
#endif // branches: Windows file-mapping and POSIX shared-memory counter paths

        using init_lock_t = process_mutex<S + jh::meta::TStr{".ini"}, HighPriv>;
        using lock_t = process_mutex<S + jh::meta::TStr{".loc"}, HighPriv>;

        struct counter_data final {
            alignas(alignof(std::uint64_t)) std::uint64_t value;
            bool initialized;
        };

#if IS_WINDOWS
        HANDLE map_ = nullptr;
#endif // guard: Windows mapping handle ownership
        counter_data *data_ = nullptr;
        lock_t &lock_;

        static constexpr bool native_atomic_value_access =
                __atomic_always_lock_free(sizeof(std::uint64_t), nullptr);

        /// @brief Uses native atomics when lock-free; otherwise the caller must hold lock_.
        template<int MemoryOrder>
        [[nodiscard]] std::uint64_t load_value() const noexcept {
            if constexpr (native_atomic_value_access)
                return __atomic_load_n(&data_->value, MemoryOrder);
            else
                return data_->value;
        }

        /// @brief Uses native atomics when lock-free; otherwise the caller must hold lock_.
        template<int MemoryOrder>
        void store_value(std::uint64_t value) noexcept {
            if constexpr (native_atomic_value_access)
                __atomic_store_n(&data_->value, value, MemoryOrder);
            else
                data_->value = value;
        }

        process_counter() : lock_(lock_t::instance()) {
#if IS_WINDOWS
            detail::process_counter_mapping_guard mapping{shm_name_.val(), sizeof(counter_data)};
#else
            detail::process_counter_mapping_guard mapping{shm_name_.val(), sizeof(counter_data), shm_mode};
#endif // branches: Windows file-mapping and POSIX shared-memory counter paths
            data_ = static_cast<counter_data *>(mapping.view());
            auto &init_guard = init_lock_t::instance();
            {
                std::lock_guard global_lock(init_guard);
                std::lock_guard counter_lock(lock_);
                if (!data_->initialized) {
                    store_value<__ATOMIC_RELAXED>(0);
                    data_->initialized = true;
                }
            }
#if IS_WINDOWS
            void *owned_view = nullptr;
            mapping.release_to(map_, owned_view);
            data_ = static_cast<counter_data *>(owned_view);
#else
            void *owned_view = nullptr;
            mapping.release_to(owned_view);
            data_ = static_cast<counter_data *>(owned_view);
#endif // branches: transfer mapping ownership after initialization succeeds
        }

        ~process_counter() noexcept {
#if IS_WINDOWS
            if (data_) ::UnmapViewOfFile(data_);
            if (map_) ::CloseHandle(map_);
#else
            if (data_) ::munmap(data_, sizeof(counter_data));
#endif // branches: Windows file-mapping and POSIX shared-memory counter paths
        }

    public:
        // Disable copy
        process_counter(const process_counter &) = delete;

        process_counter &operator=(const process_counter &) = delete;

        /// @brief Singleton instance.
        static process_counter &instance() {
            static process_counter inst;
            return inst;
        }

        /**
         * @brief Reports whether unlocked loads can safely overlap writers on this target.
         * @return <code>true</code> when shared-value access uses always-lock-free native 64-bit atomics.
         */
        [[nodiscard]] static constexpr bool is_lock_free() noexcept {
            return native_atomic_value_access;
        }

        /**
         * @brief Lightweight acquire load.
         *
         * Never acquires the process mutex. If <code>is_lock_free()</code> is false,
         * the caller must hold <code>process_mutex&lt;S + ".loc"&gt;</code> while
         * calling this method or ensure that no writer can access the value concurrently.
         * Otherwise the ordinary shared-value read can race with a writer.
         * The value may be older than a concurrent update when native atomics are used.
         *
         * <h4>Usage</h4>
         * <ul>
         *   <li>Use in performance-sensitive paths where exact freshness is not required.</li>
         *   <li>Typical use: reader-count check or approximate monitoring.</li>
         * </ul>
         *
         * @return Current (possibly slightly outdated) counter value.
         */
        [[nodiscard]] std::uint64_t load() noexcept {
            return load_value<__ATOMIC_ACQUIRE>();
        }

        /**
         * @brief Strong, sequentially consistent atomic load.
         *
         * Never acquires the process mutex. If <code>is_lock_free()</code> is false,
         * the caller must hold <code>process_mutex&lt;S + ".loc"&gt;</code> while
         * calling this method or ensure that no writer can access the value concurrently.
         *
         * <h4>Usage</h4>
         * <ul>
         *   <li>Use when a transactionally accurate view is required.</li>
         *   <li>Guarantees visibility order equivalent to <code>std::atomic&lt;T&gt;::load(memory_order_seq_cst)</code>.</li>
         * </ul>
         *
         * @return The most recent globally visible counter value.
         */
        [[nodiscard]] std::uint64_t load_strong() noexcept {
            return load_value<__ATOMIC_SEQ_CST>();
        }

        /**
         * @brief Locked and synchronized load.
         *
         * Acquires the internal process-wide mutex before reading,
         * guaranteeing full serialization with all concurrent writers.
         *
         * <h4>Usage</h4>
         * <ul>
         *   <li>Use for diagnostic or critical-path reads that must reflect
         *       an exact, globally synchronized value.</li>
         *   <li>Typically used for invariant checks or transactional control logic.</li>
         * </ul>
         *
         * @return The exact counter value after synchronization with all writers.
         */
        [[nodiscard]] std::uint64_t load_force() noexcept {
            std::lock_guard guard(lock_);
            return load_value<__ATOMIC_RELAXED>();
        }

        /**
         * @brief Atomically replace the counter value.
         *
         * Acquires the internal lock, writes the new value, and enforces
         * release and sequential consistency ordering.
         *
         * @param v New value to store.
         */
        void store(std::uint64_t v) noexcept {
            std::lock_guard guard(lock_);
            store_value<__ATOMIC_SEQ_CST>(v);
        }

        /**
         * @brief Atomically add to the counter.
         *
         * Increments the counter by <code>delta</code> under lock protection.
         *
         * @param delta Increment amount (default 1).
         * @return Previous counter value before addition.
         */
        std::uint64_t fetch_add(std::uint64_t delta = 1) noexcept {
            std::lock_guard guard(lock_);
            auto old = load_value<__ATOMIC_RELAXED>();
            store_value<__ATOMIC_SEQ_CST>(old + delta);
            std::atomic_thread_fence(std::memory_order_seq_cst);
            return old;
        }

        /**
         * @brief Atomically subtract from the counter.
         *
         * Decrements the counter by <code>delta</code> under lock protection.
         *
         * @param delta Decrement amount (default 1).
         * @return Previous counter value before subtraction.
         */
        std::uint64_t fetch_sub(std::uint64_t delta = 1) noexcept {
            std::lock_guard guard(lock_);
            auto old = load_value<__ATOMIC_RELAXED>();
            store_value<__ATOMIC_SEQ_CST>(old - delta);
            std::atomic_thread_fence(std::memory_order_seq_cst);
            return old;
        }

        /**
         * @brief Apply a custom transformation atomically.
         *
         * Executes <code>func(old_value)</code> under exclusive lock, replaces
         * the stored value with the result, and returns the previous value.
         *
         * @tparam F Callable type with signature <code>uint64_t(uint64_t)</code>.
         * @param func Transformation function.
         * @return The previous counter value before transformation.
         */
        template<typename F>
        requires std::invocable<F, std::uint64_t> &&
                 std::same_as<std::invoke_result_t<F, std::uint64_t>, std::uint64_t>
        std::uint64_t fetch_apply(F &&func) noexcept(noexcept(std::invoke(std::forward<F>(func), std::uint64_t{}))) {
            std::lock_guard guard(lock_);
            auto old = load_value<__ATOMIC_RELAXED>();
            auto new_v = std::invoke(std::forward<F>(func), old);
            store_value<__ATOMIC_SEQ_CST>(new_v);
            std::atomic_thread_fence(std::memory_order_seq_cst);
            return old;
        }

        /**
         * @brief Remove the counter's shared-memory object from the namespace (POSIX only).
         *
         * <h4>Semantics</h4>
         * <ul>
         *   <li>On POSIX systems, calls <code>shm_unlink()</code> for the counter name,
         *       and then delegates to <code>process_mutex&lt;S + ".ini"&gt;::unlink()</code> and <code>process_mutex&lt;S + ".loc"&gt;::unlink()</code>.</li>
         *   <li>If the object does not exist (<code>errno == ENOENT</code>),
         *       the call is silently ignored.</li>
         *   <li>If unlinking fails for other reasons, a <code>std::runtime_error</code> is thrown.</li>
         * </ul>
         *
         * <h4>Idempotency</h4>
         * <p>
         * The operation is idempotent: calling <code>unlink()</code> multiple times is safe.
         * Once removed, subsequent calls are treated as no-ops.
         * </p>
         *
         * <h4>Windows</h4>
         * <p>
         * On Windows / MSYS2, there is no explicit unlink concept. Shared memory
         * and synchronization handles are destroyed automatically when the last
         * process closes them.
         * </p>
         */
        static void unlink() requires(HighPriv) {
#if IS_WINDOWS
            // no unlink
#else
            if (::shm_unlink(shm_name_.val()) == -1 && errno != ENOENT)
                throw std::runtime_error(
                        "shm_unlink failed for " + std::string{shm_name_.val()} +
                        " (errno=" + std::to_string(errno) + ")");
            init_lock_t::unlink();
            lock_t::unlink();
#endif // branches: Windows no-op and POSIX counter unlink
        }

        /// Disabled if HighPriv == false. Non-privileged variants cannot call unlink().
        static void unlink() requires(!HighPriv) = delete;
    };

} // namespace jh::sync::ipc
