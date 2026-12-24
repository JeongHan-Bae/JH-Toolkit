# `<jh/sync>`

## Include

```cpp
#include <jh/sync>
```

## Quick Start

- [Protect a resource with `fifo_mutex`](../synchronous/fifo_mutex.md#quick-start)
- [Use a named interprocess mutex when IPC is enabled](../synchronous/ipc/process_mutex.md#quick-start)

## Entry Header

- [`jh/sync`](../../include/jh/sync)

## Including Modules

The following modules are included unconditionally:

- [`jh::sync::const_lock`](../synchronous/const_lock.md)
- [`jh::sync::control_buf`](../synchronous/control_buf.md)
- [`jh::sync::strong_lock`](../synchronous/strong_lock.md)
- [`jh::sync::fifo_admission`](../synchronous/fifo_admission.md)
- [`jh::sync::fifo_mutex`](../synchronous/fifo_mutex.md)
- [`jh::sync::fifo_timed_mutex`](../synchronous/fifo_timed_mutex.md)

### Conditionally included IPC modules

The IPC declarations below are included only when the consuming target defines
`JH_TOOLKIT_ENABLE_IPCS`. In CMake builds, enable the `jh-ipcs` or `all`
component profile; the `base` profile omits these APIs.

- [`jh::sync::ipc::limits`](../synchronous/ipc/ipc_limits.md) (short alias: `jh::ipc::limits` via `<jh/ipc>`)
- [`jh::sync::ipc::process_mutex`](../synchronous/ipc/process_mutex.md) (short alias: `jh::ipc::process_mutex` via `<jh/ipc>`)
- [`jh::sync::ipc::process_cond_var`](../synchronous/ipc/process_cond_var.md) (short alias: `jh::ipc::process_cond_var` via `<jh/ipc>`)
- [`jh::sync::ipc::process_counter`](../synchronous/ipc/process_counter.md) (short alias: `jh::ipc::process_counter` via `<jh/ipc>`)
- [`jh::sync::ipc::process_shm_obj`](../synchronous/ipc/process_shm_obj.md) (short alias: `jh::ipc::process_shm_obj` via `<jh/ipc>`)
- [`jh::sync::ipc::shared_process_mutex`](../synchronous/ipc/shared_process_mutex.md) (short alias: `jh::ipc::shared_process_mutex` via `<jh/ipc>`)
- [`jh::sync::ipc::process_launcher`](../synchronous/ipc/process_launcher.md) (short alias: `jh::ipc::process_launcher` via `<jh/ipc>`)

## API References

- [`docs/synchronous/overview.md`](../synchronous/overview.md)
