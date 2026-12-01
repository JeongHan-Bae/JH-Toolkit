# 🧊 **JH-Toolkit — `jh::pod::bytes_view` API Reference**

📁 **Header:** `<jh/pods/bytes_view.h>`  
📦 **Namespace:** `jh::pod`  
📅 **Version:** 1.3.5+  
👤 **Author:** JeongHan-Bae `<mastropseudo@gmail.com>`

<div align="right">

[![Back to README](https://img.shields.io/badge/%20Back%20to%20README-blue?style=flat-square)](../../README.md)
[![Back to Module](https://img.shields.io/badge/%20Back%20to%20Module-green?style=flat-square)](overview.md)

</div>

---

## 🏷️ Overview

`jh::pod::bytes_view` is a non-owning byte-range view,
representing a typed, read-only view over an arbitrary contiguous memory region.

It is composed of a **pointer and a byte length**, and provides
pointer/reference reinterpretation, binary inspection, and value reconstruction
of trivially representable objects.

Unlike `std::ranges::range`, it is **not an iterable container** —  
`bytes_view` is a **flat memory descriptor**, allowing access by byte offset
instead of iteration.

```cpp
struct {
    const std::byte* data;
    std::size_t      len;
};
```

It never owns memory and performs no allocation.

---

## 🔹 Definition

```cpp
struct bytes_view final {
    const std::byte* data;
    std::size_t      len;
};
```

| Field  | Type               | Description                               |
|--------|--------------------|-------------------------------------------|
| `data` | `const std::byte*` | Pointer to start of the observed memory.  |
| `len`  | `std::size_t`      | Total byte length of the observed region. |

`bytes_view` is a trivially copyable POD type (`pointer + std::size_t`),
with no hidden metadata. Its size field follows the target ABI width.

---

## 🔹 Conceptual Model

All offset-based operations (`at()`, `fetch()`, etc.)
are relative to `data`,
interpreting the memory as a **flat byte sequence**.

```cpp
#include <cstddef>
#include <cstdint>

struct Header { std::uint16_t id; float value; };

Header h{1, 2.5f};
auto bv = jh::pod::bytes_view::from(h);

auto val = bv.at<float>(offsetof(Header, value)); // live float subobject
```

Offsets are counted in **bytes**, not in source object structure.  
Use actual field offsets when observing a C++ object; padding depends on the
target ABI.

---

## 🧩 Type Concepts

### `jh::pod::trivial_bytes<T>`

A relaxed constraint for viewing trivially laid-out memory.

```cpp
template<typename T>
concept trivial_bytes =
    std::is_standard_layout_v<T> &&
    std::is_trivially_constructible_v<T>;
```

| Property                | Required | Note                     |
|-------------------------|----------|--------------------------|
| Standard layout         | ✅        | Predictable field order  |
| Trivially constructible | ✅        | Required by this concept |
| Trivially copyable      | ❌        | Not checked by this concept |

`trivial_bytes` checks the two listed traits. It does not check the lifetime or
alignment of a target object at a requested offset.

---

## 🧩 Type Reinterpretation

`at<T>()` reinterprets an address as a `const T&`; `fetch<T>()` returns a
`const T*` wrapped in `expected`. Both borrow the underlying storage.
`fetch<T>()` reports only null data and an out-of-range request. Callers
must supply an address that satisfies the C++ alignment and object-lifetime
requirements for accessing `T` and keep the storage valid while using the
result. `std::launder` is used for pointer access; it cannot validate those
conditions.

```cpp
struct Vec2 { float x, y; };
Vec2 v{1.0f, 2.0f};

auto bv = jh::pod::bytes_view::from(v);
auto& x = bv.at<float>();  // refers to the live x subobject
auto  c = bv.clone<Vec2>(); // copies the complete view into a new value
```

`clone<T>()` has a different result: it copies the entire view into a new
value and requires `cv_free_pod_like<T>` and an exact size match.

---

## 🧩 Behavior Overview

| Feature                       | Description                               |
|-------------------------------|-------------------------------------------|
| **Pointer + length model**    | Describes raw memory, not a container.    |
| **Non-owning**                | Never allocates or frees.                 |
| **Borrowed reinterpretation** | `at()` returns a reference; `fetch()` returns a checked pointer. |
| **Clone support**             | For `cv_free_pod_like` types only.        |
| **Hashable**                  | Deterministic `std::size_t` content hash. |
| **Constant evaluation**       | Equality can compare a constexpr byte range; reinterpretation helpers require runtime use. |
| **Byte order**                | Observes the target's native representation. |

---

## 🔬 **API Breakdown — `jh::pod::bytes_view`**

### Example type

```cpp
#include <cstdint>

struct PlainPod {
    std::uint64_t a;
    double b;
};
```

`PlainPod` satisfies both `trivial_bytes` and `cv_free_pod_like`.

---

### 🔬 `from(const T& obj)`

```cpp
template<trivial_bytes T>
static constexpr bytes_view from(const T& obj) noexcept;
```

**Purpose:**  
Creates a read-only byte view of a trivially laid-out object.

| Aspect     | Description                                                    |
|------------|----------------------------------------------------------------|
| Constraint | `T` satisfies `trivial_bytes` and is not a `linear_container`. |
| Behavior   | Produces a byte pointer to `obj` and `sizeof(T)`.            |
| Lifetime   | The view must not outlive the referenced object (no dangling). |

**Example:**

```cpp
PlainPod p{42, 3.14};
auto bv = jh::pod::bytes_view::from(p);
```

---

### 🔬 `from(const T* ptr, std::size_t count)`

```cpp
template<trivial_bytes T>
static constexpr bytes_view from(const T* ptr, std::size_t count) noexcept;
```

**Purpose:**
Creates a view over an array of trivially laid-out elements.

| Aspect     | Description                                                                |
|------------|----------------------------------------------------------------------------|
| Constraint | `T` must satisfy `trivial_bytes`.                                          |
| Behavior   | Produces `{ reinterpret_cast<const std::byte*>(ptr), sizeof(T) * count }`. |
| Safety     | `ptr` may be `nullptr` if `count == 0`.                                    |
| Lifetime   | Caller must ensure the underlying array remains valid.                     |

**Example:**

```cpp
std::uint32_t buf[4]{1, 2, 3, 4};
auto bv = jh::pod::bytes_view::from(buf, 4); // 16-byte observation
```

---

### `from(const C& container)`

For a `linear_container`, `from()` views the elements selected by its data and
size accessors. It uses the existing `linear_status` precedence: ADL
`get_data`/`get_size`, then `data`/`len` fields, then `data()`/`size()` methods.
This container path also takes precedence when `C` itself is trivial.

```cpp
std::vector<std::uint8_t> bytes{1, 2, 3};
auto byte_view = jh::pod::bytes_view::from(bytes); // 3 element bytes

std::string text{"abc"};
auto text_view = jh::pod::bytes_view::from(text); // 3 character bytes
```

The view borrows the container's element storage, so the container must keep
that storage valid during use. Unused capacity is excluded.

---

### 🔬 `at()`

```cpp
template<trivial_bytes T>
constexpr const T& at(std::size_t offset = 0) const noexcept;
```

**Purpose:**  
Reinterpret a subregion of the view as a `const T&`.

| Aspect     | Description                                                        |
|------------|--------------------------------------------------------------------|
| Constraint | `T` must satisfy `trivial_bytes`.                                  |
| Bounds     | **Unchecked** — caller must ensure `offset + sizeof(T) <= size()`. |
| Caller preconditions | The range is valid and the address contains a live, properly aligned `T`. |

**Example:**

```cpp
auto& d = bv.at<double>();
auto& n = bv.at<std::uint64_t>(sizeof(double));
```

---

### 🔬 `fetch()`

```cpp
template<trivial_bytes T>
constexpr jh::meta::expected<const T*, bytes_view::error_code>
fetch(std::size_t offset = 0) const noexcept;
```

**Purpose:**
Bounds-checked variant of `at()`. Check the expected before reading `value`.
The result checks only the byte range and null pointer; it cannot verify the
target object's alignment or lifetime.

| Aspect     | Description                                         |
|------------|-----------------------------------------------------|
| Constraint | `T` must satisfy `trivial_bytes`.                   |
| Success    | `value` contains the pointer.                         |
| Failure    | `out_of_bounds` or `null_data`.                       |
| Caller preconditions | The address contains a live, properly aligned `T`. |

**Example:**

```cpp
auto result = bv.fetch<std::uint64_t>(sizeof(double));
if (result)
    std::cout << *result.value();
```

---
### 🔬 `clone()`

```cpp
template<cv_free_pod_like T>
constexpr jh::meta::expected<T, bytes_view::error_code> clone() const noexcept;
```

**Purpose:**
Reconstruct a POD-compatible object by copying the entire byte range.

| Aspect     | Description                             |
|------------|-----------------------------------------|
| Constraint | `T` must satisfy `cv_free_pod_like`.    |
| Size Rule  | Only succeeds if `sizeof(T) == size()`. |
| Behavior   | Copies raw bytes into a new `T` value.  |
| Failure    | `size_mismatch` or `null_data`.          |

**Example:**

```cpp
PlainPod p{1, 2.71};
auto bv = jh::pod::bytes_view::from(p);
auto result = bv.clone<PlainPod>();
if (result) {
    auto copy = result.value(); // full POD reconstruction
}
```

`clone<T>()` reads from the first byte of the view and succeeds only when the entire view length equals `sizeof(T)`.
It creates a new `T` and copies those bytes into it. The source bytes must remain accessible during the copy and form
a valid representation of the target type. The original source object need not still exist. Equal size alone does not
establish representation compatibility.

For a cross-type clone with a documented matching layout:

```cpp
#include <cstddef>
#include <cstdint>
#include <cstring>

using source_type = jh::pod::pair<std::uint32_t, std::uint32_t>;
using target_type = jh::pod::array<std::uint32_t, 2>;
static_assert(sizeof(source_type) == sizeof(target_type));
static_assert(offsetof(source_type, second) == sizeof(std::uint32_t));

alignas(target_type) std::byte storage[sizeof(target_type)]{};
{
    source_type source{17, 29};
    std::memcpy(storage, &source, sizeof(source));
}
auto flat = jh::pod::bytes_view{storage, sizeof(storage)}.clone<target_type>();
```

---

### 🔬 `hash(hash_method = fnv1a64)`

```cpp
constexpr jh::meta::expected<std::size_t, bytes_view::error_code>
hash(jh::meta::c_hash hash_method = jh::meta::c_hash::fnv1a64) const noexcept;
```

**Purpose:**
Computes a deterministic hash of the observed byte region and returns it as `std::size_t`, using
the compile-time algorithms provided by [`jh::meta::hash`](../metax/hash.md).

| Aspect     | Description                                                          |
|------------|----------------------------------------------------------------------|
| Input      | Raw bytes (`data`, `len`) only — no type semantics.                  |
| Return     | Expected hash; `null_data` if the backing pointer is null.             |
| Algorithm  | Selected via `jh::meta::c_hash`.                                     |
| Default    | `fnv1a64`.                                                           |
| Evaluation | `constexpr`-enabled, but meaningful only at runtime for live memory. |

**Example:**

```cpp
#include <jh/pods/bytes_view.h>
#include <jh/metax/hash.h>

auto bv = jh::pod::bytes_view::from(buffer, 64);

// Default: FNV-1a 64-bit
auto h1 = bv.hash();
if (h1) { /* use h1.value() */ }

// Explicit: xxHash64 variant
auto h2 = bv.hash(jh::meta::c_hash::xxhash64);
```

**Design Notes:**

* Uses the same deterministic, constexpr-safe algorithms
  described in [`jh::meta::hash`](../metax/hash.md).
* Operates purely on raw memory — does not consider endianness or type identity.
* Always defined as a runtime operation semantically,
  even though the implementation is `constexpr` for optimization.
* Ideal for hashing POD data blocks, network packets, or binary protocol fields.

**Supported Algorithms:** see
👉 [`jh::meta::hash` — Core Components](../metax/hash.md#-core-components)

---

## 🧩 Example — Binary Inspection

```cpp
#include <jh/pods/bytes_view.h>
#include <iostream>

struct Packet { uint16_t id; uint32_t payload; };

int main() {
    Packet p{0x42, 0xAABBCCDD};
    auto bv = jh::pod::bytes_view::from(p);

    std::cout << "Bytes: ";
    for (std::size_t i = 0; i < bv.size(); ++i)
        std::cout << std::hex << static_cast<int>(bv.data[i]) << ' ';
    std::cout << '\n';
}
```

---

## Integration notes

`bytes_view` borrows the supplied memory. The caller keeps that memory valid for every view operation. Debug printing is provided separately by `<jh/pods/stringify.h>`; use the dedicated serialization codecs when a stable interchange format is required.

---

## 🧾 Debug Stringification

The `jh::pod::bytes_view` type supports **debug-friendly printing**
when streaming helpers from

```cpp
#include <jh/pods/stringify.h>
```

are available.

When streamed to an `std::ostream`,
a `bytes_view` is rendered as a **Base64-encoded literal**:

```
base64'...encoded_bytes...'
```

For example:

```cpp
auto bv = jh::pod::bytes_view::from(obj);
std::cout << bv << '\n';
```

This output provides a **safe textual representation**
of arbitrary binary memory, suitable for inspection and logging.

If you include only:

```cpp
#include <jh/pods/bytes_view.h>
```

then the `operator<<` overload is **not defined** —
printing support requires the `stringify` header.

> ✅ **Recommended include for users:**
>
> ```cpp
> #include <jh/pod>
> ```
>
> This umbrella header automatically includes
> `<jh/pods/stringify.h>` and related helpers,
> ensuring consistent, portable, and convenient printing.

> ⚠️ **Debug-use only:**
> The Base64 output pattern (`base64'...'`) is **not a stable format**
> and may change in future releases.
> For guaranteed Base64 encoding, use
> [`jh::serio::base64::encode`](../serialize_io/base64.md) directly.

---
