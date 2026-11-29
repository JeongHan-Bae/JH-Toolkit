# ⏱️ **JH-Toolkit — `jh::sync::fifo_timed_mutex` API Reference**

📁 **Header:** `<jh/synchronous/fifo_timed_mutex.h>`<br>
📦 **Namespace:** `jh::sync`<br>
📅 **Version:** 1.4.x (2026)<br>
👤 **Author:** JeongHan-Bae `<mastropseudo@gmail.com>`

<div align="right">

[![Back to README](https://img.shields.io/badge/%20Back%20to%20README-blue?style=flat-square)](../../README.md)
[![Back to Module](https://img.shields.io/badge/%20Back%20to%20Module-green?style=flat-square)](overview.md)

</div>

---

## 🧭 Introduction

`fifo_timed_mutex` adds timed cancellation to the FIFO handoff described in
the [FIFO mutex reference](fifo_mutex.md). It is also available through
`<jh/sync>` and models `jh::concepts::timed_excl_lockable` and
`jh::concepts::timed_mutex_like`.

---

## 🔹 Interface

| Member | Behavior |
|--------|----------|
| `lock()` | Waits until the caller owns the mutex. |
| `try_lock()` | Makes one immediate acquisition attempt. |
| `unlock()` | Transfers ownership to the oldest live waiter, or makes the mutex available. |
| `try_lock_until(deadline)` | Applies the deadline to queued waiting; returns whether ownership was acquired. |
| `try_lock_for(duration)` | Computes a steady-clock deadline; a nonpositive duration makes an immediate attempt. |
| `waiting_count()` | Returns a snapshot of live registered waiters, excluding cancelled slots and the current owner. |

Very large relative durations are capped at the steady clock's maximum time
point to avoid overflowing the deadline calculation. A NaN floating-point
duration makes an immediate attempt.

An already expired deadline makes an immediate `try_lock()` attempt, which may
succeed when the mutex is available. For a
future deadline, the call checks again after MCS admission; if that check
observes expiry, the call returns `false` before granting the business lock.
Admission can delay the return beyond the deadline, and time can advance
after the last check.

---

## 📦 Basic Usage

```cpp
#include <jh/sync>
#include <chrono>

jh::sync::fifo_timed_mutex mutex;
if (mutex.try_lock_for(std::chrono::milliseconds{100})) {
    // Use the protected resource.
    mutex.unlock();
}
```

---

## 🔸 Timeout and Lifetime

Each waiting call owns its condition variable. If its deadline expires before
grant, it clears its own queue slot while holding the queue mutex. `unlock()`
later skips cancelled slots. A grant and a timeout are decided under the same
queue mutex, so a granted waiter returns success even if its deadline has since
passed.

The caller must own the mutex before `unlock()` and finish all calls before
destroying it. See the [ordering and handoff contract](fifo_mutex.md#ordering-and-handoff)
for the shared queue protocol.
