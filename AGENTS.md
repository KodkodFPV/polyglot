# Polyglot project guide

Read this file before changing the library. It covers workflow, style, and architecture. [docs/schema.md](docs/schema.md) is the only description of schema, parsing, and codec behavior; do not restate its rules here. The writer is planned.

## Change approval workflow

- For every request about library design or code, first present a concrete proposal in chat with a representative code example. Explain the API choice and any unresolved behavior.
- Do not edit library code, tests, or documentation in response to such a request until the user explicitly asks to apply the proposed change. A question such as "how should we do this?" is a request for a proposal, not permission to implement it.
- Once the user explicitly authorizes implementation, change only the agreed scope and report what was changed and verified.
- When the user specifies exact edits, make only those edits. Do not expand the scope to fix compilation, update related APIs, refactor, or make tests pass unless the user explicitly requests that work. If the requested edits leave the project unable to compile, report that result without making additional changes.
- Keep answers focused on the user's question. Do not repeat established constraints or add unrelated caveats merely for completeness; mention them only when the user asks or they directly affect the answer.

## Purpose and constraints

- Polyglot is a C++23, header-only library for framing text and binary protocols. Its core must parse received frames and serialize outgoing frames. Protocol-specific layers, such as binary payloads and AT-style commands, may be built on top.
- A frame's field order, field kinds, codecs, size policies, and marker byte sequences are known at compile time. Variable field lengths are resolved while parsing.
- Never use the heap. The application owns input and output buffers. Do not add hidden dynamic allocation, input accumulation, or transport ownership.
- Frame parsing and serialization must use the same frame schema. Keep transport I/O separate: the application decides how to receive and send bytes.
- Prefer small, explicit C++ constructs and readable compile-time checks. Introduce helpers only when they clarify repeated logic. Avoid extra framing mode enums, tag hierarchies, wrappers, or speculative abstractions.
- Match the existing code style. Make design changes incrementally and discuss unresolved behavior before locking it into the API.
- In code examples and edits, do not add cosmetic line breaks inside calls, lambda signatures, template arguments, or fold expressions. Keep an expression on one line when it is readable that way. For example, write `result = result.and_then([&](std::size_t cursor) -> std::expected<std::size_t, err::ID> {` without breaking after `and_then(`.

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

## Architecture

- Keep the implementation, tests, and `docs/schema.md` consistent. When behavior changes, update `docs/schema.md` first and `docs/guide.md` only if its walkthrough is affected.
- Structural rules live in `include/polyglot/schema/check/structure.hpp` as `check::validate_structure`; constraints local to one policy or element live in its declaration. The parser receives a valid model and must not repeat those checks. Only facts that arrive on the wire are checked at runtime.
- Do not add checks for states that the schema or control flow already excludes.
- `Parser` reparses a frame from its first byte on every call and keeps no resume state. It never copies or modifies input.
- Keep byte slicing and field placement in the framing layer; codecs see only value bytes.
- The framing core does not interpret `Bytes` and must not depend on a payload grammar or an external library. Discuss any protocol-specific layer, such as commands or parameters, before adding its types.
- The writer must use the same `Frame` schema and caller-owned storage. Its API is not decided; do not present a tentative signature as an established contract.

## Verification

The `polyglot` CMake target is an interface library, so building it alone does not instantiate templates. Add representative uses to `tests/compile_check.cpp` when changing template behavior, then build and run `polyglot_tests` with CMake/CTest.

Before reviewing a codec, reread its current header and tests. Inspect the branches and boundary values before running tests. Test the intended behavior, including failures, exact buffer sizes, and spare capacity; do not change expected results merely to make tests pass. Report any failing test that reveals an unresolved codec defect.
