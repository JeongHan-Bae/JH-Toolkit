# 🧱 JH-Toolkit — `jh::flat_multimap` API Reference

📁 **Header:** `<jh/core/flat_multimap.h>`  
🔄 **Forwarding Header:** `<jh/flat_multimap>`  
📦 **Namespace:** `jh`  
📅 **Version:** 1.4.x (2026)  
👤 **Author:** JeongHan-Bae `<mastropseudo@gmail.com>`

---

## What It Is

`jh::flat_multimap<K, V, Alloc>` is an **ordered multimap implemented as a flat, contiguous container**.

It stores a sorted contiguous sequence and exposes range operations for equivalent keys.

## Quick Start

```cpp
#include <jh/flat_multimap>

#include <iostream>
#include <string>

int main() {
    jh::flat_multimap<std::string, int> counts;
    counts.emplace("apple", 3);
    counts.emplace("apple", 5);

    const auto [first, last] = counts.equal_range(std::string{"apple"});
    for (auto it = first; it != last; ++it) {
        std::cout << it->second << '\n';
    }
}
```

---

## Core Model: Stable Ordering over a Flat Sequence

Internally, `flat_multimap` stores elements as:

```cpp
std::vector<std::pair<K, V>, Alloc>
```

maintained under the following invariants:

* the sequence is **stably sorted by key**,
* elements with equivalent keys are stored **contiguously**,
* the **relative order of equivalent keys is preserved**.

All multimap semantics are expressed as **range operations** over this sequence:

* `equal_range` → two binary searches
* `erase(key)` → erase a contiguous subrange
* iteration → sequential memory traversal

This model is intentional and fundamental.

---

## Why `stable_sort`

### Stability Is Semantics, Not an Implementation Detail

`stable_sort` is required because:

* for equivalent keys, **earlier elements must remain earlier**,
* insertion order within a key group is meaningful and preserved,
* batch operations must not silently reorder values.

This is part of the observable behavior of the container.

## Bulk Insertion

The intended bulk workflow is:

```
append new elements at the end
stable_sort the entire sequence
```

This avoids one insertion search and element shift per input item. Its cost still depends on the size and ordering of
the complete sequence and on the standard-library sorting implementation.

---

## API Overview

### Lookup

```cpp
iterator find(const K& key);
const_iterator find(const K& key) const;

std::pair<iterator, iterator> equal_range(const K& key);
std::pair<const_iterator, const_iterator> equal_range(const K& key) const;
```

Semantics:

* `find(key)`

    * returns an iterator to the **first** element with the given key
    * returns `end()` if the key does not exist
    * equivalent to `equal_range(key).first` when the range is non-empty

* `equal_range(key)`

    * returns `{lower_bound(key), upper_bound(key)}`
    * the returned range is **half-open**
    * all elements in the range have keys equivalent to `key`
    * if no such key exists, both iterators equal the insertion position (which may be `end()`)

Complexity:

* all lookup operations are **non-mutating**
* complexity is `O(log N)` via binary search
* no iterator stability guarantees are provided

---

### Insertion — multimap semantics

Unlike `ordered_map`, **duplicate keys are always allowed**.
Insertion never fails due to key duplication.

---

#### `emplace`

```cpp
template<typename... Args>
iterator emplace(Args&&... args);
```

Semantics:

* constructs a temporary `std::pair<K, V>` from `args...`
* the key and mapped value are then **moved independently**
  into the container
* the new element is inserted **after all existing equivalents**
  of the same key
* preserves relative order among equivalent keys

Notes:

* this follows standard `emplace` intent, but
  **no in-place node construction occurs**
* all iterators are invalidated except the returned one

---

#### `insert` — tuple-like generalized insertion

```cpp
template<typename P>
requires jh::concepts::pair_like_for<P, K, V>
iterator insert(P&& p);
```

Semantics:

* accepts **any tuple-like value** `p` such that:

    * `get<0>(p)` is exactly `K` (after `remove_cvref`)
    * `get<1>(p)` is exactly `V` (after `remove_cvref`)

* the container **consumes the key and value separately**

* the element is inserted **after all existing equivalents**
  of the same key

Accepted examples:

```cpp
std::pair<K, V>
std::tuple<K, V>
structured-binding-compatible proxy types
reference-returning tuple adaptors
```

Rejected examples:

* mismatched element types
* implicit conversions
* tuple-like values with more or fewer than two elements

Notes:

* `value_type` (`std::pair<K, V>`) is **not required**
* this reflects the actual semantic model: *key + mapped value*
* insertion order among equivalent keys is preserved

For precise requirements, see [
`jh::concepts::pair_like_for`](../conceptual/tuple_like.md#-strict-pair-semantics-for-associative-containers).

---

### Erase

```cpp
iterator erase(iterator pos);
iterator erase(const_iterator pos);

iterator erase(iterator first, iterator last);
iterator erase(const_iterator first, const_iterator last);

size_t erase(const K& key);
```

Erase behavior:

* `erase(pos)`

    * removes the element at `pos`
    * returns the logical successor iterator

* `erase(first, last)`

    * removes the entire half-open range `[first, last)`
    * throws `std::logic_error` if `last` precedes `first`

* `erase(key)`

    * removes **all elements with the given key**
    * implemented as a **single contiguous range erase**
    * returns the number of elements removed

Iterator rules:

* any erase invalidates **all iterators**
* except the iterator explicitly returned by the call

---

### Capacity & lifecycle

```cpp
bool empty() const;
size_t size() const;

void clear() noexcept;
void reserve(size_t n);
void shrink_to_fit();
```

Semantics:

* `clear()`

    * destroys every live element and resets the underlying vector size
    * preserves capacity
    * has linear complexity by the vector contract; trivially destructible elements can approach constant measured time with a suitable allocator and standard library
    * does not release the PMR resource

* `reserve(n)`

    * requests capacity for at least `n` elements
    * does not change ordering or size

* `shrink_to_fit()`

    * non-binding request to reduce capacity
    * may or may not reallocate
    * iterator validity is preserved if no reallocation occurs

---

## PMR example

```cpp
#include <jh/flat_multimap>

#include <cstddef>
#include <memory_resource>
#include <string>

int main() {
    std::byte buffer[4096]{};
    std::pmr::monotonic_buffer_resource resource(buffer, sizeof(buffer));
    using Alloc = std::pmr::polymorphic_allocator<std::byte>;
    jh::flat_multimap<std::string, int, Alloc> values(&resource);
    values.emplace("apple", 3);
    values.clear();
    values.emplace("banana", 7);
}
```

The resource controls allocation and lets the vector reuse capacity. `clear()` still destroys each live element.

### Bulk insertion

```cpp
template<typename It>
void bulk_insert(It first, It last);
```

```cpp
#include <jh/flat_multimap>

#include <string>
#include <utility>
#include <vector>

int main() {
    std::vector<std::pair<std::string, int>> entries{
        {"banana", 7}, {"apple", 3}, {"apple", 5}
    };
    jh::flat_multimap<std::string, int> index;
    index.bulk_insert(entries.begin(), entries.end());
}
```

Semantics:

* appends all elements in `[first, last)` to the container
* then performs a **stable sort of the entire sequence**
* preserves relative order among equivalent keys
* invalidates all iterators

Design intent:

* this is the **preferred construction path**
  for large datasets
* optimized for append-heavy and rebuild-oriented workflows
* explicitly trades incremental cost for predictable bulk behavior

---

### Summary of insertion semantics

| Operation     | Allows duplicates | Preserves order | Notes                     |
|---------------|-------------------|-----------------|---------------------------|
| `insert`      | yes               | yes             | tuple-like, generalized   |
| `emplace`     | yes               | yes             | constructs temporary pair |
| `bulk_insert` | yes               | yes             | append + stable rebuild   |

---

## Iterator Semantics

* All insertions and erasures may invalidate iterators.
* No pointer or node identity is preserved.
* Elements may be freely relocated.

This is a deliberate tradeoff in favor of:

* contiguous storage,
* maximal cache locality,
* predictable long-term behavior.

---

## Complexity Summary

| Operation     | Complexity                                  | Notes                    |
|---------------|---------------------------------------------|--------------------------|
| `find`        | `O(log N)`                                  | binary search            |
| `equal_range` | `O(log N)`                                  | two binary searches      |
| `insert`      | `O(N)`                                      | contiguous shift         |
| `erase(key)`  | `O(N)`                                      | single range compaction  |
| iteration     | `O(N)`                                      | sequential memory access |
| `clear()`     | `O(N)`                                     | destroys elements; preserves capacity |
| `bulk_insert` | `std::stable_sort` cost | append + `stable_sort`   |

Here `N` is the resulting element count. Actual time depends on element types, allocation, and the target standard
library. Measure representative workloads when comparing it with a tree-based multimap.

---

## When You Should Use It

### Recommended

* large in-memory tables
* indexing and routing layers
* subscription registries
* batch-oriented workflows
* scan-heavy, read-dominated workloads
* systems sensitive to cache locality and allocator stability

### Not Recommended

* frequent random single-element insert/erase
* workloads requiring stable iterators
* very small datasets
* cases where multimap behavior is incidental rather than central
