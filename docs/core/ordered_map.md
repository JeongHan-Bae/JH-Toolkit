# 🧱 **JH-Toolkit — `jh::ordered_map` / `jh::ordered_set` API Reference**

📁 **Header:** `<jh/core/ordered_map.h>`  
🔄 **Forwarding Header:** `<jh/ordered_map>`  
📦 **Namespace:** `jh`  
📅 **Version:** 1.4.x (2026)  
👤 **Author:** JeongHan-Bae `<mastropseudo@gmail.com>`

<div align="right">

[![Back to README](https://img.shields.io/badge/%20Back%20to%20README-blue?style=flat-square)](../../README.md)
[![Back to Entry Header](https://img.shields.io/badge/%20Back%20to%20Entry%20Header-green?style=flat-square)](../entry_points/ordered_map.md)

</div>

---

## What It Is

`jh::ordered_map<K, V, Alloc>` and `jh::ordered_set<K, Alloc>` are **ordered associative containers** implemented as a
**contiguous AVL tree**.

Unlike common node-based implementations of `std::map` / `std::set`:

* **all nodes live inside a single `std::vector`**
* tree links are **indices, not pointers**
* no per-node allocation
* erase compacts storage by moving the last node

This design prioritizes:

* allocator predictability
* contiguous node storage
* sequential access to the node buffer
* PMR-friendly `clear()` behavior

They are **not drop-in replacements** for STL containers; they trade iterator stability for memory and latency
determinism.

## Quick Start

```cpp
#include <jh/ordered_map>

#include <iostream>
#include <string>

int main() {
    jh::ordered_map<std::string, int> counts;
    counts.emplace("apple", 3);
    counts.insert_or_assign(std::string{"apple"}, 5);

    if (auto found = counts.find(std::string{"apple"}); found != counts.end()) {
        std::cout << found->second << '\n';
    }

    jh::ordered_set<int> ids;
    ids.emplace(7);
}
```

---

## Storage Model (Critical to Understand)

Each element is stored as an AVL node inside a contiguous vector:

```cpp
struct avl_node {
    store_t stored_;          // K or pair<K,V>
    size_t parent, left, right;
    uint16_t height;
};
```

Key properties:

* **no node is individually allocated**
* tree structure is maintained by indices
* erasing an element:

    * removes the node
    * moves the last node into the freed slot
    * updates indices
* therefore **iterators are invalidated on erase**

This is a **compact, relocation-based tree**, not a pointer-stable one.

---

## When You Should Use It

Use `ordered_map` / `ordered_set` when:

* memory fragmentation matters
* allocator churn must be avoided
* repeated clearing should preserve capacity and reuse a chosen PMR resource
* iteration and lookup dominate over insertion
* a contiguous allocation domain is useful
* bulk construction from sorted data is common

Do **not** use it when:

* you rely on stable iterators across erase
* you store external references to nodes
* you need heterogeneous lookup with custom comparators (not supported)

---

## Complexity Summary

| Operation     | Complexity                  | Notes                 |
|---------------|-----------------------------|-----------------------|
| `find`        | `O(log N)`                  | AVL lookup            |
| `insert`      | `O(log N)`                  | rotations via indices |
| `erase`       | `O(log N)` + `O(1)` compact | moves last node       |
| iteration     | `O(N)`                      | cache-friendly        |
| `clear()`     | `O(N)`                      | destroys elements; preserves capacity |
| `from_sorted` | `O(N)`                      | no rotations          |

---

## Iterator Semantics (Important)

### Validity rules

* Any **erase invalidates all iterators**
* except **the iterator returned by `erase()`**
* insertions may also relocate nodes
* iterators are **index-based, not pointer-based**

This is a deliberate design tradeoff.

---

## API Overview

### Type aliases

```cpp
jh::ordered_set<K, Alloc>
jh::ordered_map<K, V, Alloc>
```

Internally both are backed by:

```cpp
jh::avl::tree_map<K, V, Alloc>
```

with `V = jh::typed::monostate` for set semantics.

---

### Lookup

```cpp
iterator find(const K& key);
const_iterator find(const K& key) const;

iterator lower_bound(const K& key);
iterator upper_bound(const K& key);

std::pair<iterator, iterator> equal_range(const K& key);
```

All lookup operations are non-mutating and `O(log N)`.

---

### Insertion — set

```cpp
std::pair<iterator, bool> insert(const K& key);
std::pair<iterator, bool> emplace(Args&&... args);
```

* keys are unique
* no hint insertion
* duplicate insert returns `{existing, false}`

---

### Insertion — map

```cpp
template<typename P>
requires jh::concepts::pair_like_for<P, K, V>
std::pair<iterator, bool> insert(P&& p);

std::pair<iterator, bool>
insert_or_assign(K&& key, V&& value);

template<typename... Args>
std::pair<iterator, bool> emplace(Args&&... args);
```

Notes:

* `value_type` is **not** constructed directly
* key and mapped value are consumed separately
* any tuple-like `(K, V)` is accepted if types match

See [`jh::concepts::pair_like_for`](../conceptual/tuple_like.md#-strict-pair-semantics-for-associative-containers) for details.

---

### Element access (map only)

```cpp
V& at(const K& key);
const V& at(const K& key) const;

V& operator[](const K& key);  // requires default-initializable V
```

* `at()` throws on missing key
* `operator[]` inserts on miss

---

### Erase

```cpp
iterator erase(iterator pos);
iterator erase(const_iterator pos);
size_t erase(const K& key);
```

Erase behavior:

* compacts storage
* updates AVL structure
* invalidates all previous iterators
* returns successor iterator

---

### Capacity & lifecycle

```cpp
bool empty() const noexcept;
size_t size() const noexcept;

void clear() noexcept;
void reserve(size_t n);
void shrink_to_fit();
```

`clear()`:

* destroys every live element and resets vector size
* preserves capacity and does not release the PMR resource
* has linear complexity by the vector contract; trivially destructible elements can approach constant measured time with a suitable allocator and standard library

---

## PMR example

```cpp
#include <jh/ordered_map>

#include <cstddef>
#include <memory_resource>
#include <string>

int main() {
    std::byte buffer[4096]{};
    std::pmr::monotonic_buffer_resource resource(buffer, sizeof(buffer));
    using Alloc = std::pmr::polymorphic_allocator<std::byte>;
    jh::ordered_map<std::string, int, Alloc> values(&resource);
    values.emplace("apple", 3);
    values.clear();
    values.emplace("banana", 7);
}
```

The resource controls allocation and lets the vector reuse capacity. `clear()` still destroys each live element.

## Bulk Construction

```cpp
template<std::ranges::sized_range R>
static ordered_map from_sorted(R&& r);
```

Requirements:

* input is **strictly sorted**
* input is **strictly unique**
* size is known
* **no validation is performed**

Guarantees:

* a balanced AVL shape
* no rotations
* near `O(N)` construction
* contiguous node storage

For unsorted input, sort and deduplicate by key before calling `from_sorted`:

```cpp
#include <jh/ordered_map>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

int main() {
    std::vector<std::pair<std::string, int>> entries{
        {"banana", 7}, {"apple", 3}, {"apple", 5}
    };
    std::stable_sort(entries.begin(), entries.end(),
        [](const auto& left, const auto& right) { return left.first < right.first; });
    entries.erase(std::unique(entries.begin(), entries.end(),
        [](const auto& left, const auto& right) { return left.first == right.first; }),
        entries.end());
    auto index = jh::ordered_map<std::string, int>::from_sorted(entries);
}
```

The result uses the linear-time bulk construction path after sorting and deduplication. Measure the full preparation
and construction cost when comparing it with incremental insertion.

### Additional Considerations: Refreshing the Table

In long-running systems, an `ordered_*` container may gradually lose some of its traversal locality.
Repeated insertions and erasures can change the order of nodes in the contiguous buffer, which can affect traversal
locality.

If memory is sufficient, it can be beneficial to occasionally rebuild the table using:

```cpp
m = jh::ordered_map<K,V>::from_sorted(std::move(m));
```

This rebuilds a balanced AVL layout from the current sorted values.
After rebuilding, the container can be used for a relatively stable period. Eventually the table can be discarded or cleared, which is allocator-friendly and fits well with PMR or arena allocation workflows where structures are periodically rebuilt rather than mutated indefinitely.

```
+----------------------------+
|  Step 1: Run for a period  |
|  and add entries           |
+----------------------------+
              |
              |  (optional rebuild via from_sorted)
              v
+----------------------------+
|  Step 2: Fixed usage       |
+----------------------------+
              |
              v
+----------------------------+
|  Step 3: Discard and       |
|  allocator-friendly reset  |
+----------------------------+
```

---

## Range / Iterator Construction

In addition to incremental insertion and `from_sorted()`,
`jh::ordered_map` / `jh::ordered_set` also support **direct construction from iterator ranges and ranges**.

This form is intended for **one-shot population** of a container when elements already exist in another container or
range.

---

### Iterator-based construction

```cpp
template<std::input_iterator It>
ordered_map(It first, It last);
```

Semantics:

* the container is first reset to an empty state
* all elements in `[first, last)` are inserted using `insert()`
* ordering and uniqueness rules are identical to normal insertion

Optimization behavior:

* if `It` models `std::random_access_iterator`

    * the container will pre-reserve `last - first` nodes
    * this avoids intermediate reallocations
* otherwise

    * insertion proceeds without reservation

#### ⚠️ Iterator category correctness matters

Iterators **must accurately model their category**.

In particular:

* a fundamentally forward / bidirectional iterator
  **must not pretend to be random-access**
* iterators that emulate `operator+` / `operator[]` via repeated `++`
  will cause severe performance degradation

The implementation assumes:

> random-access distance and indexing are **O(1)** if the iterator claims to be random-access

Violating this assumption results in unintended `O(n²)` behavior.

---

### Range-based construction

```cpp
template<std::ranges::input_range R>
explicit ordered_map(R&& r);
```

Semantics:

* the container is cleared
* each element of `r` is inserted via `insert()`
* duplicate handling follows normal insertion rules

Optimization behavior:

* if `R` models `std::ranges::sized_range`

    * the container may reserve `std::size(r)` nodes in advance
* for random-access ranges, this is typically `O(1)`

This constructor is especially convenient when working with:

* `std::vector`
* `std::array`
* `std::span`
* range pipelines that preserve size information

---

### Relationship to `from_sorted()`

Range / iterator construction and `from_sorted()` serve **different purposes**:

| Construction method   | Purpose                    | Complexity   | Rotations |
|-----------------------|----------------------------|--------------|-----------|
| iterator / range ctor | convenience, general input | `O(N log N)` | yes       |
| `from_sorted()`       | sorted, unique bulk input  | `O(N)`       | none      |

Guideline:

* use **range construction** when:

    * input order is unknown
    * simplicity is preferred
* use **`from_sorted()`** when:

    * data can be sorted and uniqued
    * build-time performance matters
    * maximum locality is desired

---

### Design note

These constructors exist to support **engineering workflows**, not as a replacement for `from_sorted()`.

They intentionally reuse `insert()` semantics to ensure:

* consistent balancing behavior
* consistent duplicate handling
* identical correctness guarantees

For performance-critical bulk builds, `from_sorted()` remains the preferred path.

---

## Comparison with `std::map` / `std::set`

| Aspect              | STL           | `jh::ordered_*`  |
|---------------------|---------------|------------------|
| Node storage        | node-based    | single vector    |
| Iterator stability  | strong        | weak (by design) |
| `clear()` under PMR | `O(N)`        | `O(N)`; capacity retained |
| Bulk build          | none          | `from_sorted()`  |
