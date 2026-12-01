<h1 align="center">
  <span>
    <img src="assets/img/cpp.skill.svg"
         alt="C++ Skill Icon"
         width="72" valign="middle">
  </span>
  <span style="font-size: x-large;">&nbsp;</span>
  <span>
    <img src="assets/img/skill.svg"
         alt="JH-Toolkit Skill Icon"
         width="72" valign="middle">
  </span>
  <span style="font-size: x-large;">&nbsp;</span>
  <span style="font-size: x-large;">JH-Toolkit</span>
</h1>

<p align="center">
  <img
    src="https://img.shields.io/endpoint?url=https://raw.githubusercontent.com/JeongHan-Bae/JH-Toolkit/main/version_badge.json"
    alt="badge"
    width="196"
  >
</p>

<p align="center">
  <a href="https://jeonghan-bae.github.io/JH-Toolkit/">
    <picture>
      <!-- Dark mode -->
      <source
        media="(prefers-color-scheme: dark)"
        srcset="https://img.shields.io/badge/API%20Documentation-e5e7eb?logo=github&logoColor=000000"
      />
      <!-- Light mode -->
      <img
        src="https://img.shields.io/badge/API%20Documentation-black?logo=github"
        alt="API Documentation"
        width="196"
      />
    </picture>
  </a>
</p>


<div align="center" style="margin-left: 8%; margin-right: 8%; font-size: medium;">

<strong>
A modern C++20 toolkit built on duck-typed concepts and fully static, template-driven design.
<br><br>
It offers object pooling, safe immutable strings, coroutine-powered async facilities with sync-style syntax,
a lightweight POD framework, expressive metaprogramming utilities, semantically rich range/view extensions, 
inter-process coordination primitives, new associative containers, 
and stable serialization components 
<br> — the core library needs no RTTI and supports concurrent use.
</strong>
</div>
<br>
<div align="center" style="margin-left: 8%; margin-right: 8%; font-size: small;">
In other words, we aim to help you reclaim your understanding of modern C++ from the perspective of a 
"software engineer" rather than a "system programmer/language enthusiast": a language for software development that offers richer semantics, superior
performance, and enhanced security.
</div>

<br>

<div align="center" style="max-width: 80%; margin: 0 auto;">

<!-- ✅ Core Info -->
[![License](https://img.shields.io/github/license/JeongHan-Bae/JH-Toolkit.svg?labelColor=3E434A&color=1F6FEB&logo=github)](https://github.com/JeongHan-Bae/JH-Toolkit/tree/main?tab=Apache-2.0-1-ov-file#readme)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-violet.svg)](https://en.cppreference.com/w/cpp/20)

<!-- ✅ CI / Contributors / Wiki -->
[![CI](https://github.com/JeongHan-Bae/JH-Toolkit/actions/workflows/ci.yml/badge.svg)](https://github.com/JeongHan-Bae/JH-Toolkit/actions/workflows/ci.yml)
[![Contributors](https://img.shields.io/github/contributors/JeongHan-Bae/JH-Toolkit.svg?color=darkcyan)](https://github.com/JeongHan-Bae/JH-Toolkit/graphs/contributors)
[![Wiki](https://img.shields.io/badge/wiki-overview-3A7DFF)](https://github.com/JeongHan-Bae/JH-Toolkit/wiki)
</div>

<div align="center">
  <img
    src="assets/img/Oree.svg"
    alt="Oree mascot"
    width="128"
  >
</div>

<p align="center" style="font-size: large;">
  <strong>Let's meet our mascot — <em>Oree</em></strong>
</p>

<p align="center" style="font-size: medium;">
  <em>Oree</em>, the green-headed duck whose name comes from the Korean word "오리",<br>
  represents the <strong>JH-Toolkit</strong>'s duck-typing approach:<br>
  <strong>if it behaves like a duck, it is a duck.</strong>
</p>

<p align="center" style="font-size: medium;">
  Instead of enforcing inheritance, the toolkit follows <strong>behavioral compatibility</strong>:<br>
  types are accepted based on supported operations rather than inheritance.
</p>

---

## C++20 Baseline

C++20 provides concepts for public template constraints, coroutines for the asynchronous components, and structural
non-type template parameters for compile-time identities. The library also uses C++17 value and view facilities such as
`std::string_view` and `std::variant`. Each component's documented API states its specific behavior and requirements.

---

## 🧰 Build & Platform Guide

The primary combinations are **GCC 15+** and **upstream LLVM Clang 20+** on POSIX platforms. Windows is supported
with MSYS2 UCRT64 GCC 15+. GCC 13 receives compatibility support through **2029-05-31**; Apple Clang and MSVC are
outside the support commitment.
Emscripten wasm32 supports the complete `base` component; conventional
process-to-process IPC does not apply to its execution model.

For complete build instructions, supported toolchains, component installation, and FetchContent usage, refer to the
[Build & Platform Guide](./docs/build.md).
For the 1.4 maintenance plan and the planned 1.5 development transition, see
the [Release and Maintenance Plan](./docs/release_policy.md).

> Covers: toolchains, CMake targets, source installation, FetchContent, and the dual-mode header design.

The JH-Toolkit library has **no runtime dependencies**.
Its **build requirement** is a conforming **C++20 standard library**.
Repository tests use CMake compile checks, tiny-test unit/composed tests, and simple-cucumber behavior scenarios.
For version details, see: [Dependencies](dependencies.toml).

---

## API Documentation References

The suffix-free headers below are recommended API entry points. Each entry page provides a Quick Start and links to the
component guides. Precise public API behavior and caller requirements are available in the
[generated API reference](https://jeonghan-bae.github.io/JH-Toolkit/).

### User-Facing API Entry Points

The list is alphabetical by header name.

<table>
  <tbody>
    <tr>
      <td><code>&lt;jh/atomic_ptr&gt;</code></td>
      <td align="center">⚛️</td>
      <td><a href="docs/entry_points/atomic_ptr.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/async&gt;</code></td>
      <td align="center">🌀</td>
      <td><a href="docs/entry_points/async.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/bloom_filter&gt;</code></td>
      <td align="center">🧱</td>
      <td><a href="docs/entry_points/bloom_filter.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/concepts&gt;</code></td>
      <td align="center">🧩</td>
      <td><a href="docs/entry_points/concepts.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/concurrency&gt;</code></td>
      <td align="center">🎍</td>
      <td><a href="docs/entry_points/concurrency.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/flat_multimap&gt;</code></td>
      <td align="center">🧱</td>
      <td><a href="docs/entry_points/flat_multimap.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/generator&gt;</code></td>
      <td align="center">🌀</td>
      <td><a href="docs/entry_points/generator.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/immutable_str&gt;</code></td>
      <td align="center">🧱</td>
      <td><a href="docs/entry_points/immutable_str.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/ipc&gt;</code> (InterProcess Coordination)</td>
      <td align="center">🛰️</td>
      <td><a href="docs/entry_points/ipc.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/jindallae&gt;</code> (Easter Egg Alias)</td>
      <td align="center">⚗️</td>
      <td><a href="docs/entry_points/jindallae.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/meta&gt;</code></td>
      <td align="center">⚗️</td>
      <td><a href="docs/entry_points/meta.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/ordered_map&gt;</code></td>
      <td align="center">🧱</td>
      <td><a href="docs/entry_points/ordered_map.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/pattern_matcher&gt;</code></td>
      <td align="center">🧩</td>
      <td><a href="docs/entry_points/pattern_matcher.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/pod&gt;</code></td>
      <td align="center">🧊</td>
      <td><a href="docs/entry_points/pod.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/pool&gt;</code></td>
      <td align="center">🎍</td>
      <td><a href="docs/entry_points/pool.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/ranges_ext&gt;</code></td>
      <td align="center">🌗</td>
      <td><a href="docs/entry_points/ranges_ext.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/runtime_arr&gt;</code></td>
      <td align="center">🧱</td>
      <td><a href="docs/entry_points/runtime_arr.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/serio&gt;</code></td>
      <td align="center">🍯</td>
      <td><a href="docs/entry_points/serio.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/sync&gt;</code></td>
      <td align="center">⏱️</td>
      <td><a href="docs/entry_points/sync.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/typed&gt;</code></td>
      <td align="center">🧬</td>
      <td><a href="docs/entry_points/typed.md">Entry Header Guide</a></td>
    </tr>
    <tr>
      <td><code>&lt;jh/views&gt;</code></td>
      <td align="center">🔭</td>
      <td><a href="docs/entry_points/views.md">Entry Header Guide</a></td>
    </tr>
  </tbody>
</table>

---

## 👤 Author

Developed by **JeongHan-Bae**  
📧 [mastropseudo@gmail.com](mailto:mastropseudo@gmail.com)  
🔗 [GitHub Profile](https://github.com/JeongHan-Bae)

## 📜 [License](https://github.com/JeongHan-Bae/JH-Toolkit?tab=Apache-2.0-1-ov-file#readme)

This project is licensed under the **Apache 2.0 License**.  
See the license text at the link above for full details.

## 🤝 [Contributing](https://github.com/JeongHan-Bae/JH-Toolkit?tab=contributing-ov-file#readme)

Contributions are welcome!  
Please refer to the contribution guidelines linked above before opening issues or pull requests.

---

🚀 **Enjoy coding with `jh-toolkit`!**  
