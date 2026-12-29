# Proposal

## Why

The public types and functions have few comments, and these are written for a reader of the implementation. An application author has to open `README.md` or the specs to learn what a parameter means, how long a result lives, or which errors a call returns.

## What Changes

- Every public type, function, and enumerator gets a Doxygen comment. It says what the thing is for, and what its parameters, results, and errors are.
- Every other type and function, such as those in `detail`, `traits`, and `check`, gets a short one that says what it is for.
- The public names stand in groups, such as calls, size policies, and codecs, and four internal headers get an overview.
- An optional CMake target `polyglot_docs` builds HTML pages with `README.md` as the main page. It fails if a `@param` names a parameter that does not exist.
- `AGENTS.md` states the style of these comments.

```cpp
/**
 * The element ends at the first occurrence of these bytes, which are consumed.
 *
 * `bytes<size::terminated<','>>` reads `41 42 2C` as `41 42`.
 *
 * @tparam Bytes  The terminator, at least one byte.
 */
```

**Out of scope:** changes of code or behavior; pages for `detail`, `check`, and `traits`; a published site; a check in CI; a second description of the rules in `openspec/specs/`.

## Capabilities

### New Capabilities

None. No behavior changes, so the change skips specs.

### Modified Capabilities

None.

## Impact

- Comments in all headers, the new `docs/groups.dox`, `cmake/version.hpp.in`, `CMakeLists.txt`, `README.md`, and `AGENTS.md`.
- Doxygen is needed only for the target. Without it, the build has no such target.
