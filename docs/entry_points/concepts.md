# `<jh/concepts>`

## Include

```cpp
#include <jh/concepts>
```

## Quick Start

```cpp
#include <jh/concepts>

#include <vector>

static_assert(jh::concepts::sequence<std::vector<int>>);
```

The component references below show the constraints available for iterators, containers, serialization, and locks.

## Entry Header

- [`jh/concepts`](../../include/jh/concepts)

## Including Modules

- [`jh::concepts::iterator`](../conceptual/iterator.md)
- [`jh::concepts::enum_type` and `scoped_enum`](../conceptual/enum.md#example)
- [`jh::concepts::sequence`](../conceptual/sequence.md)
- [`jh::concepts::tuple_like`](../conceptual/tuple_like.md)
- [`jh::concepts::serializable`](../conceptual/serializable.md#example)
- [`jh::concepts::range_traits`](../conceptual/range_traits.md#example)
- [`jh::concepts::container_traits`](../conceptual/container_traits.md)
- [`jh::concepts::closable_container`](../conceptual/closable_container.md#example)
- [`jh::concepts::collectable_container`](../conceptual/collectable_container.md#example)
- [`jh::concepts::hashable`](../conceptual/hashable.md)
- [`jh::concepts::mutex_like`](../conceptual/mutex_like.md#example)
- [`jh::concepts::pod_concepts`](../conceptual/pod_concepts.md)

## API References

- [`docs/conceptual/overview.md`](../conceptual/overview.md)
