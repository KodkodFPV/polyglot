# Proposal

## Why

A schema describes a frame and also stores what was parsed: every element holds its last value. A writer could not share such a schema as a plain description, and each list repeats its codec for every element. A codec object with settings is accepted, but silently loses them inside a message.

## What Changes

- The parser keeps all parsed values in storage of its own.
- **BREAKING**: a schema is only a type. Its elements have no `value`, `count`, `quote`, or codec object, and a frame is passed to the parser as `frame{}`, without an argument for each field.
- **BREAKING**: a codec with state does not compile. Its settings are template parameters, as in `decimal<T, Width>`.
- **BREAKING**: `frame_data` cannot be made from a `frame`.

Schema declarations, callbacks, `get<Id>()`, `[index]`, results, and errors stay as they are.

```cpp
using frame = polyglot::frame<header, payload_length, payload, tail>;

polyglot::parser parser{frame{}, [](const polyglot::frame_data<frame>& data) { use(*data.get<1>()); }};
```

**Out of scope:** the writer; message IDs; settings of a codec that are chosen at runtime; `bytes` and texts that own their data; decoding on access; new codecs.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `schema-model`: a schema holds no data, and the parser owns the storage.
- `value-codecs`: a codec has no state.
- `frame-parsing`: what the parser stores when it is constructed.

## Impact

- `schema/`, `frame_data.hpp`, `parser.hpp`, and everything in `parser/`.
- Every place that constructs a frame, in the tests and in `README.md`.
- Tests that write values into a `frame` or check `storage_type`. The expected results of the parser tests stay unchanged.
- The names of type aliases in the schema: `value_type` for the C++ type of a value, and the rule for such aliases in `NAMING.md`.
- Less memory for lists of small values.
