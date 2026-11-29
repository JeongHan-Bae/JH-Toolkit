# 🧱 **JH-Toolkit — `jh::runtime_arr` API Reference**

📁 **Header:** `<jh/core/runtime_arr.h>`  
🔄 **Forwarding Header:** `<jh/runtime_arr>`  
📦 **Namespace:** `jh`  
📅 **Version:** **1.4.1 (2026)**
👤 **Author:** JeongHan-Bae `<mastropseudo@gmail.com>`

<div align="right">

[![Back to README](https://img.shields.io/badge/%20Back%20to%20README-blue?style=flat-square)](../../README.md)

</div>

---

## ⚙️ Overview

`jh::runtime_arr<T, Alloc>` is a move-only array whose length is chosen at
runtime. It owns its storage and does not grow or shrink in place. The generic
form stores contiguous elements and supports POD-like and non-POD types.

Unlike `std::vector`, `runtime_arr` is **move-only**: copying is disabled, while
moving transfers ownership of its storage. After a move, the source remains
valid but has an unspecified state, as with standard library containers. Do not
rely on its size or storage until assigning it a new value.

The generic form and the flat boolean form satisfy `std::ranges::range`.
The bit-packed `runtime_arr<bool>` specialization supports range-for iteration
but does not satisfy the standard range concept or expose a `bool*` span.

---

## 🔹 Core Characteristics

| Aspect              | `jh::runtime_arr<T>`                    | `std::vector<T>`  | Note                                      |
|---------------------|-----------------------------------------|-------------------|-------------------------------------------|
| Mutability          | ✅ Mutable elements, no in-place resizing | ✅ Fully mutable   | Move assignment can replace storage       |
| Move / Copy         | Move supported; copy disabled            | ✅ Supported       | Moves transfer storage ownership          |
| Thread Safety       | Concurrent reads without a writer       | Same              | External synchronization for mutation     |
| Memory Layout       | Contiguous `T[]`; packed `bool` uses bits | Contiguous `T[]`  | Packed `bool` has no `bool*` data          |
| Range Compatibility | Generic and flat `bool`: yes; packed `bool`: no | ✅ | Packed `bool` still supports range-for |

---

## Quick Start

`jh::runtime_arr` provides several construction paths, covering fixed-size, raw POD allocation, and range-based
initialization.  
It does **not** behave like `std::vector` — the array cannot grow or shrink in place.
Move assignment can replace its storage and change its size.

```cpp
#include <jh/runtime_arr>
#include <utility>
#include <vector>

jh::runtime_arr<int> one{5};      // One element containing 5.
jh::runtime_arr<int> empty;       // No element storage.
jh::runtime_arr<int> five(5);     // Five value-initialized ints, all zero.
jh::runtime_arr<int> raw(5, jh::runtime_arr<int>::uninitialized);

std::vector<int> values{1, 2, 3};
jh::runtime_arr<int> from_vector(std::move(values));
```

### Notes

From 1.4.0+, `runtime_arr` supports initialization from `std::initializer_list<T>`.

* `runtime_arr<T>(2)` → 2 value-initialized elements
* `runtime_arr<T>()` → empty array with size 0 and no element storage; the packed `bool` specialization is empty too
* `runtime_arr<T>{2}` → single element with value 2

POD types support the **uninitialized allocation path**.  
Once constructed, the container **cannot be copied or resized in place**.
Size construction value-initializes elements, matching `std::vector<T>(n)`
with both default and custom allocation; the explicit `uninitialized` form leaves POD-like
values indeterminate until written. Contiguous element storage and `as_span()` apply
to the generic and flat boolean forms, not the packed boolean form.

## Ownership and allocator example

```cpp
#include <jh/runtime_arr>

#include <cstddef>
#include <memory_resource>
#include <utility>
#include <vector>

int main() {
    std::vector<int> values{1, 2, 3};
    jh::runtime_arr<int> fixed(std::move(values));
    std::vector<int> moved{std::move(fixed)};

    std::byte buffer[256]{};
    std::pmr::monotonic_buffer_resource resource(buffer, sizeof(buffer));
    using Alloc = std::pmr::polymorphic_allocator<int>;
    jh::runtime_arr<int, Alloc> pooled(4, Alloc{&resource});
    pooled[0] = moved[0];
}
```

The conversion back to `std::vector` is explicit and consumes an rvalue array. The PMR array value-initializes its four elements and retains its chosen allocator for destruction.

---

## 🔹 Range Compatibility Example

```cpp
#include <jh/runtime_arr>
#include <ranges>
#include <iostream>

jh::runtime_arr<int> arr{1,2,3,4,5};

auto even = arr.as_span()
           | std::views::filter([](int x){return x % 2 == 0;})
           | std::views::transform([](int x){return x * 10;});

for (int v : even)
    std::cout << v << ' ';
```

Output

```
20 40
```

---

## 🔹 Container Model

```cpp
using value_type        = T;
using size_type         = std::size_t;
using difference_type   = std::ptrdiff_t;
using reference         = value_type&;
using const_reference   = const value_type&;
using pointer           = value_type*;
using const_pointer     = const value_type*;
using iterator          = pointer;
using const_iterator    = const_pointer;
using allocator_type    = detail::rt_arr_alloc_t<T, Alloc>;
```

### Characteristics

* The generic and flat boolean forms use **raw pointer iteration**
* Their iterators satisfy `std::contiguous_iterator`
* No custom iterator layer
* The packed boolean specialization uses proxy iterators and has a separate model

---

## 🔹 POD Acceleration

`runtime_arr` provides specialized fast paths when
`jh::pod::pod_like<T> == true`.

Features:

* raw allocation
* `memset`-based reset
* tight contiguous layout
* no element destruction

---

## 🔹 Dual-Mode Header Integration

`runtime_arr` participates in the **Dual-Mode Header System**.

| Type                              | Header-only | Static Build | Description         |
|-----------------------------------|-------------|--------------|---------------------|
| runtime_arr<T>                    | ✅           | —            | Inline              |
| runtime_arr<bool>                 | ✅           | ⚙️           | Bit-packed          |
| runtime_arr<bool,bool_flat_alloc> | ✅           | ⚙️           | Flat bool           |
| runtime_arr<bool,CustomPolicy>    | ✅           | —            | Generic allocator-based form |

---

## 🔹 Storage and Access Tradeoffs

| Variant                           | Element Access | Storage Layout | Reset Strategy |
|-----------------------------------|----------------|----------------|----------------|
| runtime_arr<T> POD-like            | Direct         | Contiguous `T[]` | `memset` |
| runtime_arr<T> non-POD             | Direct         | Contiguous `T[]` | Element reset |
| runtime_arr<bool>                  | Proxy          | Packed `uint64_t[]` | Clear words |
| runtime_arr<bool,bool_flat_alloc>  | Direct         | Contiguous `bool[]` | `memset` |

The packed boolean form saves space at the cost of bit operations on access.
Performance depends on the operation, array size, and toolchain. Compare
equivalent initialization work when benchmarking the size constructor against
other containers; the explicit `uninitialized` path has different semantics.

---

## 🔸 API Breakdown — `runtime_arr<T>`

| Category       | Member                                                     | Description                               |
|----------------|------------------------------------------------------------|-------------------------------------------|
| Construction   | `runtime_arr()`                                    | Empty array with size 0 and null data     |
|                | `runtime_arr(std::size_t n)`                               | Value-initializes `n` elements            |
|                | `runtime_arr(std::size_t n, uninitialized_t)`              | POD-only raw allocation                   |
|                | `runtime_arr(std::size_t n, const Alloc& alloc)`           | Uses allocator and value-initializes      |
|                | `runtime_arr(runtime_arr&& other)`                         | Move-construct from another array         |
|                | `runtime_arr(std::vector<T>&& vec)`                        | Move-construct from vector                |
|                | `runtime_arr(std::vector<T, VecAlloc>&& vec, const Alloc&)`| Move from vector using provided allocator |
|                | `runtime_arr(std::vector<T, Alloc>&& vec)`                 | Move from vector using its own allocator  |
|                | `runtime_arr(std::initializer_list<T>)`                    | Initialize from list                      |
|                | `runtime_arr(std::initializer_list<T>, const Alloc&)`      | Init list with allocator                  |
|                | `runtime_arr(ForwardIt first, ForwardIt last)`             | Construct from iterator range             |
|                | `runtime_arr(ForwardIt first, ForwardIt last, const Alloc&)`| Range constructor using allocator         |
| Element Access | `operator[](std::size_t)`                                  | Unchecked access                          |
|                | `at(std::size_t)`                                          | Checked access                            |
|                | `data()`                                                   | Raw pointer                               |
|                | `as_span()`                                                | Mutable span view                         |
|                | `as_span() const`                                          | Const span view                           |
| Iteration      | `begin()`                                                  | Begin iterator                            |
|                | `end()`                                                    | End iterator                              |
|                | `begin() const`                                            | Const begin                               |
|                | `end() const`                                              | Const end                                 |
|                | `cbegin()`                                                 | Const begin iterator                      |
|                | `cend()`                                                   | Const end iterator                        |
| Modifiers      | `set(std::size_t, Args...)`                                | Assign element                            |
|                | `reset_all()`                                              | Reset entire array                        |
| Capacity       | `size()`                                                   | Element count                             |
|                | `empty()`                                                  | Whether empty                             |
| Ownership      | `operator std::vector<T>() &&`                             | Convert to vector                         |
|                | `operator=(runtime_arr&& other)`                           | Replace storage by moving                 |
|                | `is_static_built()`                                        | Dual-mode flag                            |
| Semantics      | Move-only                                                  | Copy disabled                             |
|                | Contiguous                                                 | Raw array storage                         |
|                | POD-optimized                                              | memset fast path                          |

---

## 🔸 API Breakdown — `runtime_arr<bool>`

| Category       | Member                                     | Description           |
|----------------|--------------------------------------------|-----------------------|
| Construction   | `runtime_arr(std::size_t size)`            | Allocates bit storage |
|                | `runtime_arr(runtime_arr&& other)`         | Move-construct        |
|                | `runtime_arr(std::vector<bool>&&)`         | Build from vector     |
|                | `runtime_arr(std::initializer_list<bool>)` | Init from list        |
|                | `runtime_arr(ForwardIt, ForwardIt)`        | Construct from range  |
| Bit Access     | `operator[](std::size_t)`                  | Proxy reference       |
|                | `operator[](std::size_t) const`            | Read bit              |
|                | `at(std::size_t)`                          | Checked access        |
|                | `at(std::size_t) const`                    | Checked read          |
| Bit Operations | `set(std::size_t,bool)`                    | Set bit               |
|                | `unset(std::size_t)`                       | Clear bit             |
|                | `test(std::size_t)`                        | Read bit              |
|                | `reset_all()`                              | Clear all bits        |
| Iterators      | `begin()`                                  | Bit iterator          |
|                | `end()`                                    | Bit iterator end      |
|                | `begin() const`                            | Const begin           |
|                | `end() const`                              | Const end             |
|                | `cbegin()`                                 | Const begin iterator  |
|                | `cend()`                                   | Const end iterator    |
| Raw Access     | `raw_data()`                               | Pointer to words      |
|                | `raw_data() const`                         | Const pointer         |
|                | `raw_word_count()`                         | Word count            |
| Capacity       | `size()`                                   | Bit count             |
|                | `empty()`                                  | Empty check           |
| Ownership      | `operator std::vector<bool>() &&`          | Convert to vector     |
|                | `operator=(runtime_arr&& other)`          | Replace storage      |
|                | `is_static_built()`                        | Static build flag     |
| Semantics      | Move-only                                  | Copy disabled         |
|                | Bit-packed                                 | 64 bits per word      |
|                | RAII                                       | unique_ptr storage    |

---

## ⚠️ Note on `runtime_arr<bool>` Usage

`runtime_arr<bool>` is a **space-optimized container**. It supports range-for
iteration, but does not satisfy `std::ranges::range`.

Characteristics:

* proxy access
* bit-masking reads/writes
* no contiguous <code>bool&#42;</code>
* no span support

Recommended:

```cpp
jh::runtime_arr<bool> bits(8);
for (auto bit : bits) {
    bit = true; // The proxy writes through to the packed array.
}
```

If you need a contiguous boolean sequence that satisfies standard range concepts, use:

* `runtime_arr<bool, jh::runtime_arr_helper::bool_flat_alloc>` (contiguous `bool[]` storage), or
* `runtime_arr<uint8_t>`

depending on semantics.

---

## 🧩 Summary

`jh::runtime_arr` is a **lightweight, deterministic, and POD-accelerated** dynamic container
supporting the JH-Toolkit's *write-once, build-differently* model.

The generic and flat boolean forms provide standard range compatibility;
the packed boolean specialization provides compact storage and proxy access.

---

> **Tip:**
> Include `<jh/runtime_arr>`
>
> Choose your CMake linkage:
>
> ```cmake
> target_link_libraries(app PRIVATE jh::jh-toolkit)
> # or
> target_link_libraries(app PRIVATE jh::jh-toolkit-static)
> ```
>
> `is_static_built()` allows runtime detection of static-optimized builds.
>
> User-defined `bool` variants remain header-only and link-free.  
