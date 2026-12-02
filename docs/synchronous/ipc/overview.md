# 🛰️ **JH-Toolkit — InterProcess Coordination Module Overview**

📁 **Module:** `<jh/synchronous/ipc.h>`  
📦 **Namespace:** `jh::sync::ipc`  
📍 **Location:** `jh/synchronous/ipc/`  
📅 **Version:** 1.4.x (2026)  
👤 **Author:** JeongHan-Bae `<mastropseudo@gmail.com>`

<div align="right">

[![Back to README](https://img.shields.io/badge/%20Back%20to%20README-blue?style=flat-square)](../../../README.md)
[![Back to Sync](https://img.shields.io/badge/%20Back%20to%20Sync-green?style=flat-square)](../overview.md)

</div>

---

## 🧭 Introduction

`jh::sync::ipc` is the **synchronous IPC subsystem** of the JH-Toolkit.<br>
It exposes a set of **named, globally addressable primitives** (mutexes, conditions, counters, shared memory objects,
and process launchers) that coordinate inter-process workflows without any runtime registries or supervising daemons.

Every primitive is bound to a **compile-time name** and uses OS-level semaphores, shared memory, or Win32 handles to
coordinate processes under its documented platform rules.

The module is available through two headers:

* `#include <jh/synchronous/ipc.h>` — raw namespace `jh::sync::ipc` with the individual helpers.
* `#include <jh/ipc>` — convenience alias (`jh::ipc`) that re-exports the same helpers under a shorter namespace.

This documentation lives in `docs/synchronous/ipc/…` and describes both the module and each primitive.

The design keeps syntax close to in-process synchronization:

* template NTTP strings define the process-level identity
* most process-level primitives are accessed via `::instance()` singletons
* different executables synchronize by instantiating the same compile-time names
* shared objects are pure POD data; each process applies its own local semantics

---

## 🔹 Core Components

| Component                                         | Header                                        | Description                                                                                        |
|---------------------------------------------------|-----------------------------------------------|----------------------------------------------------------------------------------------------------|
| [`limits`](ipc_limits.md)                         | `<jh/synchronous/ipc/ipc_limits.h>`           | Compile-time name and path validation (length, characters, parent-path rules).                     |
| [`process_mutex`](process_mutex.md)               | `<jh/synchronous/ipc/process_mutex.h>`        | Named, timed mutex built on OS semaphores, exposing lock/try-lock/unlink.                          |
| [`process_cond_var`](process_cond_var.md)         | `<jh/synchronous/ipc/process_cond_var.h>`     | Process-visible condition variable with manual wait/notify and optional unlink.                    |
| [`process_counter`](process_counter.md)           | `<jh/synchronous/ipc/process_counter.h>`      | Shared 64-bit counter with relaxed/strong/locked loads plus RMW helpers.                           |
| [`process_shm_obj`](process_shm_obj.md)           | `<jh/synchronous/ipc/process_shm_obj.h>`      | Single POD object mapped into shared memory with fences and explicit locking.                      |
| [`shared_process_mutex`](shared_process_mutex.md) | `<jh/synchronous/ipc/shared_process_mutex.h>` | Reader/writer primitive composed from the other helpers, with optional upgrade support.            |
| [`process_launcher`](process_launcher.md)         | `<jh/synchronous/ipc/process_launcher.h>`     | `std::thread`-like launcher with arguments for executables and scripts, compile-time paths, and strict ownership. |

---

## 🧩 Naming and platform behavior

* **Compile-time naming** — Every primitive requires a `jh::meta::TStr` literal name. Names are validated via
  `limits::valid_object_name`; invalid or over-length identifiers fail at compile time.
* **Path safety** — `process_launcher` accepts only POSIX-like relative paths. `<jh/synchronous/ipc/ipc_limits.h>`
  permits only leading `"../"` segments when `JH_INTERPROCESS_ALLOW_PARENT_PATH == 1`, rejects leading slashes, and
  limits path length to 128 characters. The shorter semaphore-name limit does not apply to paths.
* **Windows privilege** — Shared-memory-backed primitives (`process_counter`, `process_cond_var`, `process_shm_obj`,
  `shared_process_mutex`) use the `Global\\` namespace and may require elevated privileges to create their objects.
  `process_mutex` uses the `Local\\` namespace.
* **High-privilege operations** — Each class supplies a `HighPriv` boolean parameter that gates `unlink()` and
  upgrade-related helpers. Pass `true` only when the process owns the right to remove global objects.

### Windows IPC scope

The supported MinGW compiler provides the same C++ API on Windows. IPC objects there use Win32 handles, and their
operating-system behavior can differ from the POSIX primitives that this module wraps. In particular, the named
`process_mutex` semaphore uses `Local\\`, while shared-memory-backed primitives use `Global\\` objects. Creating some
of those objects can require administrator privileges because of the Windows API permission model. POSIX IPC does not
impose an equivalent administrator requirement on processes coordinating as the same user. This difference comes from
the operating-system APIs; consult each component reference for its Windows behavior and caller requirements.

This IPC-specific scope does not change the compiler support policy or the Windows support of other modules such as the
pools. For toolchains and builds, see the [Build & Platform Guide](../../build.md).

---

## 🧠 Summary

* `jh::sync::ipc` offers compile-time-named IPC primitives based on OS semaphores, shared memory, and
  Win32 handles.
* Naming, hashing, and validation are all enforced by `<jh/synchronous/ipc/ipc_limits.h>`.
* `<jh/ipc>` merely re-exports this module under `jh::ipc`; include it when you want a shorter namespace.
* Every primitive in this module is documented below; follow the navigation links to drill into usage rules.

## 🧭 Navigation

| Resource                          |                                                              Link                                                               |
|-----------------------------------|:-------------------------------------------------------------------------------------------------------------------------------:|
| 🏠 **Back to README**             |         [![Back to README](https://img.shields.io/badge/Back%20to%20README-blue?style=flat-square)](../../../README.md)         |
| 📘 **Back to Sync Overview**      |  [![Back to Sync Overview](https://img.shields.io/badge/Back%20to%20Sync%20Overview-green?style=flat-square)](../overview.md)   |
| 📗 **Go to Limits**               |        [![Go to IPC Limits](https://img.shields.io/badge/Go%20to%20IPC%20Limits-green?style=flat-square)](ipc_limits.md)        |
| 📙 **Go to Process Mutex**        |   [![Go to Process Mutex](https://img.shields.io/badge/Go%20to%20Process%20Mutex-green?style=flat-square)](process_mutex.md)    |
| 📘 **Go to Condition Variable**   |       [![Go to Cond Var](https://img.shields.io/badge/Go%20to%20Cond%20Var-green?style=flat-square)](process_cond_var.md)       |
| 📗 **Go to Process Counter**      |    [![Go to Counter](https://img.shields.io/badge/Go%20to%20Process%20Counter-green?style=flat-square)](process_counter.md)     |
| 📙 **Go to Shared Memory Object** |     [![Go to SHM Object](https://img.shields.io/badge/Go%20to%20SHM%20Object-green?style=flat-square)](process_shm_obj.md)      |
| 📘 **Go to Shared Process Mutex** | [![Go to Shared Mutex](https://img.shields.io/badge/Go%20to%20Shared%20Mutex-green?style=flat-square)](shared_process_mutex.md) |
| 📗 **Go to Process Launcher**     |        [![Go to Launcher](https://img.shields.io/badge/Go%20to%20Launcher-green?style=flat-square)](process_launcher.md)        |
