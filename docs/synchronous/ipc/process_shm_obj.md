# 🛰️ **JH-Toolkit — `jh::sync::ipc::process_shm_obj` API Reference**

_`IPC` stands for **InterProcess Coordination**_

📁 **Header:** `<jh/synchronous/ipc/process_shm_obj.h>`  
📦 **Namespace:** `jh::sync::ipc`  
📅 **Version:** 1.4.x (2026)  
👤 **Author:** JeongHan-Bae `<mastropseudo@gmail.com>`

<div align="right">

[![Back to README](https://img.shields.io/badge/%20Back%20to%20README-blue?style=flat-square)](../../../README.md)
[![Back to Sync](https://img.shields.io/badge/%20Back%20to%20Sync-green?style=flat-square)](../overview.md)
[![Back to Module](https://img.shields.io/badge/%20Back%20to%20Module-orange?style=flat-square)](overview.md)

</div>

---

## 🧭 Overview

`jh::sync::ipc::process_shm_obj<"name", T, HighPriv>` is a **cross-process shared-memory container**
that stores **one instance of a POD-like data structure `T`** in an OS-named shared-memory region.

It holds an application-defined record; `process_counter` separately holds a fixed numeric state.

* All participating processes map the **same physical memory**.
* Synchronization is **explicit and mandatory**.
* The mapped type must satisfy the documented POD-like constraints.

---

## 🎯 Standard Library Correspondence

`std::atomic<T>` is a useful comparison for shared state, but `process_shm_obj<T>` does not provide atomic loads or
stores of `T`. Callers use the inter-process mutex for a consistent snapshot.

### Conceptual mapping

| Aspect     | `std::atomic<T>`               | `process_shm_obj<T>`           |
|------------|--------------------------------|--------------------------------|
| Scope      | Single process                 | Multiple processes             |
| Storage    | Process-local memory           | OS-named shared memory         |
| Atomicity  | Implicit (lock-free or locked) | Explicit (inter-process mutex) |
| Lifetime   | Object lifetime                | OS-managed                     |
| Identity   | Per-instance                   | Per-name (singleton)           |

---

## Optional business model

An application may copy a locked POD snapshot into a process-local DTO, validate it there, and keep domain behavior in
a separate object. This is one way to keep the shared-memory record small; it is an application design choice, not a
requirement of `process_shm_obj`.

---

## 🧱 Type Requirements (Hard Constraint)

The stored type `T` must satisfy:

```cpp
jh::pod::cv_free_pod_like
```

This means:

* Trivially copyable
* Trivially constructible and destructible
* Standard layout
* `T` itself has no top-level `const` or `volatile` qualifier

The concept checks these type traits and top-level qualifiers. It does not
validate application-level invariants or whether nested fields are suitable
for sharing between processes.

See: [`jh::pod::cv_free_pod_like`](../../pods/pod_like.md#cv_free_pod_liket)

This is a **compile-time enforced rule**, not a guideline.

---

## ⚠️ Semantic Restrictions (Not POD Rules)

The following restrictions are **not POD violations**.
They are **semantic constraints imposed by cross-process sharing**.

### What is *allowed* by POD rules, but **must not be used here**

The following are **legal POD constructs** in general C++ usage:

* raw pointers
* process-local handles
* view types (spans, string views, etc.)

However:

> **They must not appear inside `process_shm_obj<T>`**

### Why

* A pointer value is only meaningful in the address space of the process that wrote it.
* View types describe memory that exists **outside** the shared region.
* Handles and descriptors are process-local resources.

This is **not enforced by the type system**.
It is a **discipline enforced by design**.

> `process_shm_obj` stores **pure data**, not references to reality.

---

## 🧊 Relationship with `jh::pod`

Most **non-view** types in `jh::pod` are valid building blocks:

* `array`
* `pair`
* `tuple`
* `optional`
* `bitflags`
* user-defined POD structs

View types (`span`, `string_view`, `bytes_view`) are POD,
but **should only exist outside the shared region**.

**See:** [`<jh/pod>`](../../pods/overview.md)

---

## 🧱 Naming and Compile-Time Constraints

The template parameter `S` is the **logical name** of the shared object:

```cpp
process_shm_obj<"shared_state", MyPod>
```

Internally, two mutexes are created:

* `process_mutex<S>` — initialization guard
* `process_mutex<S + ".loc">` — access lock

To reserve space for `".loc"`:

```cpp
limits::valid_object_name<S, limits::max_name_length - 4>()
```

Users **must not define** mutexes with these names manually.

**See:** [`valid_object_name`](ipc_limits.md)

---

## 🔧 Access and Synchronization

### Accessors (no synchronization)

| Member                    | Description                |
|---------------------------|----------------------------|
| `ptr()`                   | Pointer to shared object   |
| `ref()`                   | Reference to shared object |
| `operator->`, `operator*` | Convenience                |

These **do not synchronize**.

---

### Explicit locking for concurrent access

```cpp
auto& shm = process_shm_obj<"state", T>::instance();

{
    std::lock_guard guard(shm.lock());
    shm.ref().field = new_value;
    process_shm_obj<"state", T>::flush_release();
} // lock released here
```

**Key rule**:

> `flush_release()` must occur **before the lock is released**.

---

### Read-side snapshot

When a read can overlap a write, take the same lock before copying:

```cpp
T snapshot;
{
    std::lock_guard guard(shm.lock());
    snapshot = shm.ref();
}
```

`flush_acquire()` is available for a caller-defined publication protocol that
already prevents concurrent modification. The fence by itself cannot make the
ordinary `T` read into an atomic snapshot.

---

## ⚙️ Platform Notes

### POSIX (Linux, BSD, Darwin)

* `shm_open` + `mmap`
* No special privileges
* Deterministic semantics

---

### Windows / MSYS2

* `CreateFileMapping` + `MapViewOfFile`
* Uses `Global\\` namespace
* Creating the named object can require elevated privileges under the Windows API permission model

---

For the distinction between compiler support and IPC operating-system behavior, see the
[IPC module overview](overview.md#windows-ipc-scope).

---

## 🔐 Privilege and Unlink Semantics

### `HighPriv`

```cpp
process_shm_obj<"name", T, true>
```

* Enables `unlink()` on POSIX
* Deleted at compile time otherwise

---

### Unlink behavior

* POSIX: `shm_unlink` + internal mutex cleanup
* Windows: automatic cleanup
* Idempotent

---

## 🧬 Lifetime Semantics

* Shared memory created on first `instance()`
* Initialization guarded by `process_mutex<S>`
* Destruction only unmaps local view
* OS performs final reclamation

---

## Read and write coordination

Use the inter-process lock around writes and reads that may overlap writes. A reader can then copy a complete snapshot
while holding the lock. Call `flush_release()` before unlocking after a write; `flush_acquire()` can participate in a
caller-defined visibility protocol, but a fence alone does not protect an ordinary `T` from concurrent modification or
guarantee the newest version.

---

## Summary

* `process_shm_obj<T>` is the **authoritative shared-data primitive**.
* Stores an application-defined POD-like value in named shared memory.
* Explicit locking is **required and intentional**.
* POD rules are **compile-time enforced**.
* Cross-process semantics require **self-discipline**.
* A process-local DTO is an optional application design choice.
