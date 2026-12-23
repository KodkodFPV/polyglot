# Proposal

## Why

The import of the schema contract left 12 scenarios without a test in this repository. A temporary program confirmed them once, but nothing protects them from a regression.

## What Changes

- Add nine runtime test cases and one section to the parser tests.
- Add one static assertion to the schema structure tests.

**Out of scope:** library code, the specs, and scenarios that already have a test.

## Capabilities

No requirement changes, so the change sets `skip_specs: true`. The tests cover existing scenarios of `field-boundaries`, `container-splitting`, and `frame-parsing`.

### New Capabilities

None.

### Modified Capabilities

None.

## Impact

Six files under `tests/`. The public headers and the CMake files do not change.
