# Agent Instructions

These instructions apply to the whole repository and to every coding agent working here. Read this file and `CONTRIBUTING.md` before making changes. Follow both; also follow any more specific `AGENTS.md` in a subdirectory. The contribution guide remains the source of detailed coding, commit, and PR conventions.

## Project layout

- `include/jh/`: public C++ headers and library API; the project is fully header-only.
- `src/`: precompiled translation units and helpers for template instantiation, not the general implementation home.
- `tests/static/`: compile-time checks driven by CMake.
- `tests/tdd/unit/`, `tests/tdd/composed/`: tiny-test unit and multi-module tests; keep one executable and CTest entry per test module.
- `tests/bdd/`: behavior scenarios driven by simple-cucumber.
- `simple-cucumber/`: Gherkin/BDD test support.
- `docs/`: user guides, usage examples, and API documentation.
- `cmake/`, `tests/tools/`: build helpers and test tooling.

Keep changes in the appropriate area and preserve the existing module and test organization.
Put compile-time assertions and compile-pass/fail checks under `tests/static/`; TDD suites should check runtime behavior.

## Container test isolation

- Never bind-mount or otherwise share the whole project checkout with a container. This includes the repository root, `.git/`, and source directories.
- When a container needs source files, copy an explicit source snapshot into the container instead of mounting the project checkout.
- Host/container exchange may use a purpose-specific directory named `build-<purpose>/` at the project root. The existing `.gitignore` rule `*build*/` excludes these directories from Git.
- Treat a mounted `build-<purpose>/` directory as host data. Cleanup may remove only known files created by the current test; never remove the mounted directory itself or use recursive deletion on its mount path.

## Header naming

- The tiny-test and simple-cucumber test frameworks use `.hpp` for all code headers, including aggregate headers.
- JH-Toolkit core headers under `include/jh/` follow an STL-style convention: implementation headers use `.h`, while aggregate headers have no extension.
- Keep each framework's header naming convention consistent when adding or moving headers.

## Header copyright

Every header must have a file-level Doxygen block containing `@file` and `@brief` before `#pragma once`. Non-aggregate headers that provide valid library code require the copyright block and fixed `@author` annotation shown below. Put the copyright block first and the file-level block immediately after it, with no blank line between them. Aggregate headers, translation units (TUs), instantiation helpers, and tests do not need copyright blocks. Test headers may omit `@author`; if included, it may name the actual contributor or contributors, using the same escaped HTML email-link format as the fixed annotation, for example `@author Contributor <a href="mailto:name&#64;example.com">&lt;name\@example.com&gt;</a>`. Put one blank line between the file-level block and `#pragma once`. Preserve the entities and escapes exactly.

Use this exact order and content for a non-aggregate header that provides valid library code:

```text
/**
 * @copyright
 * Copyright 2025 JeongHan-Bae &lt;mastropseudo\@gmail.com&gt;
 * <br>
 * Licensed under the Apache License, Version 2.0 (the "License"); <br>
 * you may not use this file except in compliance with the License.<br>
 * You may obtain a copy of the License at<br>
 * <br>
 *     http://www.apache.org/licenses/LICENSE-2.0<br>
 * <br>
 * Unless required by applicable law or agreed to in writing, software<br>
 * distributed under the License is distributed on an "AS IS" BASIS,<br>
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.<br>
 * See the License for the specific language governing permissions and<br>
 * limitations under the License.<br>
 * <br>
 * Full license: <a href="https://github.com/JeongHan-Bae/JH-Toolkit?tab=Apache-2.0-1-ov-file#readme">GitHub</a>
 */
/**
 * @file example.hpp
 * @brief Brief description of the header.
 * @author JeongHan-Bae <a href="mailto:mastropseudo&#64;gmail.com">&lt;mastropseudo\@gmail.com&gt;</a>
 */

#pragma once
```

## Documentation comments

- Document the behavior of every public API with at least a brief comment explaining what it does. Internal implementation details may be left undocumented or given a short, single-line `///` comment.
- Keep test comments minimal. Add a short comment only when the test's intent or setup is not clear from the test itself; tests do not need public-API-style documentation.
- Write API comments in the project's Doxygen style. Use native Doxygen annotation commands such as `@brief`, `@param`, `@tparam`, and `@return`.
- Start every multi-line Doxygen block with `/**` on its own line; put `@file`, `@brief`, and other commands on following lines. Use `/// @brief ...` for single-line comments. Do not write `/** @xxx` or trailing `///<` comments.
- Use HTML tags for formatting and lists: `<ul><li>...</li></ul>` or `<ol><li>...</li></ol>`. Do not use Markdown bullet lists or numbered lists such as `1.`, `2.`, `3.` in comments.
- Do not use Markdown bold (`**text**`); use HTML bold (`<b>text</b>`).
- Use `<code>...</code>` for inline code and `@code...@endcode` for multiline code. Escape special characters inside code, especially `<` and `>` in C++ template examples (for example, `std::vector&lt;int&gt;`).
- In semantic prose, do not use `->` or `→` as arrows; write `&rarr;` instead. This rule does not apply inside code or code examples.
- Write check and cross marks as HTML entities, such as `&#x2713;` and `&#x2717;`. Write tables with HTML `<table>` markup; do not use Markdown pipe tables.
- Avoid unnecessary escaping in ordinary prose and write HTML tags directly.
- Doxygen comments must not point to Markdown files. Keep the API contract in Doxygen and put extended guides in Markdown without a Doxygen-to-Markdown link or path reference.

## API-defined undefined behavior

- In this library, when an API declares a use undefined behavior, callers must not do it. The library does not dynamically check that use, just as `std::vector::operator[]` need not check an out-of-range index. An unchecked call that happens to work is still outside the API contract.

## Checked addition and timed waits

- Use `jh::detail::addition_lt` / `addition_le` and `multiplication_lt` / `multiplication_le` from `<jh/detail/checked_arithmetic.h>` whenever template or runtime logic must decide whether a nonnegative sum or product is representable and below or at a target. Choose the strict or inclusive predicate to match the contract, and check before forming the arithmetic result; do not duplicate overflow-sensitive arithmetic-and-compare logic in a caller.
- Apply the appropriate predicate to deadline and timeout arithmetic in every library-owned `try_lock_for`, `try_lock_until`, and equivalent timed-wait API. Include all platform branches and wrapper implementations. Preserve each API's documented immediate-attempt, timeout, and notification semantics while capping or otherwise handling values outside the platform's representable range.
- For compile-time size constraints, use compile-pass and compile-fail cases at the representable boundary and beyond it. For runtime timed waits, add red-green cases for maximum or non-finite durations and far-future deadlines when those inputs are accepted by the API. Multiplicative bounds require a multiplication-safe check rather than the addition predicate.

## Branches and changes

- Develop on the latest `<version>-dev` branch. Do not make direct source changes on `main` or `*-LTS`.
- The active branch is `1.4.1-dev`; it will not publish a 1.4.1 release. Its planned direct rename to `1.5.0-dev` is described in `docs/release_policy.md`. Follow the current branch name until that transition occurs.
- Documentation version annotations identify the development-branch period when an API changed. A version remains a valid change label even if that version is later skipped or never published; do not treat the annotation as a release claim.
- Keep changes focused and production-relevant. Follow `CONTRIBUTING.md` for project-specific design, naming, documentation, and verification requirements.

## Compiler support policy

- Treat GCC 15+ and upstream LLVM Clang 20+ on POSIX platforms as the primary combinations. Support Windows with MSYS2 UCRT64 GCC 15+. Apple Clang 15+ has no support commitment.
- Maintain compatibility with the default GCC 13 toolchain on Ubuntu 24.04 LTS through 2029-05-31, inclusive; GCC 13 is not a primary toolchain. The `ubuntu-2404-gcc13` CI job runs only while the UTC date is on or before that day and is skipped starting 2029-06-01. Retire GCC 13-specific code and CI in a coordinated cleanup starting on that date, never before it.
- Keep GCC 13 workarounds visibly guarded by `JH_GCC_LE_13` and explain the compiler-specific failure near each branch. Keep the normal path covered on newer compilers. Do not add a workaround for a failure that can be fixed cleanly for every supported compiler.
- When retiring GCC 13 support, remove the CI date gate and Ubuntu 24.04 GCC 13 job together. Search for every `JH_GCC_LE_13` reference and remove its compatibility branch, including the `ipc_limits.h` path validator and the `immutable_str` test and example declarations. Reassess the GCC 13 restriction in `t_str.h`, remove the version macro from `platform.h` if unused, and update the compiler requirements in `README.md`, `CONTRIBUTING.md`, `docs/build.md`, and affected API documentation. Run the full remaining compiler test suites before completing that cleanup.

## GitHub Actions diagnostics

- Do not use GitHub Actions workflows or workflow-invoked scripts to debug failures. Do not add temporary logs, probes, diagnostic steps, or debug-only builds to them.
- Investigate with the logs already produced, local reproductions, and local toolchain inspection.
- Permanent workflow checks that verify documented behavior are tests, not debug instrumentation, and may be added when required by the project.

## Commits

- Never run `git commit` without the developer's explicit confirmation of the proposed message.
- Before requesting confirmation, write the complete commit message in English to the repository-root `commit.message.tmp`, following the exact format and body rules in `CONTRIBUTING.md`.
- Show the developer the complete contents of `commit.message.tmp` and a concise change summary, then wait. Do not commit before confirmation; after confirmation, commit only as directed by the developer.

## Pull requests

Prepare PRs in English and follow `CONTRIBUTING.md`. Include: the problem solved or change made, whether CI tests back the change, and any breaking changes. Target the appropriate development branch and verify the required CI before requesting review.
