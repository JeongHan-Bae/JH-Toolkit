# 🧰 Build & Platform Guide

This document provides a complete reference for building **JH-Toolkit**, including supported toolchains, CMake
targets, component installation, FetchContent usage, and platform-specific notes.

[![Back to README](https://img.shields.io/badge/%20Back%20to%20README-blue?style=for-the-badge)](../README.md)

---

## 📋 Requirements & Compiler Support

### 🧩 Requirements

| Requirement                  | Minimum Version | Notes                                          |
|------------------------------|-----------------|------------------------------------------------|
| **C++**                      | 20              | Mandatory                                      |
| **CMake (consumer)**         | **3.14+**       | Required when using `find_package(jh-toolkit)` |
| **CMake (building toolkit)** | **3.21+**       | Required when building JH-Toolkit itself       |
| **Git**                      | Latest          | Required for Debug / FetchContent builds       |
| **System ABI**               | Itanium C++ ABI | `std::size_t` follows target width; Emscripten wasm32 supports the complete `base` component |

---

### 🧠 Supported Toolchains

The primary supported combinations are **GCC 15+** and **upstream LLVM Clang 20+** on POSIX platforms. Windows is
supported with MSYS2 UCRT64 GCC 15+. Emscripten wasm32 is supported for the complete `base` component.
Apple Clang uses a separate version scheme and is outside the support commitment.

| Platform           | Primary toolchain                                   | Scope |
|--------------------|-----------------------------------------------------|-------|
| **Linux**          | GCC 15+ or upstream LLVM Clang 20+                  | Full build and test coverage |
| **macOS (Darwin)** | Homebrew LLVM Clang 20+                             | Install with `brew install llvm@20` |
| **Windows**        | MSYS2 UCRT64 with GCC 15+                           | Supported compiler and C++ APIs; see module-specific OS behavior |
| **Emscripten wasm32** | Emscripten SDK 7.0.1 | Complete `base` component; conventional process-to-process IPC does not apply |

#### Compiler support levels

| Compiler | Status | Scope |
|----------|--------|-------|
| **GCC 15+** | Primary support | Preferred GCC baseline |
| **GCC 13** | Compatibility only through 2029-05-31 | Ubuntu 24.04's default GCC 13 is verified in CI until retirement |
| **GCC 14** | Linux compatibility through 2029-05-31 | Its status after that date is a separate decision |
| **Upstream LLVM Clang 20+** | Primary support | Includes Homebrew LLVM on macOS |
| **Upstream LLVM Clang below 20** | No support commitment | Older versions may have C++20 or linkage problems |
| **Apple Clang (including 15+)** | No support commitment | Apple version numbers are separate from upstream LLVM's |
| **MSVC** | Unsupported | Use a supported GCC or LLVM toolchain |

The Ubuntu 24.04 / GCC 13 CI job stops running after 2029-05-31. Starting
2029-06-01, the GCC 13 compatibility code, dedicated tests, and CI job are
scheduled for a coordinated removal. GCC 14's status is decided separately.

### Cross-toolchain API design

For features built on standard C++ facilities, the public usage guidance aims to work with both libstdc++ and libc++
on the supported GCC and Clang toolchains. Compiler and standard-library behavior can still differ for particular
source forms. Use the documented JH-Toolkit helper when it supplies a portable form; for example,
[`jh::pod::make_tuple`](pods/tuple.md#make_tuple) avoids relying on direct aggregate initialization of the POD tuple.
The [POD module overview](pods/overview.md) explains the same-platform layout expectation and its CI comparison.

---

## 📥 Installation

#### 🔸 **Option 1: Latest Stable Version (mainstream)**

```bash
git clone https://github.com/JeongHan-Bae/jh-toolkit.git
```

#### 🔹 **Option 2: 1.4 LTS Line**

```bash
git clone --branch 1.4.x-LTS --depth=1 https://github.com/JeongHan-Bae/jh-toolkit.git
```

👉 Or download from: **[JH-Toolkit Latest LTS Release](https://github.com/JeongHan-Bae/JH-Toolkit/releases/latest)**

`JH-Toolkit-1.4.1alpha` is the final regular release in the 1.4 series.
`1.4.x-LTS` receives security updates only. The active `1.4.1-dev` branch will
not publish a 1.4.1 release. See the
[Release and Maintenance Plan](release_policy.md) for the development-branch
transition, release-tag format from 1.5.0, and planned retirement of
`1.3.x-LTS`.

---

## ⚙️ Building from Source

### 🔹 Full Install (default)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DJH_TOOLKIT_COMPONENTS=all
cmake --build build
sudo cmake --install build
```

Every installation exports the same header target, `jh::jh-toolkit`. The full profile also provides the optional
`jh::jh-toolkit-static` target for the precompiled implementation.

### 🧩 Selectable Components

`JH_TOOLKIT_COMPONENTS` accepts a semicolon-separated list. Repeated entries are harmless; overlapping component
requests are merged. The default is `all`.

| Component | Installed content |
| --- | --- |
| `base` | All non-IPC headers. Includes the complete `jh::meta`, `jh::pod`, and test-dependency headers. |
| `jh-no-throw` | Complete `<jh/meta>` and `<jh/pod>` include closures, including `expected`, `TStr`, `monostate`, and transitive headers. |
| `jh-test-enabled` | The `expected`, `TStr`, `monostate`, and transitive headers required by tiny-test/simple-cucumber. |
| `jh-ipcs` | `<jh/sync>`, `<jh/ipc>`, and the IPC header dependency closure. |
| `all` | Every JH-Toolkit public header, including IPC. |

Examples:

```bash
# Small POD/meta package, but with all headers needed by <jh/pod>.
cmake -S . -B build-no-throw -DCMAKE_BUILD_TYPE=Release \
  -DJH_TOOLKIT_COMPONENTS=jh-no-throw

# Non-IPC toolkit, including tiny-test/simple-cucumber dependencies.
cmake -S . -B build-base -DCMAKE_BUILD_TYPE=Release \
  -DJH_TOOLKIT_COMPONENTS=base

# Combine components. The same component may be listed more than once.
cmake -S . -B build-tests-ipc -DCMAKE_BUILD_TYPE=Release \
  -DJH_TOOLKIT_COMPONENTS="jh-test-enabled;jh-ipcs;jh-test-enabled"
```

`base` excludes the IPC headers. In that profile, `<jh/sync>` remains the same installed header but does not include the IPC aggregate because the target does not define `JH_TOOLKIT_ENABLE_IPCS`. Selecting `jh-ipcs` or `all` makes the target define it. IPC tests are omitted when IPC is disabled; the default `all` profile enables them.

### Supported Emscripten wasm32 profile and tests

Emscripten wasm32 is the supported 32-bit target. The complete `base` component
is supported. JH-Toolkit's IPC APIs coordinate separate processes, a model that
does not apply inside a wasm instance; their absence is a platform boundary,
not incomplete support. The CI test profile also selects `jh-test-enabled` to
include the test-framework dependencies.

In an Emscripten SDK shell, run:

```bash
bash tests/tools/test_emscripten.sh
```

For Docker, mount the checkout and run the same script inside the container:

```bash
docker run --rm -v "$PWD:/work" -w /work \
  emscripten/emsdk:7.0.1 \
  bash tests/tools/test_emscripten.sh
```

The script builds the `base,jh-test-enabled` profile with IPC disabled and
runs all registered CTest cases serially through Node.
It enables pthreads, wasm exceptions, access to local feature files, and
64 MB of initial memory. The script passes `JH_GHERKIN_WASM_STACK_SIZE=4MB`
to give only the two Gherkin test runners a larger stack. Without this CMake
variable, those targets use Emscripten's default stack size. Build files stay
in the ignored `build-emscripten/` directory. Set `JH_EMSCRIPTEN_JOBS` to
change build parallelism or `JH_GHERKIN_WASM_STACK_SIZE` to select another
Gherkin stack size.

### 📦 Additive Install Prefixes

Normal installs add or update the selected files in the prefix. They do not remove files installed by an earlier profile. After each install, the package records the actual installed file paths and derives component support from files present on disk. For example, installing `all` and then installing `jh-test-enabled` keeps IPC available if its headers remain in the prefix.

To intentionally replace the tracked JH-Toolkit installation with the current selection, configure with:

```bash
-DJH_TOOLKIT_CLEAN_INSTALL=ON
```

This removes the previously tracked toolkit files before installing the newly selected files.

Installed consumers always link the same target:

```cmake
find_package(jh-toolkit CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE jh::jh-toolkit)
```

Test libraries can request their required subset and CMake checks the installed files:

```cmake
find_package(jh-toolkit CONFIG REQUIRED COMPONENTS jh-test-enabled)
```

### ⚙️ About `jh::jh-toolkit-static`

The **`jh::jh-toolkit-static`** target contains **precompiled implementations** for:

* `immutable_str`
* `runtime_arr` (bit-packed `bool` and byte-based variants)
* `jh::serio` Base64 and URI helpers

RTTI is disabled privately for the toolkit's compiled sources; consumers of
`jh::jh-toolkit-static` do not inherit `-fno-rtti`. Release builds also use
these optimization flags where supported:

```bash
-O3
-ftree-vectorize
-funroll-loops
-fno-omit-frame-pointer
-Wall -Wextra -Wpedantic
```

The static target keeps these compiled paths under the selected build flags
while preserving the same public API as the header-only target.

---

## 🧠 Notes on Precompiled Translation Units & Platform Semantics

Most components are templates defined in headers. The optional static target precompiles selected `immutable_str`,
`runtime_arr<bool>`, Base64, and URI paths. Link it when you want those paths built with the toolkit's selected flags;
measure performance with your workload before choosing a representation. The [dual-mode header guide](macros/dual_mode_headers.md)
explains how the two delivery forms share definitions.

---

### Notes on Interprocess Coordination (`jh::ipc`) and Windows

The IPC module wraps POSIX-style coordination and provides the same C++ API through Win32 primitives on Windows.
Its OS-level behavior and permission requirements differ by primitive; see the [IPC platform behavior](synchronous/ipc/overview.md#windows-ipc-scope).

---

### Pool synchronization on Windows

Pool templates accept a selectable RW mutex. On MinGW and Windows runtimes, choose one that provides the ordering required
by the pool operations; see [pool platform support](concurrent/overview.md#pool-platform-support) for the observed
runtime gap and the lock requirement.

---

## 🧩 Unified CMake Target Semantics

JH-Toolkit component selections change which headers are installed, not the
name of the user-facing interface target.

The selected install profile determines which headers are available through that target.

### One API — Multiple Delivery Forms

The CMake targets are:

- `jh-toolkit`
- `jh-toolkit-static`

The interface target is always exported as `jh::jh-toolkit`, including minimal
component profiles. `jh::jh-toolkit-static` is also exported when the `base`
component is installed.

Both delivery forms use normal `target_link_libraries` calls.

---

### Installed Package Usage

After installing JH-Toolkit from a source build, consume it as a standard CMake package:

```cmake
find_package(jh-toolkit REQUIRED)

target_link_libraries(my_project PRIVATE jh::jh-toolkit)
```

The target is available for:

* Full and component-limited installs, which provide `jh::jh-toolkit`
* Installs containing `base` or `all`, which also provide `jh::jh-toolkit-static`

The specific internal composition is resolved automatically.

---

### FetchContent Usage (1.4.0+)

Starting from **v1.4.0**, JH-Toolkit can also be consumed directly via
`FetchContent`, without prior installation:

```cmake
FetchContent_Declare(
        JH_Toolkit
        GIT_REPOSITORY https://github.com/JeongHan-Bae/JH-Toolkit.git
        GIT_TAG 1.4.x-LTS
)

FetchContent_MakeAvailable(JH_Toolkit)

target_link_libraries(my_project PRIVATE jh::jh-toolkit)
```

In this mode:

* both `jh-toolkit` and its alias `jh::jh-toolkit` are available
* the toolkit is treated as an **in-tree dependency**
* no lookup via an installed package root is required

The same `jh::jh-toolkit` target can be used for installed and FetchContent builds.

---

## 🧩 Dual-Mode Headers

Selected APIs share definitions between the header-only and static forms. The [dual-mode header guide](macros/dual_mode_headers.md) explains the macros and their use.

---

## 🧪 Debug & FastDebug Modes

| Mode          | Optimization | Debug Info     | Use Case                        |
|---------------|--------------|----------------|---------------------------------|
| **Debug**     | `-O0`        | ✅ Full symbols | Traditional debug               |
| **FastDebug** | `-O2 -g`     | ✅ Partial      | CI-friendly performance testing |

> **FastDebug** helps reveal optimization-related bugs while keeping builds lightweight.

```bash
cmake -B build-debug -DCMAKE_BUILD_TYPE=FastDebug
cmake --build build-debug
ctest --test-dir build-debug --output-on-failure
```

---

## 🧩 Platform & Compatibility Notes

### ❌ Other Platform Validation Limits

| Platform                  | Status                 | Reason                                                         |
|---------------------------|------------------------|----------------------------------------------------------------|
| **MSVC**                  | ❌                      | Incomplete `concepts`, `ranges`, and coroutine semantics       |
| **Other 32-bit targets**  | ⚠️ **Not Validated** | Emscripten wasm32 is the supported 32-bit target; other 32-bit targets have no support commitment |
| **Windows ARM64 (MinGW)** | ⚠️ **Not Guaranteed**  | Incomplete `std::ranges` and coroutine features                |

> ⚠️ For Windows ARM64, use **WSL2 + Ubuntu + GCC** for reliability.

### 📱 Mobile & Embedded

* ⚠️ Embedded and other 32-bit targets are not validated for the support contract. Emscripten wasm32 is supported for the complete `base` component.
* Android and iOS cross-compilation may work via `add_subdirectory()`, but these targets are not validated for the full support contract.
* 📦 Use `jh::pod` for minimal deployment.

---

### 🧠 Notes on MinGW

* Older `mingw64` lacks full C++20 features.
* Use **MSYS2 UCRT64 + GCC 15+** for the primary compiler baseline; documented Windows runtime limitations still apply.

---

### 🧩 Verifying Installation

```cpp
#include <jh/immutable_str>
#include <iostream>

int main() {
    jh::observe_pool<jh::immutable_str<>> pool;
    const auto str = pool.acquire("Hello, Oree!");
    std::cout << str->view() << std::endl;
}
```

```bash
g++ -std=c++20 -I/usr/local/include main.cpp -o test
./test
```

---

## 🧾 Summary

| Category               | Recommended                         |
|------------------------|-------------------------------------|
| **Compiler (Linux)**   | GCC 15+ or upstream LLVM Clang 20+; GCC 13 compatibility through 2029-05-31 |
| **Compiler (macOS)**   | Homebrew LLVM Clang 20+; Apple Clang support is not promised          |
| **Compiler (Windows)** | MSYS2 UCRT64 with GCC 15+; runtime limitations apply                  |
| **CMake**              | ≥ 3.14 for installed consumers; ≥ 3.21 for building the toolkit |
| **System**             | C++20 toolchain required; Emscripten wasm32 supports the complete `base` component |
| **Distribution**       | CMake source install or FetchContent |

---

> 🚀 Build with confidence — JH-Toolkit is tested, modern, and designed for clarity.
