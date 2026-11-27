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
| **System ABI**               | Itanium C++ ABI | `std::size_t` follows target width; WebAssembly builds are exploratory |

---

### 🧠 Supported Toolchains

The primary compiler families are **GCC 15+** and **upstream LLVM Clang 20+**.
Apple Clang uses a separate version scheme. Apple Clang, including version 15
and newer, is outside the support commitment.

| Platform           | Primary toolchain                                   | Scope |
|--------------------|-----------------------------------------------------|-------|
| **Linux**          | GCC 15+ or upstream LLVM Clang 20+                  | Full build and test coverage |
| **macOS (Darwin)** | Homebrew LLVM Clang 20+                             | Install with `brew install llvm@20` |
| **Windows**        | MSYS2 UCRT64 with GCC 15+                           | API contract applies; documented runtime limitations remain |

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

`base` excludes the IPC headers. In that profile, `<jh/sync>` remains the same installed header but does not include the IPC aggregate because the target does not define `JH_TOOLKIT_ENABLE_IPCS`. Selecting `jh-ipcs` or `all` makes the target define it. IPC tests and examples are omitted when IPC is disabled; the default `all` profile enables them.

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

JH-Toolkit is **primarily a template-based library**.
Most components are fully defined in headers and instantiated at the point of use.

As a result, the number of precompiled translation units (TUs) is intentionally minimal.

---

### Precompiled Components (Very Limited Scope)

At present, the precompiled TUs cover:

- `immutable_str`
- `runtime_arr<bool>` (bit-packed / compressed representation)
- `runtime_arr<bool, runtime_arr_helper::bool_flat_alloc>`  
  (flat, non–bit-packed representation)
- `jh::serio` Base64 and URI helpers

Other template components are instantiated at their use sites.

---

### Performance Expectations

Because the library is predominantly template-based:

- The **performance difference between header-only usage and static linkage**
  is generally **small**.
- Static linkage mainly exists to:
    - stabilize optimization flags
    - avoid suboptimal user build configurations
    - provide predictable code generation for a few hot paths

If you encounter a performance bottleneck with:

```cpp
jh::runtime_arr<bool>   // bit-packed representation
````

you may consider:

1. Linking against `jh::jh-toolkit-static`, or
2. Switching to the flat representation:

```cpp
jh::runtime_arr<bool, jh::runtime_arr_helper::bool_flat_alloc>
```

If performance remains problematic after these adjustments,
it is usually an indication of **algorithmic or logical issues**,
rather than a limitation of the container itself.

---

### Notes on Interprocess Coordination (`jh::ipc`) and Windows

The **interprocess coordination subsystem (`jh::ipc`)**
is designed around **POSIX semantics**.

On Windows:

* The API is provided for **development and modeling purposes**
* Exact semantic equivalence with POSIX is **not guaranteed**

#### Permission Model Differences (Affects `jh::ipc`)

Windows enforces a split namespace:

* **Semaphores** typically depend on the **Local** namespace
* **Shared memory** typically depends on the **Global** namespace

Using incompatible combinations (for example,
`Global` semaphores or `Local` shared memory)
results in immediate failure.

As a consequence:

* Some interprocess coordination scenarios may require
  **administrator privileges**
* The Windows permission model is fundamentally different from POSIX
  and is not always expressive enough to emulate it faithfully

---

### Runtime Model Differences on Windows

Certain runtime behaviors on Windows differ significantly
from typical POSIX environments, especially under high concurrency.

Known limitations include:

* `std::weak_ptr::lock()` may succeed transiently
  on logically expired objects under heavy contention
* `std::shared_ptr`–related operations may occasionally stall or freeze
  due to scheduler jitter or runtime instability

These behaviors primarily affect components such as:

* `jh::observe_pool`

They are not design goals of the toolkit,
but limitations imposed by the underlying runtime environment.

---

### Platform Recommendation

For the full behavioral guarantees of JH-Toolkit, prefer Linux with GCC 15+ or
upstream LLVM Clang 20+, or macOS with Homebrew LLVM Clang 20+.

If you only rely on a **restricted subset**, such as:

* the `jh-no-throw` component profile
* POD types and layout-stable utilities

then Windows usage is generally acceptable.

Some behaviors provided on Windows are **engineering approximations**,
intended for development convenience rather than semantic identity.

---

## 🧩 Unified CMake Target Semantics

JH-Toolkit component selections change which headers are installed, not the
name of the user-facing interface target.

From the user's perspective, they all expose the **same public API surface**.

### One API — Multiple Delivery Forms

The CMake targets are:

- `jh-toolkit`
- `jh-toolkit-static`

The interface target is always exported as `jh::jh-toolkit`, including minimal
component profiles. `jh::jh-toolkit-static` is also exported when the `base`
component is installed.

They do **not** require different usage patterns at the CMake level.

---

### Installed Package Usage

After installing JH-Toolkit from a source build, consume it as a standard CMake package:

```cmake
find_package(jh-toolkit REQUIRED)

target_link_libraries(my_project PRIVATE jh::jh-toolkit)
````

This applies **equally** to:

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

### Summary

| Acquisition Method | Target to Link   | Notes                                      |
|--------------------|------------------|--------------------------------------------|
| CMake install      | `jh::jh-toolkit` | Source-built package installed to a prefix |
| FetchContent       | `jh::jh-toolkit` | In-tree / vendored usage (1.4.0+)          |

> **Do not choose targets based on API differences.**
> The choice only affects **how the toolkit is obtained**, not **how it is used**.

---

## ⚙️ CMake Integration Example

```cmake
cmake_minimum_required(VERSION 3.14)
project(my_project LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(jh-toolkit REQUIRED)

add_executable(my_project main.cpp)
target_link_libraries(my_project PRIVATE jh::jh-toolkit)          # Selected header components
# or
target_link_libraries(my_project PRIVATE jh::jh-toolkit-static)   # Available with base/all
```

---

## 🧩 Dual-Mode Headers

`jh-toolkit` provides a set of **dual-mode headers** under
[`include/jh/macros/`](macros/dual_mode_headers.md) — mainly:

* `header_begin.h`
* `header_end.h`

### ⚙️ Motivation & Advantages

With **dual-mode headers**, JH-Toolkit eliminates code duplication between header-only and compiled modes.

> 🧠 **Write once, use twice.**

| Without Dual-Mode        | With Dual-Mode             |
|--------------------------|----------------------------|
| Two separate definitions | One unified source         |
| Divergent code paths     | Guaranteed synchronization |
| Manual inline management | Automatic via macros       |

### 🧰 Using Independently

1. Copy `header_begin.h` and `header_end.h`
2. Keep Apache 2.0 license notice
3. Optionally rename macro prefix `JH_`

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

### ❌ Unsupported Platforms

| Platform                  | Status                 | Reason                                                         |
|---------------------------|------------------------|----------------------------------------------------------------|
| **MSVC**                  | ❌                      | Incomplete `concepts`, `ranges`, and coroutine semantics       |
| **32-bit targets**        | ⚠️ **Not Yet Validated** | WebAssembly build experiments begin in the planned `1.5.0-dev` line; buildability is not guaranteed |
| **Windows ARM64 (MinGW)** | ⚠️ **Not Guaranteed**  | Incomplete `std::ranges` and coroutine features                |

> ⚠️ For Windows ARM64, use **WSL2 + Ubuntu + GCC** for reliability.

### 📱 Mobile & Embedded

* ⚠️ Embedded and 32-bit targets are not yet validated. WebAssembly build experiments are planned for `1.5.0-dev`; buildability is not guaranteed today.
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
| **CMake**              | ≥ 3.21                                                               |
| **System**             | C++20 toolchain required; WebAssembly buildability is not guaranteed |
| **Distribution**       | CMake source install or FetchContent |

---

> 🚀 Build with confidence — JH-Toolkit is tested, modern, and designed for clarity.
