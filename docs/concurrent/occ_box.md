# 🎍 **JH-Toolkit — `jh::conc::occ_box` API Reference**

📁 **Header:** `<jh/concurrent/occ_box.h>`  
📦 **Namespace:** `jh::conc`  
📅 **Version:** 1.4.x (2025)  
👤 **Author:** JeongHan-Bae `<mastropseudo@gmail.com>`

<div align="right">

[![Back to README](https://img.shields.io/badge/%20Back%20to%20README-blue?style=flat-square)](../../README.md)
[![Back to Module](https://img.shields.io/badge/%20Back%20to%20Module-green?style=flat-square)](overview.md)

</div>

---

## 🏷️ Overview

`jh::conc::occ_box<T>` is a **single-value container implementing Optimistic Concurrency Control (OCC)**.

```cpp
template<typename T, bool MultiCommit = JH_OCC_ENABLE_MULTI_COMMIT>
class occ_box;
```

It provides:

* **atomic snapshot-based reads**
* **atomic commit-replace writes**
* **optional atomic multi-box transactions**

Single-box writes commit with CAS. Multi-box transactions coordinate atomic
state publication with commit gates.
No reader ever observes partial or torn writes.

## Quick Start

```cpp
#include <jh/concurrency>

#include <iostream>
#include <memory>
#include <tuple>

int main() {
    jh::conc::occ_box<int> source(10);
    jh::conc::occ_box<int> destination(20);

    source.write_ptr([](const std::shared_ptr<int>& current) {
        return std::make_shared<int>(*current + 2);
    });

    const bool committed = jh::conc::apply_to(
        std::tie(source, destination),
        std::tuple{
            [](int& value) { value -= 3; },
            [](int& value) { value += 3; }
        });

    if (committed) {
        std::cout << source.read([](const int& value) { return value; }) << '\n';
    }
}
```

Callbacks may run again after a conflict. Keep external side effects outside them, and handle a `false` result from `apply_to` according to the caller's retry policy.

`occ_box<T>` can be useful while modeling shared state and its update rules. If
it becomes a measured bottleneck in a particular workload, compare a tailored
state representation and commit protocol against it.

---

## Concurrency Model

`occ_box` uses **optimistic concurrency** instead of locks.

* Readers:

    * take a snapshot
    * run user code
    * validate that no commit intervened
* Writers:

    * build a fresh state
    * attempt atomic replacement
    * retry or fail depending on API

The internal commit protocol uses atomic state operations. User callbacks
must follow the [commit coordination contract](#commit-coordination).

---

## Cost model

Updates construct candidate state and coordinate publication through atomic
shared ownership. Retries can repeat candidate work and may create allocations,
depending on the update API and caller-supplied allocation strategy. This can
matter for high-frequency writes or latency-sensitive paths. Measure the
expected read/write ratio, conflict rate, allocation behavior, and state size
before choosing a different representation.

---

## ⚙️ Control and Access

All access to an `occ_box<T>` is mediated through **user-provided callables**.
Each API imposes **strict semantic and type requirements** on the callable `f`.
These constraints are intentional and fundamental to the OCC model.

---

### 📖 Read Access

#### `read(f, args...)`

```cpp
template<typename F, typename... Args>
requires
    std::invocable<F, const T&, Args...> &&
    (!std::same_as<std::invoke_result_t<F, const T&, Args...>, void>)
auto read(F&& f, Args&&... args) const;
```

**Callable signature**

```cpp
R f(const T&, Args...)
```

where:

* `R` **must not be `void`**
* `Args...` are optional extra parameters
* `f` is invoked on a **snapshot** of `T`

**Semantics**

* Performs a **load → invoke → validate** sequence
* Retries internally until:

    * the snapshot is consistent
    * and no concurrent commit intervened
* Readers use atomic snapshots; the underlying smart pointer operation may use a lock

**Why `void` is forbidden**

A `read()` operation is conceptually a **pure observation of a snapshot**.

Allowing `void` would imply:

* reads used only for side effects
* duplicated side effects on retry
* meaningless behavior under optimistic validation

This is incompatible with OCC.

**Permitted side effects**

Only *auxiliary* side effects are tolerated:

* sleep / backoff bookkeeping
* logging

Even these are acceptable **only because the callable still returns a value**.

---

#### `try_read(f, retries, args...)`

```cpp
template<typename F, typename... Args>
requires
    std::invocable<F, const T&, Args...> &&
    (!std::same_as<std::invoke_result_t<F, const T&, Args...>, void>)
std::optional<R> try_read(F&& f, std::uint16_t retries = 1, Args&&... args) const;
```

**Callable signature**

```cpp
R f(const T&, Args...)
```

(same as `read()`)

**Semantics**

* Identical snapshot semantics to `read()`
* Performs at most `retries` attempts
* `retries == 0` is normalized to **one attempt**
* Returns:

    * `std::optional<R>` on success
    * `std::nullopt` if validation fails every time

**Purity rule**

As with `read()`, pure side-effect-only callables are forbidden.

---

### ✍️ Write Access (Copy-Based)

#### `write(f, args...)`

```cpp
template<typename F, typename... Args>
requires
    std::invocable<F, T&, Args...> &&
    std::same_as<std::invoke_result_t<F, T&, Args...>, void>
void write(F&& f, Args&&... args);
```

**Callable signature**

```cpp
void f(T&, Args...)
```

**Semantics**

* Loads the current state
* **Deep-copies** the underlying `T`
* Applies `f` to the copy
* Attempts to commit via a single CAS
* Retries indefinitely until success

**Key properties**

* The original object is never mutated
* Readers never observe intermediate state
* Returns after a successful commit; contention can cause repeated retries

---

#### `try_write(f, retries, args...)`

```cpp
template<typename F, typename... Args>
requires
    std::invocable<F, T&, Args...> &&
    std::same_as<std::invoke_result_t<F, T&, Args...>, void>
bool try_write(F&& f, std::uint16_t retries = 1, Args&&... args);
```

**Callable signature**

```cpp
void f(T&, Args...)
```

**Semantics**

* Same copy-on-write flow as `write()`
* Bounded by `retries`
* Returns:

    * `true` if committed
    * `false` if all attempts fail

**Guarantee**

* Cannot livelock
* Caller decides fallback or retry strategy

---

### 🔁 Write Access (Pointer-Based)

#### `write_ptr(f, args...)`

```cpp
template<typename F, typename... Args>
requires
    std::invocable<F, const std::shared_ptr<T>&, Args...> &&
    std::same_as<
        std::invoke_result_t<F, const std::shared_ptr<T>&, Args...>,
        std::shared_ptr<T>
    >
void write_ptr(F&& f, Args&&... args);
```

**Callable signature**

```cpp
std::shared_ptr<T> f(const std::shared_ptr<T>&, Args...)
```

**Semantics**

* No deep copy is performed
* The callable constructs a **brand-new object**
* The returned `shared_ptr` is committed atomically
* Retries indefinitely until success

**Intended use**

* Large or expensive-to-copy objects
* Objects with discardable internal state
* Scenarios where rebuilding is cheaper than copying

---

#### `try_write_ptr(f, retries, args...)`

```cpp
template<typename F, typename... Args>
requires
    std::invocable<F, const std::shared_ptr<T>&, Args...> &&
    std::same_as<
        std::invoke_result_t<F, const std::shared_ptr<T>&, Args...>,
        std::shared_ptr<T>
    >
bool try_write_ptr(F&& f, std::uint16_t retries = 1, Args&&... args);
```

**Callable signature**

```cpp
std::shared_ptr<T> f(const std::shared_ptr<T>&, Args...)
```

**Semantics**

* Pointer-based replacement
* Bounded retry count
* Returns `false` on failure instead of spinning

---

### 🔁 Retry and contention

`try_write` and `try_write_ptr` bound the number of attempts and report failure.
The corresponding `write` operations retry internally. A callback may execute
more than once, so keep one-time external side effects outside the callback.

---

### 🔎 Summary of Callable Signatures

| API                          | Required callable signature                              |
|------------------------------|----------------------------------------------------------|
| `read`, `try_read`           | `R(const T&, Args...)`, `R ≠ void`                       |
| `write`, `try_write`         | `void(T&, Args...)`                                      |
| `write_ptr`, `try_write_ptr` | `std::shared_ptr<T>(const std::shared_ptr<T>&, Args...)` |

These constraints are **not cosmetic** — they encode the OCC model directly into the type system.

---

## 🔁 Multi-box Transactions — `apply_to`

`occ_box<T>` defaults to `occ_box<T, JH_OCC_ENABLE_MULTI_COMMIT>`. The macro
selects the default template argument in each translation unit; the class
template definition itself is independent of the macro. Explicit
`occ_box<T, true>` and `occ_box<T, false>` specializations can coexist.

`apply_to` supports **atomic multi-box updates** when every box has
`MultiCommit == true`:

```cpp
bool apply_to(
    std::tuple<Boxes&...> boxes,
    std::tuple<Funcs...>&& funcs
);
```

> **Note**
>
> `JH_OCC_ENABLE_MULTI_COMMIT` selects the default `MultiCommit` template
> argument. It is a compile-time configuration macro.
>
> It can be overridden by:
>
> * defining it **before including** `<jh/concurrent/occ_box.h>`, or
> * passing `-DJH_OCC_ENABLE_MULTI_COMMIT=0` to a translation unit's compiler command
>
> When set to `0`, `occ_box<T>` means `occ_box<T, false>` and `apply_to` is
> unavailable for that specialization. Explicit `occ_box<T, true>` remains
> available in the same translation unit.

Boxes with different `MultiCommit` values cannot be mixed in an `apply_to`
call. All boxes in one call must use `MultiCommit == true`. The value-based and
`shared_ptr`-based operation styles also cannot be mixed in one call.

### Signature Constraints (Strict)

* `sizeof...(Boxes) == sizeof...(Funcs)`
* **exactly one function per box**
* all functions must be **one of two styles**
* **mixing styles is a compile-time error**

---

### Two Mutually Exclusive Modes

#### 1. Copy-based Transaction

* Each box value is deep-copied
* Functions must be:

```cpp
void(T&)
```

* Best for:

    * small types
    * trivially copyable objects
* Changes are isolated until commit

---

#### 2. `shared_ptr`-based Transaction

* Functions construct **new objects directly**
* Functions must be:

```cpp
std::shared_ptr<T>(const std::shared_ptr<T>&)
```

* Best for:

    * large or complex objects
    * avoiding deep copy
* Recommended when mixing object sizes

---

### Transaction Semantics

* All boxes are committed **atomically**
* If **any conflict occurs**:

    * the entire transaction fails
    * **no retry is performed**
* Retry policy is **entirely user-controlled**

### Commit Coordination

When multi-commit is enabled, each box has a commit gate. A single-box writer
reserves the gate only for its state replacement. A multi-box transaction
reserves every participating gate through validation and commit. Conflicting
writers retry or return `false`; readers retry while a multi-box commit holds
the gate. User callbacks must not recursively mutate a box participating in
their transaction.

The concurrency unit test pauses a caller-supplied callback after the gates
are reserved, then runs a conflicting operation at that known point. It checks
rejection, gate ownership, retries, exception cleanup, and post-commit reads.
Repeating transactions can supplement this test but cannot prove those rules
without controlling the interleaving.

---

## Usage Guidance

### When `occ_box` Is a Good Fit

* read-mostly workloads
* low-frequency writes
* write priority matters
* transactional coordination
* prototypes and application-level state

### When It Is Not

Do **not** use `occ_box` for:

* tight loops
* frequent updates
* data-structure–level concurrency
* performance-critical subsystems

---

## Mental Model Advantage

Despite its cost, `occ_box` dramatically simplifies reasoning:

* no lock ordering
* no partial states
* no memory-order juggling
* retry logic is explicit and local

This makes it especially valuable for:

* early-stage systems
* correctness-first code
* coordination logic

---

## Summary

* `occ_box` stores versioned state in `jh::atomic::shared_ptr`
* reads use consistent atomic snapshots
* writes are atomic but allocation-heavy
* multi-box transactions reserve commit gates during validation and publication
* fragmentation is unavoidable
* retry and backoff are explicit user responsibilities

---

See [Atomic shared pointer slots](../atomic/shared_ptr.md) for the storage
implementation and lock-free query. The complete `read()` operation has no
wait-free guarantee.
