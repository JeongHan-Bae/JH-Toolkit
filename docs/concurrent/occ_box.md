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
template<typename T, bool MultiOperation = JH_OCC_ENABLE_MULTI_OPERATION>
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

    source.write_ptr([](const std::shared_ptr<const int>& current) {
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

`occ_box` uses optimistic snapshots and a short atomic commit gate when
multi-box transactions are enabled.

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

A failed Gate attempt consumes a bounded retry attempt but retains its candidate
while the captured State is still current. A failed State CAS discards that
candidate and repeats the callback. Blocking writes yield while the original
Gate is busy; no semaphore or FIFO queue is added.

---

## ⚙️ Control and Access

All access to an `occ_box<T>` is mediated through **user-provided callables**.
Each API imposes **strict semantic and type requirements** on the callable `f`.
These constraints are intentional and fundamental to the OCC model.

---

### 📖 Read Access

#### `read(f, retry_hook, args...)`

```cpp
template<typename F, typename RetryHook = std::nullptr_t, typename... Args>
requires
    jh::conc::detail::valid_retry_hook<RetryHook> &&
    std::invocable<F&, const T&, Args&...> &&
    (!std::same_as<std::invoke_result_t<F&, const T&, Args&...>, void>)
auto read(F&& f, RetryHook&& retry_hook = nullptr, Args&&... args) const;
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

* Reads Epoch, State, then Epoch again before invoking the callback
* Validates both State identity and Epoch after the callback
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

* diagnostic bookkeeping that does not alter application state
* logging that does not depend on a successful read

Use the Retry Hook for a pause intended to occur between read attempts. Sleeping
inside the business callable starts after snapshot capture and extends the
window in which that snapshot can become stale.

---

#### `try_read(f, retries, retry_hook, args...)`

```cpp
template<typename F, typename RetryHook = std::nullptr_t, typename... Args>
requires
    jh::conc::detail::valid_retry_hook<RetryHook> &&
    std::invocable<F&, const T&, Args&...> &&
    (!std::same_as<std::invoke_result_t<F&, const T&, Args&...>, void>)
std::optional<R> try_read(F&& f, std::uint16_t retries = 1,
                          RetryHook&& retry_hook = nullptr, Args&&... args) const;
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

#### `write(f, retry_hook, args...)`

```cpp
template<typename F, typename RetryHook = std::nullptr_t, typename... Args>
requires
    jh::conc::detail::valid_retry_hook<RetryHook> &&
    std::invocable<F&, T&, Args&...> &&
    std::same_as<std::invoke_result_t<F&, T&, Args&...>, void>
void write(F&& f, RetryHook&& retry_hook = nullptr, Args&&... args);
```

**Callable signature**

```cpp
void f(T&, Args...)
```

**Semantics**

* Loads the current state
* **Deep-copies** the underlying `T`
* Applies `f` to the copy
* Attempts a conditional State replacement after preparing the candidate
* Retries indefinitely until success

**Key properties**

* The original object is never mutated
* Readers never observe intermediate state
* Returns after a successful commit; contention can cause repeated retries

---

#### `try_write(f, retries, retry_hook, args...)`

```cpp
template<typename F, typename RetryHook = std::nullptr_t, typename... Args>
requires
    jh::conc::detail::valid_retry_hook<RetryHook> &&
    std::invocable<F&, T&, Args&...> &&
    std::same_as<std::invoke_result_t<F&, T&, Args&...>, void>
bool try_write(F&& f, std::uint16_t retries = 1,
               RetryHook&& retry_hook = nullptr, Args&&... args);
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

* Commit attempts are bounded; a caller-supplied Hook can delay return
* Caller decides fallback or retry strategy

---

### 🔁 Write Access (Pointer-Based)

#### `write_ptr(f, retry_hook, args...)`

```cpp
template<typename F, typename RetryHook = std::nullptr_t, typename... Args>
requires
    jh::conc::detail::valid_retry_hook<RetryHook> &&
    std::invocable<F&, const std::shared_ptr<const T>&, Args&...> &&
    std::convertible_to<
        std::invoke_result_t<F&, const std::shared_ptr<const T>&, Args&...>,
        std::shared_ptr<const T>
    >
void write_ptr(F&& f, RetryHook&& retry_hook = nullptr, Args&&... args);
```

**Callable signature**

```cpp
std::shared_ptr<const T> f(const std::shared_ptr<const T>&, Args&...)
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

#### `try_write_ptr(f, retries, retry_hook, args...)`

```cpp
template<typename F, typename RetryHook = std::nullptr_t, typename... Args>
requires
    jh::conc::detail::valid_retry_hook<RetryHook> &&
    std::invocable<F&, const std::shared_ptr<const T>&, Args&...> &&
    std::convertible_to<
        std::invoke_result_t<F&, const std::shared_ptr<const T>&, Args&...>,
        std::shared_ptr<const T>
    >
bool try_write_ptr(F&& f, std::uint16_t retries = 1,
                   RetryHook&& retry_hook = nullptr, Args&&... args);
```

**Callable signature**

```cpp
std::shared_ptr<const T> f(const std::shared_ptr<const T>&, Args&...)
```

**Semantics**

* Pointer-based replacement
* Bounded retry count
* Returns `false` on failure instead of spinning

---

### 🔁 Retry and contention

`try_write` and `try_write_ptr` bound the number of attempts and report failure.
The corresponding `write` operations retry internally. A callback may execute
more than once after State invalidation, so keep one-time external side effects
outside the callback. Retryable callables and arguments are invoked as stable
lvalues on each execution.

### Retry Hook

All six retrying member APIs accept an optional Hook in a fixed position:
`read(f, hook, args...)`, `try_read(f, retries, hook, args...)`, and the same
forms for copy and pointer writes. The default is `nullptr`. The Hook must be
callable as a stable lvalue with no arguments and return exactly `void`; a
move-only callable is accepted. Null function pointers and empty
`std::function<void()>` objects are skipped.

A nonempty Hook runs only after a failed formal attempt when another attempt
remains. It runs after the attempt releases its Gate and discards its candidate
and snapshot. The next attempt captures a fresh stable snapshot after the Hook
finishes. Its exception propagates, with no candidate published. A read attempt
that consumes a retry slot because stable snapshot acquisition failed can also
trigger the Hook; internal probes that consume no slot do not. `apply_to()` is
single-attempt and has no Retry Hook.

The default or an empty Hook retains Gate Busy candidate reuse. A nonempty
Hook ends the current attempt even when the State has not changed, so the next
attempt prepares a new candidate. The library adds no sleep or retry policy.
The existing internal `yield()` calls remain part of the current synchronization
path.

```cpp
int delta = 2;
box.try_write(
    [](int& value, int& amount) { value += amount; },
    3,
    [] { std::this_thread::yield(); },
    delta);
```

Business arguments are always after the Hook position. Without a Hook, use
`nullptr` before those arguments: `box.write(operation, nullptr, delta)` or
`box.try_write(operation, 3, nullptr, delta)`. This fixed position is an
intentional source compatibility change; an old business argument that itself
has a `void()` call operator can otherwise be mistaken for a Hook.

---

### 🔎 Summary of Callable Signatures

| API                          | Required callable signature                              |
|------------------------------|----------------------------------------------------------|
| `read`, `try_read`           | `R(const T&, Args...)`, `R ≠ void`                       |
| `write`, `try_write`         | `void(T&, Args...)`                                      |
| `write_ptr`, `try_write_ptr` | result convertible to `std::shared_ptr<const T>` from `(const std::shared_ptr<const T>&, Args&...)` |

These constraints are **not cosmetic** — they encode the OCC model directly into the type system.

---

## 🔁 Multi-box Transactions — MultiOperation

`occ_box<T>` defaults to `occ_box<T, JH_OCC_ENABLE_MULTI_OPERATION>`. The macro
selects the default template argument in each translation unit; the class
template definition itself is independent of the macro. Explicit
`occ_box<T, true>` and `occ_box<T, false>` specializations can coexist.

Six transaction APIs are available when every participating box has
`MultiOperation == true`:

```cpp
read_from(reads, operation);                  // one consistent read attempt
try_read_from(reads, operation, retries, hook); // bounded attempts
apply_to(writes, operations);                 // one write attempt
try_apply_to(writes, operations, retries, hook);
apply_from_to(reads, writes, operation);      // one read-write attempt
try_apply_from_to(reads, writes, operation, retries, hook);
```

Each collection is a nonempty tuple-like object such as `std::tuple`,
`std::pair`, `std::array`, or a custom type with `tuple_size`, `tuple_element`,
and ADL `get<I>()`. A collection element must be an lvalue Box reference or
`std::reference_wrapper` to an existing Box. Read sets may include const Boxes
and repeat a Box; write sets require mutable Boxes and reject duplicates with
`std::invalid_argument`. A Box in both the read and write sets is acquired and
captured once. Empty collections and disabled-policy Boxes are rejected during
constraint checking.

Every tuple-like `get<I>()` used by these APIs must be declared `noexcept` for
the value category actually forwarded by the API. Otherwise, the call is
rejected during constraint checking. Business Callable and
candidate-construction exceptions retain their documented propagation behavior.
Within each transaction attempt, repeated `get<I>()` calls for a read or
write collection must designate the same Box identity. Changing that identity
is undefined behavior; the library does not check it dynamically.

> **Note**
>
> `JH_OCC_ENABLE_MULTI_OPERATION` selects the default `MultiOperation` template
> argument. It is a compile-time configuration macro.
>
> It can be overridden by:
>
> * defining it **before including** `<jh/concurrent/occ_box.h>`, or
> * passing `-DJH_OCC_ENABLE_MULTI_OPERATION=0` to a translation unit's compiler command
>
> When set to `0`, `occ_box<T>` means `occ_box<T, false>` and `apply_to` is
> unavailable for that specialization. Explicit `occ_box<T, true>` remains
> available in the same translation unit.

All participating Boxes must use `MultiOperation == true`. The value-based and
`shared_ptr`-based operation styles also cannot be mixed in one call.

The former `JH_OCC_ENABLE_MULTI_COMMIT` macro and `multi_commit_enabled`
member have been replaced by `JH_OCC_ENABLE_MULTI_OPERATION` and
`multi_operation_enabled`. This is a source and configuration breaking change.
The old macro is ignored; callers must update compiler definitions and source.

### Signature Constraints (Strict)

* the write set and operation collection have the same compile-time extent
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
std::shared_ptr<const T>(const std::shared_ptr<const T>&)
```

* Best for:

    * large or complex objects
    * avoiding deep copy
* Recommended when mixing object sizes

---

### Transaction Semantics

* Write participants publish as one transaction; each read participant is captured consistently with that transaction
* If a Gate is busy:

    * the entire transaction fails
    * ordinary APIs do not retry; `try_` APIs make at most `retries` attempts
* `retries == 0` means one attempt
* the optional `void()` Retry Hook runs only between failed attempts, without
  any transaction Gate held; the library adds no default backoff
* once all Gates are acquired, an unexpected State validation failure throws
  `std::logic_error` and is not retried
* Repeating the same Box in one transaction throws `std::invalid_argument`

### Consistent read and read-write

`read_from(reads, f)` calls `f(const T1&, const T2&...)` under every unique
read Gate and returns `std::optional<U>`. A busy Gate returns `std::nullopt`.
`U` must be a storable, move-constructible object; `void` and reference
results, as well as `std::nullopt_t` and `std::in_place_t`, are rejected by
constraints. Non-owning results such as `string_view`
do not keep the old State alive after the transaction ends. Reads do not
change versions or publication Epochs.

`apply_from_to(reads, writes, f)` calls one `f(const R1&, const R2&...)`
under all unique Gates. It expects a tuple-like value with one non-reference
element per write Box. Each element constructs a new value or supplies a
non-null pointer convertible to `std::shared_ptr<const T>`. An element whose
type is exactly the target Box's `T` selects value mode. Otherwise pointer
conversion takes priority over value construction. All write outputs in one
transaction must use the same mode. A null pointer throws
`std::invalid_argument` before publication.
The returned tuple-like object must have a non-throwing destructor; an object
that could throw while being destroyed is rejected by the API constraints.

```cpp
auto total = jh::conc::read_from(std::tie(a, b),
    [](const int& x, const int& y) { return x + y; });

bool transferred = jh::conc::apply_from_to(std::tie(a, b), std::tie(a, b),
    [](const int& x, const int& y) {
        return std::pair{x - 10, y + 10};
    });
```

All transaction APIs obtain every Gate before loading business State or
invoking a business Callable. A failed Gate attempt never consumes the
Callable; once the business phase starts it is invoked at most once. Lvalue
callables keep their lvalue category, and rvalue-only callables are supported.
Callbacks must not recursively write a participating Box or acquire its Gate
through another MultiOperation call. External side effects are not rolled back.

### Commit Coordination

When multi-operation is enabled, each box has a commit gate. A single-box writer
reserves the gate only for its state replacement. A multi-box transaction
reserves every participating gate through validation and commit. Conflicting
writers retry or return `false`; readers validate the publication Epoch and
State. Gate contention alone does not require the writer to reconstruct its
candidate. User callbacks must not recursively mutate a box participating in
their transaction.

Published data is immutable. Callers must stop modifying any external mutable
alias after publication, including shallow shared resources and `mutable`
members. Assignments publish a fresh State wrapper with the target's next
version; the source is unchanged. Null initial and pointer-update candidates
throw `std::invalid_argument`.

The concurrency unit test pauses a caller-supplied callback after the gates
are reserved, then runs a conflicting operation at that known point. It checks
rejection, gate ownership, retries, exception cleanup, and post-commit reads.
Repeating transactions can supplement this test but cannot prove those rules
without controlling the interleaving.

---

## Usage Guidance

`occ_box` supports versioned immutable snapshots, atomic replacement writes,
and coordinated multi-box transactions. It is suitable when state updates can
be prepared as new values or pointers and callers can handle explicit retry
results under contention.

Reads perform atomic snapshot loads and validation. Value writes allocate and
copy a candidate; pointer writes avoid copying the underlying `T`. Multi-box
operations reserve their participants' Gates during preparation and
publication. The useful performance measure depends on object size, callback
cost, read/write mix, and contention, so benchmark the intended workload.

---

## Mental Model Advantage

The API keeps the concurrency rules local:

* no lock ordering
* no partial states
* no memory-order juggling
* retry logic is explicit and local

## Summary

* `occ_box` stores versioned state in `jh::atomic::shared_ptr`
* reads use consistent atomic snapshots
* writes publish newly prepared states atomically
* multi-box transactions reserve participant Gates during preparation and publication
* bounded failure handling and optional contention backoff are caller-defined

## Migration notes

The pointer callbacks for `write_ptr`, `try_write_ptr`, and pointer-based
`apply_to` now receive `const std::shared_ptr<const T>&`. Their result must be
convertible to `std::shared_ptr<const T>` and must be non-null. A
`std::shared_ptr<T>` result remains accepted. Published objects must not be
modified through another mutable alias.

Copy and move assignment can allocate a fresh State wrapper, so they can now
propagate allocation exceptions. Each assignment advances the destination
version once and leaves the source unchanged. Retryable callbacks and arguments
are invoked as stable lvalues on each execution. A bounded retry count applies
to commit attempts; a busy Gate can reuse a candidate without invoking its
callback again.

Retry Hook adds the fixed positional argument described above. Existing calls
that pass business arguments must insert `nullptr` or supply a Hook at that
position. Calls with no business arguments keep their existing form.

---

See [Atomic shared pointer slots](../atomic/shared_ptr.md) for the storage
implementation and lock-free query. The complete `read()` operation has no
wait-free guarantee.
