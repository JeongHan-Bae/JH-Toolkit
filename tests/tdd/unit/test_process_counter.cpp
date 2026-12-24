#define TINY_TEST_MAIN

#include "jh/test/tiny_test/tiny_test.hpp"
#include "jh/synchronous/ipc/process_counter.h"

#include <cstdint>
#include <cerrno>
#include <cstdlib>
#include <stdexcept>
#include <string_view>
#include <type_traits>

#if IS_WINDOWS
#include <windows.h>
#else

#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

#endif // branches: Windows and POSIX mapping cleanup checks

namespace test::tiny_test {
    using namespace jh::test::tiny_test;
} // namespace test::tiny_test

namespace test {
    using counter_type = jh::sync::ipc::process_counter<"jhtdd.failure.cleanup", true>;

#if IS_WINDOWS
    HANDLE failed_mapping_handle = nullptr;
#else
    int failed_shared_memory_fd = -1;
#endif // branches: Windows handle and POSIX descriptor capture
    void *failed_mapping_view = nullptr;

    static_assert(std::is_same_v<decltype(counter_type::is_lock_free()), bool>);
    static_assert(noexcept(counter_type::is_lock_free()));
    static_assert(counter_type::is_lock_free()
                  == __atomic_always_lock_free(sizeof(std::uint64_t), nullptr));

    void verify_lock_free_query() {
        if constexpr (counter_type::is_lock_free()) {
            jh::test::tiny_test::expect(counter_type::is_lock_free(),
                                        "reports the native lock-free value path");
        } else {
            jh::test::tiny_test::expect_not(counter_type::is_lock_free(),
                                            "reports the caller-synchronized fallback path");
        }
    }

    void verify_failed_construction_releases_resources() {
        bool injected_failure = false;
        try {
#if IS_WINDOWS
            jh::sync::ipc::detail::process_counter_mapping_guard mapping{"Global\\jhtdd.failure.cleanup",
                                                                          sizeof(std::uint64_t)};
            failed_mapping_handle = mapping.handle();
            failed_mapping_view = mapping.view();
            throw std::runtime_error("injected process_counter construction failure");
#else
            const long page_size = ::sysconf(_SC_PAGESIZE);
            if (page_size <= 0) {
                jh::test::tiny_test::expect(false, "system page size is available");
                return;
            }
            char path[] = "/tmp/jh-toolkit-process-counter-XXXXXX";
            const int fd = ::mkstemp(path);
            jh::test::tiny_test::expect(fd != -1, "test creates a temporary descriptor");
            if (fd == -1) return;
            ::unlink(path);
            void *view = ::mmap(nullptr, static_cast<std::size_t>(page_size),
                                PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
            if (view == MAP_FAILED) {
                ::close(fd);
                jh::test::tiny_test::expect(false, "test creates a temporary mapped view");
                return;
            }
            failed_shared_memory_fd = fd;
            failed_mapping_view = view;
            jh::sync::ipc::detail::process_counter_shared_memory_fd descriptor{fd};
            jh::sync::ipc::detail::process_counter_mapping_view mapped_view{
                    static_cast<std::size_t>(page_size)};
            mapped_view.reset(view);
            throw std::runtime_error("injected process_counter construction failure");
#endif // branches: Windows mapping guard and POSIX resource owners
        } catch (const std::runtime_error &error) {
            injected_failure = std::string_view{error.what()} == "injected process_counter construction failure";
        }
        jh::test::tiny_test::expect(injected_failure,
                                    "failure is injected after acquiring mapping resources");

#if IS_WINDOWS
        DWORD handle_flags = 0;
        ::SetLastError(ERROR_SUCCESS);
        const BOOL handle_is_open = ::GetHandleInformation(failed_mapping_handle, &handle_flags);
        jh::test::tiny_test::expect(handle_is_open == FALSE && ::GetLastError() == ERROR_INVALID_HANDLE,
                                    "failed construction closes the mapping handle");

        MEMORY_BASIC_INFORMATION view_info{};
        const SIZE_T queried = ::VirtualQuery(failed_mapping_view, &view_info, sizeof(view_info));
        jh::test::tiny_test::expect(queried == sizeof(view_info) && view_info.State == MEM_FREE,
                                    "failed construction unmaps the view");
        HANDLE mapping = ::OpenFileMappingA(FILE_MAP_READ, FALSE, "Global\\jhtdd.failure.cleanup");
        jh::test::tiny_test::expect_not(mapping != nullptr,
                                        "no named counter mapping remains after failed construction");
        if (mapping) ::CloseHandle(mapping);

        HANDLE mutex_name_blocker = ::CreateFileMappingA(
                INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(std::uint64_t),
                "Local\\jhtdd.failure.cleanup.ini");
        jh::test::tiny_test::expect(mutex_name_blocker != nullptr,
                                    "test creates a conflicting object at the initialization-lock name");
        if (mutex_name_blocker) {
            bool constructor_failed = false;
            try {
                (void) counter_type::instance();
            } catch (const std::runtime_error &error) {
                constructor_failed = std::string_view{error.what()}.find(
                        "Local\\jhtdd.failure.cleanup.ini") != std::string_view::npos;
            }
            ::CloseHandle(mutex_name_blocker);
            jh::test::tiny_test::expect(constructor_failed,
                                        "counter construction fails after creating its mapping");
            mapping = ::OpenFileMappingA(FILE_MAP_READ, FALSE, "Global\\jhtdd.failure.cleanup");
            jh::test::tiny_test::expect_not(mapping != nullptr,
                                            "constructor failure releases its counter mapping");
            if (mapping) ::CloseHandle(mapping);

            try {
                (void) counter_type::instance();
            } catch (const std::runtime_error &) {
                jh::test::tiny_test::expect(false,
                                            "counter construction can retry after the conflicting object is removed");
            }
        }
#else
        errno = 0;
        const int fd_flags = ::fcntl(failed_shared_memory_fd, F_GETFD);
        jh::test::tiny_test::expect(fd_flags == -1 && errno == EBADF,
                                    "failed construction closes the shared-memory descriptor");

        errno = 0;
        const long page_size = ::sysconf(_SC_PAGESIZE);
        const int mapping_status = ::mprotect(failed_mapping_view,
                                              static_cast<std::size_t>(page_size), PROT_NONE);
        jh::test::tiny_test::expect(mapping_status == -1 && errno == ENOMEM,
                                    "failed construction unmaps the shared-memory view");
#endif // branches: Windows and POSIX resource cleanup assertions
    }
} // namespace test

template<>
struct jh::test::tiny_test::test<"process_counter exposes its lock-free mode">
        : jh::test::tiny_test::test_definition<
                "process_counter exposes its lock-free mode", &::test::verify_lock_free_query
        > {
};
template<>
struct jh::test::tiny_test::test<"failed process_counter construction releases resources">
        : jh::test::tiny_test::test_definition<
                "failed process_counter construction releases resources",
                &::test::verify_failed_construction_releases_resources
        > {
};
template<>
struct jh::test::tiny_test::session<"test module test_process_counter">
        : jh::test::tiny_test::session_definition<
                "test module test_process_counter",
                jh::test::tiny_test::test<"process_counter exposes its lock-free mode">,
                jh::test::tiny_test::test<"failed process_counter construction releases resources">
        > {
};
namespace test {
    [[maybe_unused]] const tiny_test::session<"test module test_process_counter"> registration{};
} // namespace test
