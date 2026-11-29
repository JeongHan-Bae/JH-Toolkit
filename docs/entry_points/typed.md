# `<jh/typed>`

## Include

```cpp
#include <jh/typed>
```

## Quick Start

```cpp
#include <jh/typed>

#include <mutex>

int main() {
    jh::typed::monostate unused{};
    jh::typed::null_mutex_t no_lock;
    std::lock_guard guard(no_lock);
    (void)unused;
}
```

`null_mutex_t` is a no-op placeholder for a context where synchronization is structurally unnecessary; it does not protect shared state.

## Entry Header

- [`jh/typed`](../../include/jh/typed)

## Including Modules

- [`jh::typed::monostate`](../typing/monostate.md)
- [`jh::typed::null_mutex`](../typing/null_mutex.md)

## API References

- [`docs/typing/overview.md`](../typing/overview.md)
