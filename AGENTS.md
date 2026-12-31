# Polyglot Engineering Rules

[openspec/specs/](openspec/specs/) is the only description of schema, parsing, and codec behavior; do not restate its rules here.

## Change approval workflow

- For every request about library design or code, first present a concrete proposal in chat with a representative code example. Explain the API choice and any unresolved behavior.
- Do not edit library code, tests, or documentation in response to such a request until the user explicitly asks to apply the proposed change. A question such as "how should we do this?" is a request for a proposal, not permission to implement it.
- Exception: the artifacts of a proposed change under `openspec/changes/<change>/` may be drafted without separate permission, because they are the proposal. Library code, tests, documentation, and `openspec/specs/` still wait for explicit approval.
- Once the user explicitly authorizes implementation, change only the agreed scope and report what was changed and verified.
- When the user specifies exact edits, make only those edits. Do not expand the scope to fix compilation, update related APIs, refactor, or make tests pass unless the user explicitly requests that work. If the requested edits leave the project unable to compile, report that result without making additional changes.
- Keep answers focused on the user's question. Do not repeat established constraints or add unrelated caveats merely for completeness; mention them only when the user asks or they directly affect the answer.

## Workflow Sizing (OpenSpec vs. Direct)
- **Tier S** (typo, comment, build-flag tweak, obvious single-file bugfix with no behavioral contract change):
  Skip OpenSpec. Edit directly, obey guardrails below, and run the Verification Harness.
- **Tier M** (new feature, behavioral contract change, protocol/API/IPC modification, multi-module refactor):
  Use OpenSpec (`explore` -> `propose` -> `spec-check` -> Red-Green `apply` -> fresh read-only review (`sdd-change-review` skill) -> `[HIL]`/`[manual]` checks, if any, done or explicitly skipped (`verification.md`) -> pull request approved -> `archive` -> merge). For multi-file non-behavioral refactors/CI work, set `skip_specs: true` in `.openspec.yaml`.
- **Tier L** (multi-session or architectural work):
  Use OpenSpec and run the `session-handoff` skill to keep a concise `<80`-line `openspec/changes/<name>/PROGRESS.md` (listed in `.gitignore` or deleted before/on archive) alongside `tasks.md`.

## Running the OpenSpec Workflow
- **Tier M/L, step by step:** `openspec new change <name>`, then for each artifact (`proposal`, `specs`, `design`, `tasks`) run `openspec instructions <artifact> --change <name>`, write it, and pause for review. Continue with `openspec instructions apply` and `openspec instructions archive` (`--change <name> --json`) and run the actions in their `lifecycle` block. This works in every tool; the `openspec-propose` skill writes all artifacts at once and skips these reviews.
- Push a change only once its specs exist: strict validation rejects a proposal without specs.
- **Base branch:** `main`. Changes start from it and their pull requests target it. Update a change branch by merging the base branch into it. Never rebase or squash: reviews and checks refer to commits by hash.
- **Pull request before archive:** open it when the code is reviewed and every check is closed. Archive as the last commit, after approval, because an archived change is not edited any more. Then merge with a merge commit.
- **Self-contained:** the repository holds everything the workflow needs. A ticket ID or link is only a label: copy the relevant facts into the change, so it can be understood without opening an external tool. No step may require access to an issue tracker, chat, or hosting platform.
- **Unrelated defects found on the way:** do not fix them in the current change. List them under `## Found Along the Way` in `design.md` and tell the user, who decides whether to record them in the project's issue tracker.

## Purpose and constraints

- Polyglot is a C++23, header-only library for framing text and binary protocols. Its core must parse received frames and serialize outgoing frames. Protocol-specific layers, such as binary payloads and AT-style commands, may be built on top.
- A frame's field order, field kinds, codecs, size policies, and marker byte sequences are known at compile time. Variable field lengths are resolved while parsing.
- Never use the heap. The application owns input and output buffers. Do not add hidden dynamic allocation, input accumulation, or transport ownership.
- Frame parsing and serialization must use the same frame schema. Keep transport I/O separate: the application decides how to receive and send bytes.
- Prefer small, explicit C++ constructs and readable compile-time checks. Introduce helpers only when they clarify repeated logic. Avoid extra framing mode enums, tag hierarchies, wrappers, or speculative abstractions.
- Name every identifier in the library, tests, and examples by the rules in [NAMING.md](NAMING.md).
- Match the existing code style. Make design changes incrementally and discuss unresolved behavior before locking it into the API.
- In code examples and edits, do not add cosmetic line breaks inside calls, lambda signatures, template arguments, or fold expressions. Keep an expression on one line when it is readable that way. For example, write `result = result.and_then([&](std::size_t cursor) -> std::expected<std::size_t, error> {` without breaking after `and_then(`.

## Boundaries
- **Always:** Obey Domain Guardrails, run the Verification Harness before finishing, and keep changes scoped to the task.
- **Ask First:** Changing public/wire/IPC contracts, adding third-party dependencies, altering memory/timing budgets, or touching safety-critical paths.
- **Never:** Commit secrets, weaken failing test assertions to hide regressions, silently guess ambiguous contracts, or treat `openspec/changes/archive/` as current living truth.

## Core Guardrails
- Keep core business/protocol logic decoupled from platform I/O so it runs cleanly in fast host tests.
- Every bugfix or behavioral change must name its verification before merge: a deterministic automated test, or a tagged `[compile-check]` / `[HIL]` / `[manual]` check from the levels declared below.

## Architecture

- Keep the implementation, tests, and `openspec/specs/` consistent. Behavior changes start as a spec delta in an OpenSpec change; the archive step merges it into `openspec/specs/`. Update `README.md` if the change affects its examples or descriptions.
- Structural rules live in `include/polyglot/schema/check/structure.hpp` as `check::validate_structure`; constraints local to one policy or element live in its declaration. The decoder receives a valid model and must not repeat those checks. Only facts that arrive on the wire are checked at runtime.
- Do not add checks for states that the schema or control flow already excludes.
- `decoder` reparses a frame from its first byte on every call and keeps no resume state. It never copies or modifies input.
- Keep byte slicing and field placement in the framing layer; codecs see only value bytes.
- The framing core does not interpret `bytes` and must not depend on a payload grammar. Its only external library is elib, and it uses only `<elib/error.h>`. Discuss any protocol-specific layer, such as commands or parameters, before adding its types.
- The encoder uses the same `frame` schema as the decoder and writes in one pass into caller-owned storage. Do not add a storage for given values or a second pass.

## Comments of declarations

Public types, functions, and enumerators have Doxygen comments. Every other type and function has a short comment with `//!`, and so has each overload and specialization, also next to one that has a comment. Type aliases, constants, data members, and deleted functions need none.

The target `polyglot_docs` builds the pages. It fails if a `@param` names no parameter, or if only some parameters of a function are described. It does not find a wrong name behind `@tparam` or `@retval`, a missing `@tparam` or `@return`, or a function without any `@param`: compare these with the declaration by hand.

```cpp
/**
 * Reads a text without its escapes.
 *
 * @tparam Id  The ID of the field.
 *
 * @param output  The memory for the text.
 *
 * @return The text, as a view of the output.
 * @retval err::id::field_omitted  The position is empty.
 */
```

- Start with `/**`; Doxygen ignores `/*`. Do not write `@brief`: the first sentence is the short description.
- Put an empty line between the description, `@tparam`, `@param`, and `@return`, but not between lines of the same kind or between `@return` and `@retval`.
- Write a short comment in one line: `//! The position is empty.` before a type or a function, and `//!< The position is empty.` behind an enumerator or a data member.
- Say what a call needs: purpose, parameters, results, errors, and how long a result lives. Leave the rules to `openspec/specs/`.
- Use `//` inside functions, behind private data members, and for the titles of sections.
- Put public names into a group of [docs/groups.dox](docs/groups.dox): `//! @addtogroup calls` and `//! @{` at the start of the namespace, `//! @}` at its end.
- Give a file an overview with `@file` in front of `#pragma once` only if its parts work together in a way that no single comment shows. Do not repeat the file name in words.

## Header includes

Standard headers in library code and tests follow this order. Include only the headers needed by the file; do not add unused headers to reproduce the full list.

```cpp
#include <cstdint>
#include <cstddef>
#include <cinttypes>
#include <cerrno>
#include <bit>
#include <limits>
#include <random>
#include <memory>
#include <type_traits>
#include <utility>
#include <concepts>
#include <iterator>
#include <cmath>
#include <algorithm>
#include <cstring>
#include <ranges>
#include <charconv>
#include <array>
#include <string_view>
#include <span>
#include <optional>
#include <expected>
#include <system_error>
#include <functional>
#include <atomic>
#include <variant>
#include <chrono>
#include <sstream>
#include <cstdio>
#include <iostream>
#include <string>
#include <tuple>
#include <vector>
#include <experimental/scope>
```

Headers must include their direct dependencies and compile when included on their own.

## Verification Harness
A spec scenario without a tag is verified by an automated test; tag every other scenario with the level that proves it. This project has no `[HIL]` or `[manual]` checks.
- **Build** (zero warnings): `cmake -S . -B build`, then `cmake --build build --config Debug`
- **Automated tests:** `ctest --test-dir build -C Debug -j 16 --output-on-failure` (includes the `compile_fail` tests, which check that invalid schemas are rejected)
- **`[compile-check]`:** proved by a successful build through a static assertion
- **Spec gate:** `openspec validate --all --strict --json`

The `polyglot` CMake target is an interface library, so building it alone does not instantiate templates. Add representative uses to `tests/compile_check.cpp` when changing template behavior, then build and run `polyglot_tests` with CMake/CTest.

Before reviewing a codec, reread its current header and tests. Inspect the branches and boundary values before running tests. Test the intended behavior, including failures, exact buffer sizes, and spare capacity; do not change expected results merely to make tests pass. Report any failing test that reveals an unresolved codec defect.

## Testing policy

- Treat the code under test as a black box: call its public API, and take the expected result from the spec, never from what the code returns now. Only `[compile-check]` assertions and tests of internal helpers may use `check`, `traits`, and `detail`.
- Test what a caller can do, not only the documented examples: other orders of calls, repeated calls, empty and largest inputs, a reused decoder or encoder, and a call after an error.
- If a test fails, find out which side is wrong before you change either. Never adjust a test only to make it pass.
- If the specs do not say what a possible call does, ask. Do not fix the current behavior in a test.
