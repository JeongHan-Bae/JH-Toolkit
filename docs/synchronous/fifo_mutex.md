# ⏱️ **JH-Toolkit — `jh::sync::fifo_mutex` API Reference**

📁 **Header:** `<jh/synchronous/fifo_mutex.h>`<br>
📦 **Namespace:** `jh::sync`<br>
📅 **Version:** 1.4.x (2026)<br>
👤 **Author:** JeongHan-Bae `<mastropseudo@gmail.com>`

<div align="right">

[![Back to README](https://img.shields.io/badge/%20Back%20to%20README-blue?style=flat-square)](../../README.md)
[![Back to Module](https://img.shields.io/badge/%20Back%20to%20Module-green?style=flat-square)](overview.md)

</div>

---

## 🧭 Introduction

`fifo_mutex` is a C++20 exclusive mutex whose waiting requests are registered
through [`fifo_admission`](fifo_admission.md), then served in FIFO order. It is
also available through `<jh/sync>` and models `jh::concepts::excl_lockable`.

---

## 🔹 Interface

| Member | Behavior |
|--------|----------|
| `lock()` | Waits until the caller owns the mutex. |
| `try_lock()` | Makes one immediate attempt using the same admission protocol. |
| `unlock()` | Transfers ownership to the oldest live waiter, or makes the mutex available. |
| `waiting_count()` | Returns a snapshot of live registered waiters, excluding the current owner. |

The type cannot be copied or moved. The caller must own it before calling
`unlock()` and must finish every use before destroying it.

---

## Quick Start

```cpp
#include <jh/sync>
#include <mutex>

jh::sync::fifo_mutex mutex;
{
    std::lock_guard lock(mutex);
    // Use the protected resource.
}
```

---

## 🔸 Ordering and Handoff

Let `E(a)` denote request `a`'s atomic tail exchange. Exchanges on one atomic
object have a total modification order. An MCS successor enters registration
only after its predecessor releases admission. Registration therefore follows
the exchange order; thread start time does not establish that order.

While holding the queue mutex, the implementation maintains these invariants:

1. `locked` means ownership belongs to a caller or is reserved for a granted
   waiter.
2. Each live, ungranted waiter has one non-null queue slot in registration
   order.
3. A granted waiter has been removed from the queue; a timed-out waiter has
   cleared its own slot under the queue mutex.

`unlock()` skips cancelled front slots and grants the first live waiter
without clearing `locked`. Only when no live waiter remains does it make the
mutex available. [`fifo_timed_mutex`](fifo_timed_mutex.md) uses the same queue
protocol and adds timeout cancellation. Grant and cancellation are decided
under the same queue mutex.

The [admission node protocol](fifo_admission.md#mcs-handoff-protocol) handles a
successor that has exchanged into the tail but has not yet linked its node.

---

## 🔸 Lifetime and Exceptional Paths

Finish every use of the mutex before its scope ends. See the
[admission lifetime contract](fifo_admission.md#lifetime).

If `deque::push_back()` fails, no waiter was inserted and the exception can
propagate. Failure to acquire the internal queue mutex before registration
also occurs before any waiter is inserted. After registration, failure to
reacquire that mutex terminates the process: the queue still holds a pointer
to the caller's stack waiter, which cannot be cancelled without the mutex.
`unlock()` is `noexcept` and also terminates if its internal mutex acquisition
throws.
