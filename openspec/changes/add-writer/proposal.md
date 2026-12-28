# Proposal

## Why

Polyglot can only parse. Fields can already encode their own values, but the application must still place separators, quotes, sizes, and checksums by hand.

## What Changes

- `polyglot::writer` takes the same schema as the parser and a callback. `process(output)` writes one frame into the application's buffer and returns a span of it, or an error.
- The callback gives all fields of a container in one call, in any order. A missing, repeated, or unknown field does not compile.
- A list takes a range of ready values, or a function that appends its elements.
- The writer adds everything else: markers, separators, terminators, escapes, prefixes, `length`, `checksum`, and the key of the message.
- `set` names the quotes, one of those in the schema. An omitted position is stated explicitly.
- The writer does not search values for separators, terminators, or markers. The application gives values that fit.
- `to_region_end` does not compile where the schema fixes the width. The element states it with `size::fixed`.

```cpp
auto fill = [&](auto& data)
{
  return data.fill(set<row_id::row>(set<row_id::code>(42), set<row_id::name, brackets>(name), set<row_id::numbers>(values)));
};

polyglot::writer writer{row_frame{}, fill};
const auto frame = writer.process(output); // [home],[1,2,3],42\n
```

**Out of scope:** sending the bytes; writing a frame in parts; storing values between calls; matching replies to requests and message IDs; binding fields to members of a structure; changes to codecs or parsing.

## Capabilities

### New Capabilities

- `frame-writing`: the call, its output and errors, and what the writer adds.
- `frame-filling`: how the callback gives fields, lists, omitted positions, and quotes.

### Modified Capabilities

- `field-boundaries`: `to_region_end` is rejected where the schema fixes the width.
- `container-splitting`: the same for slots.

## Impact

- New `writer.hpp` and `writer/`, new tests, and `compile_fail` cases.
- `README.md` describes writing, and `AGENTS.md` no longer calls the API of the writer undecided.
