# ⏱️ **JH-Toolkit — `jh::sync::fifo_admission` API Reference**

📁 **Header:** `<jh/synchronous/fifo_admission.h>`<br>
📦 **Namespace:** `jh::sync`<br>
📅 **Version:** 1.4.x (2026)<br>
👤 **Author:** JeongHan-Bae `<mastropseudo@gmail.com>`

<div align="right">

[![Back to README](https://img.shields.io/badge/%20Back%20to%20README-blue?style=flat-square)](../../README.md)
[![Back to Module](https://img.shields.io/badge/%20Back%20to%20Module-green?style=flat-square)](overview.md)

</div>

---

## 🧭 Introduction

`fifo_admission` is an MCS gate for short registration sections. It orders
successful requests by their atomic enqueue operations and is also available
through `<jh/sync>`.

Unlike `std::mutex`, whose waiting-request order is not exposed or guaranteed,
the MCS exchange returns a predecessor node. That address links each request
to its successor. **Atomic modification order determines admission order; the
MCS handoff protocol executes it.** FIFO refers to the linearization order of
atomic enqueue operations, not the physical time at which threads call
`guard()`.

---

## 🔹 Interface

| Member | Behavior |
|--------|----------|
| `guard()` | Waits for admission and returns an owning `guard_type`. |
| `try_guard()` | Returns immediately; the Guard converts to `false` when admission was unavailable. |
| `guard_type` destructor | Releases admission to the successor. |

The Guard embeds its MCS node and cannot be copied or moved. Its node uses
C++20 binary semaphores for predecessor linkage and admission grant. The
Guard covers registration, not the caller's business critical section.

---

## 🔸 MCS Handoff Protocol

1. A successful `tail_.exchange()` places the new node after its returned
   predecessor. If the predecessor's compare-exchange clears the tail first,
   there is no successor. Otherwise it waits on its own `linked` semaphore.
2. The successor stores its address in the predecessor's `next` and then
   releases `linked` as its final access to the predecessor node. The
   predecessor acquires `linked` before reading `next` and destroying that
   node. This also resolves the exchange-before-link race: the successor
   releases `linked` before it waits on `granted`.
3. The predecessor releases the successor's `granted` semaphore as its final
   access to the successor node. The successor acquires `granted` before
   entering registration or allowing its Guard to be destroyed.
4. A failed `try_guard()` compare-exchange changes no queue state. Its Guard
   has no owner, so destruction performs no handoff.

The `next` store precedes `linked.release()`; its value is visible after
`linked.acquire()`. Writes in the predecessor's registration section precede
`granted.release()` and are visible after `granted.acquire()`.
Each node has at most one predecessor and one linked successor, so each
semaphore receives at most one release and one acquire.
[C++20 semaphore operations](https://eel.is/c++draft/thread.sema) provide the
atomic handoffs. [WG21 P2616R4](https://www.open-std.org/jtc1/sc22/wg21/docs/papers/2023/p2616r4.html)
explains why an atomic `store()` followed by a separate `notify_one()` would
have a different node-lifetime race.

Standard semaphore operations may report a system error. `guard()` and Guard
destruction are `noexcept`, so such an error terminates the process instead
of unwinding an MCS node that may already be linked.

---

## 🔸 Lifetime

`fifo_admission` must outlive every Guard created from it and every call using
it. Under this API's contract, destroying the admission object while a Guard
or call remains active is undefined behavior.

```cpp
#include <jh/sync>

void register_request() {
    jh::sync::fifo_admission admission;
    {
        auto guard = admission.guard();
        // Register a request.
    } // Guard leaves scope.
} // Admission leaves scope.
```

For multiple threads, finish each thread using the admission object before
that object leaves scope. See the [FIFO mutex reference](fifo_mutex.md) for
queue handoff built on this gate.
