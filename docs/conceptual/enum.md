# Enum Concepts

`jh/conceptual/enum.h` defines the shared enum abstractions in
`jh::concepts`:

| Name | Meaning |
|---|---|
| `enum_type<T>` | `T` is a scoped or unscoped enumeration. |
| `scoped_enum<T>` | `T` is an `enum class`. |
| `enum_underlying_t<E>` | The integer type underlying enum `E`. |

Both `jh::meta::enum_case` and `jh::meta::expected` use these shared
definitions.

## Example

```cpp
#include <jh/concepts>

#include <type_traits>

enum class Mode : unsigned char { read, write };

static_assert(jh::concepts::enum_type<Mode>);
static_assert(jh::concepts::scoped_enum<Mode>);
static_assert(std::is_same_v<jh::concepts::enum_underlying_t<Mode>, unsigned char>);
```
