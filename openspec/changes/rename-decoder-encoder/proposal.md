# Proposal

## Why

`parser` and `writer` do not say what the classes do. `writer` sounds like output to a file or a transport, although it only builds a frame in a buffer of the application. `parser` sounds like the analysis of syntax, although it also checks the frame, decodes its values, and selects the message. The two are opposite directions of one schema, but their names are no pair.

## What Changes

- **BREAKING**: `polyglot::parser` becomes `polyglot::decoder`, and `polyglot::writer` becomes `polyglot::encoder`.
- **BREAKING**: their headers become `polyglot/decoder.hpp` and `polyglot/encoder.hpp`.
- Internal folders, tests, compile-time diagnostics, and all documents use the new names.

```cpp
polyglot::decoder decoder{message_frame{}, on_message{}};
auto consumed = decoder.process(input);

polyglot::encoder encoder{message_frame{}, on_fill{}};
auto encoded = encoder.process<speed>(output);
```

**Out of scope:** behavior changes; `process`, `fill`, `frame_data`, `frame_builder`, and `list_builder`; the verbs "parse" and "write", also in internal functions and capability names; aliases for the old names; archived changes; other repositories.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

Only the two names change, in requirements of all twelve capabilities: `container-splitting`, `content-selection`, `enclosures`, `enum-matching`, `field-boundaries`, `frame-data-access`, `frame-filling`, `frame-parsing`, `frame-writing`, `framing-fields`, `schema-model`, and `value-codecs`.

## Impact

- The headers under `include/polyglot/`, all tests, and `cmake/CompileChecks.cmake`.
- `README.md`, `AGENTS.md`, and `docs/groups.dox`.
