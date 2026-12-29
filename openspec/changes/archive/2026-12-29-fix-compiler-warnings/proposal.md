# Proposal

## Why

An application that compiles with `/W4` in MSVC, or with `-Wconversion` in GCC, gets warnings from the headers of polyglot. The tests do not show them: they set no warning level, so MSVC uses `/W1`.

## What Changes

- The headers give no warnings under `/W4`, or under `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion`, except C4459.
- A project that adds polyglot with `add_subdirectory` or FetchContent gets its headers as system headers. The compiler then reports nothing about them, C4459 included.
- The tests of polyglot compile with these levels, so a new warning is seen at once.

C4459 says that a local name hides a global one. It depends on the names of the application: a global variable `output`, as in an example of `README.md`, is enough.

**Out of scope:** changes of behavior or of the API; warnings as errors; further levels such as `/Wall` or `-Wshadow`; a check in CI.

## Capabilities

### New Capabilities

None. No behavior changes, so the change skips specs.

### Modified Capabilities

None.

## Impact

- Seven headers: `schema/traits/suffix_width.hpp`, `parser/container.hpp`, `schema/fields/elements.hpp`, and four in `codec/`.
- `CMakeLists.txt`, `cmake/CompileChecks.cmake`, and implicit conversions in `tests/schema_conversion.cpp` and `tests/frame_data.cpp`.
