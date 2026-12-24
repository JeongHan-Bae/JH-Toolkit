# 🛰️ **JH-Toolkit — `jh::sync::ipc::process_launcher` API Reference**

_`IPC` stands for **InterProcess Coordination**_

📁 **Header:** `<jh/synchronous/ipc/process_launcher.h>`  
📦 **Namespace:** `jh::sync::ipc`  
📅 **Version:** 1.4.x (2026)  
👤 **Author:** JeongHan-Bae `<mastropseudo@gmail.com>`

<div align="right">

[![Back to README](https://img.shields.io/badge/%20Back%20to%20README-blue?style=flat-square)](../../../README.md)
[![Back to Sync](https://img.shields.io/badge/%20Back%20to%20Sync-green?style=flat-square)](../overview.md)
[![Back to Module](https://img.shields.io/badge/%20Back%20to%20Module-orange?style=flat-square)](overview.md)

</div>

---

## 🧭 Overview

`jh::sync::ipc::process_launcher<Path, IsBinary>` is a **cross-platform process launcher**
that exposes **`std::thread`-aligned semantics** for spawning and joining child processes.

It encapsulates the fundamental platform differences between:

* **POSIX**: `fork()` + `exec*()` + `waitpid()`
* **Windows**: `CreateProcess()` + `WaitForSingleObject()`

while enforcing **compile-time path validation**, **static identity**, and
**strict lifetime ownership**.

> `process_launcher` is a *launcher*, not a process manager.
> It deliberately provides **no kill, stop, detach, or signal APIs**.

---

## 🎯 Standard Library Correspondence

`process_launcher` is conceptually aligned with:

> **`std::thread`**

### Conceptual mapping

| Aspect            | `std::thread`                | `process_launcher`             |
|-------------------|------------------------------|--------------------------------|
| Unit of execution | Thread                       | Process                        |
| Start             | Constructor                  | `start()`                      |
| Join              | `join()`                     | `wait()`                       |
| Detach            | `detach()`                   | ❌ (intentionally absent)       |
| Destructor rule   | `std::terminate` if joinable | `std::terminate` if not waited |
| Ownership         | Move-only                    | Move-only                      |
| Identity          | Runtime                      | Compile-time (path-bound)      |

In short:

> **`process_launcher` treats processes as threads with stricter identity and security rules.**

---

## 🧱 Compile-Time Identity

Each instantiation of:

```cpp
process_launcher<"path/to/executable", IsBinary>
```

defines a **unique launcher type**, bound at compile time to:

* a specific executable path
* a specific binary/script policy

This identity is:

* **static**
* **non-substitutable**
* **non-polymorphic**

There is no generic "process handle" type by design.

---

## 🛣️ Path Rules and Validation

The template parameter `Path` must be a **POSIX-style relative path**,
validated **entirely at compile time** via `ipc::limits::valid_relative_path`.

### Core constraints

* **Relative paths only**

    * No leading `'/'`
    * No absolute paths
* **No `"./"` segments**
* **Length**: `[1, 128]`
* **Allowed characters**:

  ```
  [A–Z a–z 0–9 _ . - /]
  ```

---

### Parent path policy (`JH_INTERPROCESS_ALLOW_PARENT_PATH`)

| Setting       | Behavior                              |
|---------------|---------------------------------------|
| `0` (default) | Any `".."` segment is forbidden       |
| `1`           | Only leading `"../"` prefixes allowed |

When enabled:

* One or more leading `"../"` are allowed
* The path **must contain additional content**
* Once non-parent content appears, `".."` is forbidden

This prevents directory traversal while still enabling controlled layouts.

---

### Cross-platform normalization

* **POSIX**: path is used as-is, relative to `cwd`
* **Windows**:

    * `'/'` is translated automatically
    * `'\\'` is never required

---

## ⚙️ Binary Policy (`IsBinary`)

The `IsBinary` template parameter exists to simplify **cross-platform build workflows**.

### Behavior

| Platform | `IsBinary == true`              | `IsBinary == false` |
|----------|---------------------------------|---------------------|
| POSIX    | Path used directly              | Path used directly  |
| Windows  | `".exe"` appended automatically; launches directly | Path used as-is; must name a `.bat` or `.cmd` script run through `cmd.exe` |

Typical usage:

* `IsBinary == true`: CMake-built executables
* `IsBinary == false`: a `.bat`/`.cmd` script on Windows, or an executable script with a shebang on POSIX

Windows command scripts run through the system `cmd.exe` with `/d /v:off /s /c`.
Other script types, such as PowerShell `.ps1` files, need their own interpreter
and are not selected automatically. Windows rejects unsupported script
extensions at compile time (case-insensitively) and missing script files before
starting a process.

### Wrapping other Windows scripts

For a script type with an available interpreter, use a `.cmd` or `.bat` wrapper
as the launcher target. The wrapper invokes that interpreter, forwards the
arguments, and returns its exit code. Suppose a project has a PowerShell script
at `tools/check.ps1` and creates `tools/run_check.cmd` beside it. The wrapper
could contain:

```bat
@echo off
powershell.exe -NoProfile -File "%~dp0check.ps1" %*
exit /b %ERRORLEVEL%
```

```cpp
using check_launcher = jh::sync::ipc::process_launcher<"tools/run_check.cmd", false>;
auto check = check_launcher::start({"first", "two words"});
auto result = check.wait();
```

The wrapper is responsible for the selected interpreter's argument syntax.
The Windows command-script argument restrictions described below still apply.

---

## 🔐 Handle Semantics

Each call to `start()` returns a **move-only handle** representing one running process.

### Ownership rules

* The handle **must** be explicitly `wait()`-ed
* Destroying an active handle triggers `std::terminate()`
* Move transfers exclusive ownership
* Assigning into an active handle also terminates the program

These rules are **intentionally identical to `std::thread`**.

---

### Why no detach?

Detached processes:

* obscure lifetime
* complicate error handling
* undermine structured IPC coordination

Therefore:

> **Every launched process must be joined.**

---

## Compile-time Path and Handle Binding

Each `process_launcher<Path, IsBinary>` defines its **own handle type**.

This has important consequences:

* The `Path` template argument and path syntax are fixed and checked at compile time
* Handles cannot be mixed, reused, or forged
* `start()` accepts no runtime executable path, so launch arguments cannot select a different path

### Rationale

This design:

* Preserves compile-time path syntax validation
* Associates distinct handle types with distinct launcher template arguments
* Keeps executable path selection out of `start()`'s runtime arguments

The launcher resolves its relative path against the runtime working directory.
The compile-time template argument does not bind the executable file's identity
or contents and does not protect against external changes to the working directory
or filesystem.

A generic, runtime-configurable launcher was **explicitly rejected**.

---

## 🧠 Semantics Summary

* Launching is **explicit**
* Lifetime is **strictly owned**
* Path syntax is checked at compile time; filesystem resolution happens at runtime
* No implicit cleanup
* No runtime polymorphism

> **If a process is started, it must be waited.
> If it is not waited, the program is wrong.**

---

## Quick Start

```cpp
using launcher_t = jh::sync::ipc::process_launcher<"bin/worker">;

auto h = launcher_t::start();
// ...
h.wait();
```

Multiple launches yield independent handles, all of which must be waited.

### Arguments

`start()` accepts a `jh::runtime_arr<std::string_view>` containing the arguments
after the executable name. Its default value is empty, so existing `start()`
calls still launch without additional arguments. The array is passed by value;
an existing array must be explicitly moved into the call.

```cpp
auto h = launcher_t::start({"first", "two words", ""});
auto result = h.wait();
```

The same call works for a script. Choose its platform-specific path at
compile time, and create the script file before calling `start()`:

```cpp
#if IS_WINDOWS
using script_launcher = jh::sync::ipc::process_launcher<"tools/check.cmd", false>;
#else
using script_launcher = jh::sync::ipc::process_launcher<"tools/check.sh", false>;
#endif

auto script = script_launcher::start({"first", "two words", ""});
auto script_result = script.wait();
```

On POSIX, `start()` copies each argument before `fork()` and passes the copies
as separate `argv` entries to `execv()`. A view may refer to a substring and
does not need a trailing NUL character. The caller must keep the text referred
to by every view valid until `start()` returns. The launcher retains neither
the views nor the copied argument storage after that call. Arguments containing
an embedded NUL character throw `std::invalid_argument` before launching.

On Windows, executable arguments are quoted for the child C runtime's
command-line parser, including empty strings, embedded quotes, and trailing
backslashes. For `.bat` and `.cmd` scripts, arguments are passed through
`cmd.exe`. Script arguments containing `"`, `%`, `!`, `^`, `&`, `|`, `<`, `>`,
`(`, `)`, CR, or LF throw `std::invalid_argument` before launching because
those characters can affect command interpretation. Embedded NUL characters
also throw `std::invalid_argument` on Windows.

---

## ⚠️ Error Handling

* Process creation failures throw `std::runtime_error`
* Unsupported Windows command-script argument characters throw `std::invalid_argument`
* On POSIX, `start()` detects both `fork()` and `exec()` failures before returning a handle
* A successfully executed program that exits with code `1` is returned as the normal value `1`
* Handle misuse results in `std::terminate()`
* These are **programming errors**, not recoverable conditions

This mirrors `std::thread`’s philosophy.

---

## Summary

* `process_launcher` is a `std::thread`-like launcher for processes
* Compile-time validated, relative-only paths
* Strict handle ownership and lifetime rules
* No detach, no kill, no runtime substitution
