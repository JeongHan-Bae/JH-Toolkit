# 🧊 **JH-Toolkit — `jh::pod::optional` API Reference**

📁 **Header:** `<jh/pods/optional.h>`  
📦 **Namespace:** `jh::pod`  
📅 **Version:** 1.3.4+  
👤 **Author:** JeongHan-Bae `<mastropseudo@gmail.com>`

<div align="right">

[![Back to README](https://img.shields.io/badge/%20Back%20to%20README-blue?style=flat-square)](../../README.md)
[![Back to Module](https://img.shields.io/badge/%20Back%20to%20Module-green?style=flat-square)](overview.md)

</div>

---

## 🏷️ Overview

`jh::pod::optional<T>` is a **POD-safe optional** for trivially managed values.
It preserves presence, equality, and fallback behavior while supporting
`constexpr` storage and access.

The type is trivially copyable and can be used in static aggregates. Its byte
layout depends on `T` and the target ABI; persistence and shared-memory
protocols must define their own representation and lifetime rules.

---

## 🔹 Definition

```cpp
template<optional_value T>
struct optional final {
    alignas(alignof(T))
    union { T value; std::byte bytes[sizeof(T)]; } storage;
    bool has_value;
};
```

### Key Properties

| Aspect    | Description                                                     |
|-----------|-----------------------------------------------------------------|
| Layout    | Flat POD layout — one T-sized union + one flag.                 |
| Alignment | Explicitly `alignas(alignof(T))` for correct pointer alignment. |
| Size      | ≥ `sizeof(T) + 1` (compiler may add padding).                   |
| ABI       | Follows the target ABI and the layout of `T`.                   |

Value-initialize with `optional<T> opt{};` to create an empty optional. A plain
declaration such as `optional<T> opt;` leaves the presence flag uninitialized.
`jh::pod::nullopt` is an alternative empty-value marker. Its conversion operator
creates `jh::pod::optional<T>` without adding constructors or storage to
`optional<T>`; the wrapper remains POD-compatible.

### `optional_value<T>` constraint

`jh::pod::optional_value<T>` is the public concept for a stored optional value.
It requires `cv_free_pod_like<T>` and excludes `nullopt_t`. The unqualified POD
requirement keeps the optional trivially assignable; reserving `nullopt_t`
prevents the empty marker from being treated as an engaged value.

If `T` were `const` or `volatile`, the implicit assignment of the optional
would cease to be trivial, breaking its POD guarantees.
Thus, this qualifier-free restriction is **structural**, not semantic.

---

## 🔬 API Breakdown

### 🔹 `store(const T& value)`

Starts the trivial T lifetime in the storage and sets the presence flag.

| Aspect   | Description                                             |
|----------|---------------------------------------------------------|
| Behavior | Uses trivial copy construction; `constexpr`-capable for eligible T. |
| Safety   | Safe for all valid `T`.                                 |
| UB       | None.                                                   |

---

### 🔹 `clear()`

Marks the optional as empty (does not zero storage).

| Aspect    | Description               |
|-----------|---------------------------|
| Operation | Sets `has_value = false`. |
| Safety    | Always safe.              |

---

### 🔹 `get()` / `get() const`

Returns pointer to contained object.

| Aspect | Description                                    |
|--------|------------------------------------------------|
| Return | Pointer to `T`.                                |
| Safety | Caller must check `.has()` before dereference. |
| Requirement | Check `.has()` before dereferencing.           |

---

### 🔹 `ref()` / `ref() const`

Returns reference to contained object.

| Aspect | Description                     |
|--------|---------------------------------|
| Return | Reference to stored value.      |
| Requirement | Check `.has()` before access.     |

---

### 🔹 `has()` / `empty()`

| Function  | Return | Description               |
|-----------|--------|---------------------------|
| `has()`   | `bool` | True if contains a value. |
| `empty()` | `bool` | True if value is absent.  |

---

### 🔹 `value_or(T fallback) const`

Returns contained value or fallback if empty.

| Aspect | Description                       |
|--------|-----------------------------------|
| Return | Copy of stored or fallback value. |
| Safety | Always safe.                      |

---

### 🔹 `operator==(const optional&) const`

Compares two optionals for logical equivalence.

| Aspect          | Description                                                                                                                                   |
|-----------------|-----------------------------------------------------------------------------------------------------------------------------------------------|
| Presence        | If `has()` differs → result is `false`.                                                                                                       |
| Both empty      | Always `true`, regardless of raw storage.                                                                                                     |
| Both have value | Calls the contained type's `operator==`. |
| Views | `string_view` and `bytes_view` compare referenced contents through their own `operator==`. |

```cpp
jh::pod::optional<jh::pod::string_view> a{}, b{};
a.store(jh::pod::string_view::from_literal("hello"));
b.store(jh::pod::string_view::from_literal("hello"));
// View equality compares referenced contents.
bool eq = (a == b);
```

Equality follows the contained type's `operator==` at runtime and during
constant evaluation. For `string_view` and `bytes_view`, this compares the
referenced contents even when the views point to different addresses.

---

### 🔹 `jh::pod::make_optional(const T& value)`

Factory helper for constructing a filled optional.

| Aspect   | Description                                                               |
|----------|---------------------------------------------------------------------------|
| Behavior | Returns a fully initialized `jh::pod::optional<T>` with `.has() == true`. |
| Notes    | Calls `.store(value)` internally. Type deduction is supported.            |

`jh::pod::optional` declares a default constructor, so it is not an
aggregate. Do not initialize its storage and flag as if it were one.

Instead, construct an empty optional by default:

```cpp
jh::pod::optional<MyType> opt{}; // empty
jh::pod::optional<MyType> other = jh::pod::nullopt;
```

and then fill it via `jh::pod::make_optional()` or `.store()`:

```cpp
auto a = jh::pod::make_optional(MyType{1, 2});
auto b = jh::pod::make_optional<int>(42);
```

> 🧩 **Note:** `jh::pod::make_optional()` is a function template and deduces
> `T` from the provided argument.

### 🔹 `jh::pod::nullopt`

`nullopt` is a `nullopt_t` marker with a `constexpr noexcept` conversion
operator to any valid `jh::pod::optional<T>`. It can initialize an empty
optional, clear an existing one by assignment, or be returned from a function
whose return type is `jh::pod::optional<T>`:

```cpp
jh::pod::optional<int> value = jh::pod::nullopt;
value = jh::pod::make_optional(42);
value = jh::pod::nullopt;

auto empty_result() -> jh::pod::optional<int> {
    return jh::pod::nullopt;
}
```

The target `T` must be known from the declaration, assignment target, or
function return type. `auto value = jh::pod::nullopt;` deduces the marker type.
The marker is reserved for empty values: `optional<nullopt_t>` and
`make_optional(nullopt)` are rejected at compile time. Use `nullopt` directly
when the desired result is empty.

---

## 🔹 Behavior Summary

| Function          | Checked | UB Possible | Notes                                          |
|-------------------|---------|-------------|------------------------------------------------|
| `store()`         | ✅       | ❌           | Copies bytes                                   |
| `clear()`         | ✅       | ❌           | Marks empty                                    |
| `get()` / `ref()` | ❌       | ✅           | Must check `.has()`                            |
| `value_or()`      | ✅       | ❌           | Safe fallback                                  |
| `operator==()`    | ✅       | ❌           | Equal states; present values use `T`'s equality |
| `make_optional()` | ✅       | ❌           | Factory helper                                 |
| `nullopt`          | ✅       | ❌           | Converts to an empty `jh::pod::optional<T>`    |

---

## 🧩 Integration Notes

* `jh::pod::optional<T>` can be embedded in another POD-compatible type when that outer type satisfies its constraints.
* Its layout is defined by this type and the target ABI; it is not the ABI of `std::optional<T>`.
* Access via `.get()` / `.ref()` is valid only if `.has() == true`.
* `store()`, `get()`, `ref()`, `value_or()`, `has()`, and `empty()` are constexpr-capable.
* Raw object size includes padding. A persistent format must define how presence and value bytes are encoded.
* Equality delegates to the contained type's `operator==` when both optionals have values.

---

## 🧾 Debug Stringification

The `jh::pod::optional` type supports **debug-friendly printing**
when streaming helpers from

```cpp
#include <jh/pods/stringify.h>
```

are available.

If the optional holds a value (`.has() == true`),
its contained element is streamed using its own `operator<<`.
If empty, the output is the literal:

```
nullopt
```

For example:

```cpp
jh::pod::optional<int> a = jh::pod::make_optional(42);
jh::pod::optional<int> b{};
std::cout << a << ", " << b << '\n';
```

produces:

```
42, nullopt
```

If you include only:

```cpp
#include <jh/pods/optional.h>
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
> `<jh/pods/stringify.h>` and all related stream helpers,
> ensuring consistent and convenient debug printing.

---
