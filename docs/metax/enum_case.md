# ⚗️ **JH-Toolkit — `jh::meta::enum_case` API Reference**

📁 **Header:** `<jh/metax/enum_case.h>`<br>
📦 **Namespace:** `jh::meta`<br>
📅 **Version:** 1.4.x (2026)<br>
👤 **Author:** JeongHan-Bae `<mastropseudo@gmail.com>`

<div align="right">

[![Back to README](https://img.shields.io/badge/%20Back%20to%20README-blue?style=flat-square)](../../README.md)
[![Back to Module](https://img.shields.io/badge/%20Back%20to%20Module-green?style=flat-square)](overview.md)

</div>

---

## 🧭 Introduction

`enum_case` constructs constexpr match domains for scoped enums. The resulting
`enum_case_v<E>` describes which values, including an empty `std::optional<E>`,
match a rule. The component is also available through `<jh/meta>`.

---

## 🔹 Case Forms

| Form | `E` value | `std::optional<E>` |
|------|-----------|--------------------|
| `of<Value>` | Matches only `Value`. | Matches when engaged and equal to `Value`. |
| `some<E>` | Matches every value. | Matches when engaged. |
| `any<E>` | Matches every value. | Always matches. |
| `none<E>` | Matches no value. | Matches when empty. |

`enum_case_v<E>` offers `matches`, symmetric comparisons with `E` and
`std::optional<E>`, structural comparison with another case, and `hash()` for
structural lookup. Structural ordering does not express business priority.

---

## 📦 Basic Usage

```cpp
#include <jh/metax/enum_case.h>
#include <optional>

enum class State { idle, running };

static_assert(jh::meta::enum_case::of<State::running>.matches(State::running));
static_assert(jh::meta::enum_case::some<State>.matches(State::idle));
static_assert(jh::meta::enum_case::none<State>.matches(std::optional<State>{}));
```

Only scoped enums are accepted. Use the `enum_case` factory to construct cases.
