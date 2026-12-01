# 🧊 **JH-Toolkit — POD Module Overview**

📁 **Module:** `<jh/pod>`  
📦 **Namespace:** `jh::pod`  
📍 **Location:** `jh/pods/`  
📅 **Version:** 1.3.4+  
👤 **Author:** JeongHan-Bae `<mastropseudo@gmail.com>`

<div align="right">

[![Back to README](https://img.shields.io/badge/%20Back%20to%20README-blue?style=flat-square)](../../README.md)

</div>

---

## 🧭 Introduction

`jh::pod` provides trivially copyable, standard-layout data types for explicit
memory modeling and low-overhead data handling. For the same platform and
target ABI, JH-provided POD layouts are intended to agree across the supported
GCC and upstream LLVM Clang toolchains. Template member types must also use
compatible layouts.

These types work in ordinary C++ storage, including standard containers and shared ownership when the caller chooses it.

The [type constraints](pod_like.md) and each component guide describe applicable construction and byte-access rules.
Same-platform compiler compatibility does not define a cross-platform file format; persistence still needs explicit
rules for layout, padding, and byte order.
The [POD layout check](../../tests/tools/check_pod_layout.sh) compares sizes, alignments, and selected field offsets
between GCC/libstdc++ and upstream LLVM Clang/libc++ on each tested platform.

---

## 🔹 Core Components

| Component                       | Header                    |  Status  | Description                                                                                                                          |
|---------------------------------|---------------------------|:--------:|--------------------------------------------------------------------------------------------------------------------------------------|
| [`array<T, N>`](array.md)       | `<jh/pods/array.h>`       | ✅ Stable | Fixed-size POD array — layout-stable and ABI transparent.                                                                            |
| [`bitflags<N>`](bits.md)        | `<jh/pods/bits.h>`        | ✅ Stable | POD-compatible fixed-size bitfield with constexpr operations.                                                                         |
| [`bytes_view`](bytes_view.md)   | `<jh/pods/bytes_view.h>`  | ✅ Stable | Zero-copy proxy for trivial memory regions.                                                                                          |
| [`optional<T>`](optional.md)    | `<jh/pods/optional.h>`    | ✅ Stable | POD-safe optional value wrapper without hidden state or RTTI.                                                                        |
| [`pair<T1, T2>`](pair.md)       | `<jh/pods/pair.h>`        | ✅ Stable | Lightweight POD-compatible pair container.                                                                                           |
| [`pod_like`](pod_like.md)       | `<jh/pods/pod_like.h>`    | ✅ Stable | Concept defining trivial, standard-layout types — equivalent to the formal POD rule.                                                 |
| [`span<T>`](span.md)            | `<jh/pods/span.h>`        | ✅ Stable | POD-compatible non-owning view over contiguous memory.                                                                               |
| [`string_view`](string_view.md) | `<jh/pods/string_view.h>` | ✅ Stable | POD-safe, constexpr-compatible UTF-8 string view.                                                                                    |
| [`stringify`](stringify.md)     | `<jh/pods/stringify.h>`   | ✅ Stable | Submodule for human-readable debug printing of POD structures.                                                                       |
| [`tools`](tools.md)             | `<jh/pods/tools.h>`       | ✅ Stable | Contains compile-time macros like `JH_POD_STRUCT` and `JH_ASSERT_POD_LIKE`. <br>Transitional `tuple` has been removed since v1.3.4+. |
| [`tuple<Ts...>`](tuple.md)      | `<jh/pods/tuple.h>`       | ✅ Stable | Variadic compositional POD tuple with `make_tuple()` and structured bindings.                                                         |

## ⚙️ Initialization Model

The following table summarizes which `jh::pod` types can be **aggregate-initialized directly**,
and which should be constructed using **factory helpers (`make_*`)** for clarity and portability.

| Type           | Aggregate Initialization         | `make_*` Support  | Recommended Constructor                               | Notes                                                                                           |
|----------------|----------------------------------|-------------------|-------------------------------------------------------|-------------------------------------------------------------------------------------------------|
| `array<T, N>`  | ✅                                | —                 | —                                                     | Fully aggregate-initializable (`array<int, 3> a{1,2,3};`).                                      |
| `bitflags<N>`  | ⚠️ (empty only)                  | —                 | `jh::pod::from_bytes(array<std::uint8_t, N / 8> arr)` | Aggregate init possible but not recommended — use byte source for clarity.                      |
| `bytes_view`   | ⚠️                               | —                 | `jh::pod::bytes_view::from(const T &obj)`             | Aggregate init legal but discouraged; prefer explicit `from()` for lifetime clarity.            |
| `optional<T>`  | ❌ (value-initialize with `{}`)   | ✅ `make_optional` | `jh::pod::make_optional(const T &value)`              | `optional<T> opt{}` is empty; this is value-initialization, not aggregate initialization. |
| `pair<T1, T2>` | ✅                                | ✅ `make_pair`     | — / `jh::pod::make_pair(a, b)`                        | Pure aggregate type; `make_pair()` provides readable construction.                              |
| `tuple<Ts...>` | ✅ (upstream LLVM Clang) <br> ⚠️ (GCC ≤ 13) | ✅ `make_tuple`    | `jh::pod::make_tuple(v1, v2, ...)`                    | Direct `{}` initialization can differ by compiler; the helper is the recommended form. |
| `span<T>`      | ✅                                | —                 | —                                                     | Aggregate (`{ptr, size}`) or constructed via `to_span()` for containers.                        |
| `string_view`  | ✅                                | —                 | — / `from_literal()`                                  | Aggregate init valid; `from_literal()` preferred for string literals.                           |

> 🧩 **Notes**
>
> * `make_*` helpers exist purely for **clarity and cross-compiler consistency** —
>   they are `constexpr` and add no runtime cost.  
> * Use `jh::pod::make_tuple()` across the supported compiler combinations
>   when direct aggregate initialization differs.
> * `pair` and `optional` helpers match STL naming for familiarity,
>   but remain pure POD factories — zero constructors or hidden state. 

---

## 🧩 Module Summary

* `jh::pod` provides standard-layout, trivially copyable data types. Matching
  layouts across supported compilers on one platform are a design goal checked
  by the CI comparison above.
* It is the **foundation for binary I/O and low-level data handling**
  throughout the JH-Toolkit.<br>

---

## 🧭 Navigation

|          Resource          |                                                                    Link                                                                     |
|:--------------------------:|:-------------------------------------------------------------------------------------------------------------------------------------------:|
|    🏠**Back to README**    |                [![Back to README](https://img.shields.io/badge/Back%20to%20README-blue?style=flat-square)](../../README.md)                 |
|    📘 **Go to `array`**    |           [![Go to array Reference](https://img.shields.io/badge/Go%20to%20Array%20Reference-green?style=flat-square)](array.md)            |
|  📗 **Go to `bitflags`**   |           [![Go to bits Reference](https://img.shields.io/badge/Go%20to%20Bitflags%20Reference-green?style=flat-square)](bits.md)           |
| 📙 **Go to `bytes_view`**  |  [![Go to bytes\_view Reference](https://img.shields.io/badge/Go%20to%20Bytes%20View%20Reference-green?style=flat-square)](bytes_view.md)   |
|  📘 **Go to `optional`**   |       [![Go to optional Reference](https://img.shields.io/badge/Go%20to%20Optional%20Reference-green?style=flat-square)](optional.md)       |
|    📗 **Go to `pair`**     |             [![Go to pair Reference](https://img.shields.io/badge/Go%20to%20Pair%20Reference-green?style=flat-square)](pair.md)             |
|  📙 **Go to `pod_like`**   |     [![Go to pod\_like Reference](https://img.shields.io/badge/Go%20to%20Pod%20Like%20Reference-green?style=flat-square)](pod_like.md)      |
|    📘 **Go to `span`**     |             [![Go to span Reference](https://img.shields.io/badge/Go%20to%20Span%20Reference-green?style=flat-square)](span.md)             |
| 📗 **Go to `string_view`** | [![Go to string\_view Reference](https://img.shields.io/badge/Go%20to%20String%20View%20Reference-green?style=flat-square)](string_view.md) |
|  📙 **Go to `stringify`**  |     [![Go to stringify Reference](https://img.shields.io/badge/Go%20to%20Stringify%20Reference-green?style=flat-square)](stringify.md)      |
|    📘 **Go to `tools`**    |           [![Go to tools Reference](https://img.shields.io/badge/Go%20to%20Tools%20Reference-green?style=flat-square)](tools.md)            |
|    📗 **Go to `tuple`**    |           [![Go to tuple Reference](https://img.shields.io/badge/Go%20to%20Tuple%20Reference-green?style=flat-square)](tuple.md)            |

---

## Size types

Memory-facing lengths, capacities, and indices use `std::size_t` and follow the target ABI width. Fields whose width belongs to a binary format, bit representation, or shared counter retain fixed-width integer types. Emscripten wasm32 is supported for the complete `base` component; see the [build guide](../build.md#supported-emscripten-wasm32-profile-and-tests).
