# Proposal

## Why

The library mixes `PascalCase` types and enumerators with `snake_case` functions, and no document says which style new code must follow. Names in the style of the C++ standard library make it read like a part of the language. No released version or known consumer uses the current names in code yet, so this is the cheapest moment to change them.

## What Changes

- **BREAKING**: every public type, alias, enumeration, and enumerator becomes `snake_case`. `polyglot::Frame` becomes `polyglot::frame`, and `err::ID::FrameNotReady` becomes `err::id::frame_not_ready`.
- **BREAKING**: two names would be C++ keywords and get a new word: `Enum` becomes `enumeration`, and `codec::ascii::Float` becomes `codec::ascii::floating_point`.
- Internal functions that share a name with a type start with a verb, for example `find_enclosure()`.
- Compile-time diagnostics use the new names.
- A new `NAMING.md` states the rules, and `AGENTS.md` makes them mandatory.

```cpp
using payload = polyglot::field<1, polyglot::bytes<size::to_region_end>>;
using frame = polyglot::frame<header, payload_length, payload, tail>;
```

Parsing, codecs, and schema restrictions do not change.

**Out of scope:** behavior changes, file and namespace names, the project version, an automatic naming check, archived changes, and other repositories.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

Only names change in the requirements of `container-splitting`, `content-selection`, `enum-matching`, `field-boundaries`, `frame-data-access`, `frame-parsing`, `framing-fields`, `schema-model`, and `value-codecs`.

## Impact

- All headers under `include/polyglot/` except the generated `version.hpp`.
- All tests, and the expected diagnostics in `cmake/CompileChecks.cmake`.
- `README.md`, `AGENTS.md`, and the new `NAMING.md`.
