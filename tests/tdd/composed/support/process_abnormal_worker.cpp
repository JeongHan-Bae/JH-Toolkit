#include "jh/macros/platform.h"

#if IS_WINDOWS
#include <windows.h>
#else
#include <csignal>
#endif // branches: Windows and POSIX abnormal-process behavior

int main() {
#if IS_WINDOWS
    ::TerminateProcess(::GetCurrentProcess(), EXCEPTION_STACK_OVERFLOW);
#else
    std::raise(SIGKILL);
#endif // branches: Windows and POSIX abnormal-process behavior
    return 1;
}
