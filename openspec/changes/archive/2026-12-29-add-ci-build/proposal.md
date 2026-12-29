# Proposal

## Why

GitHub only validates the specs. Whether the library builds and passes its tests is known only from runs on the computer of the author, and only on Windows.

## What Changes

- A workflow builds polyglot and runs all tests for every pull request and every push to `main`: with GCC 15 on Linux, and with MSVC of Visual Studio 2026 on Windows.
- There a warning is an error. A local build still only shows it.
- The build with GCC uses the sanitizers for addresses and undefined behavior.
- The check of the fields of a frame uses a function instead of a lambda inside another one. MSVC 19.52, the version on GitHub, rejects the old form.
- Two implicit conversions in the binary integer codecs become explicit. GCC reports them only together with the sanitizers.

**Out of scope:** Clang; other versions of the compilers; the Doxygen pages, because the machines have no Doxygen; branch protection, which is a setting of the repository and not a file.

## Capabilities

### New Capabilities

None. No behavior changes, so the change skips specs.

### Modified Capabilities

None.

## Impact

- The new file `.github/workflows/build.yml`.
- `check_frame_elements` in `schema/check/structure.hpp`.
- One line each in `codec/binary_integer_le.hpp` and `codec/binary_integer_be.hpp`.
