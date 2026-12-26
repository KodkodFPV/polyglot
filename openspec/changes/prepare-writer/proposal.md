# Proposal

## Why

A writer cannot be built on the current contracts. `encode` does not say how many bytes it wrote, text in enclosures keeps its escapes, and messages have no name to address them by.

## What Changes

- **BREAKING**: `encode` returns `std::expected<std::size_t, err::id>` and writes only the value. The writer will fill the rest of a fixed field with zeros.
- Codecs with a natural width declare `encoded_size`.
- `Width`, a parameter of the ASCII number codecs, sets how many bytes a number takes at least, filled with `0` after the sign and prefix. **BREAKING**: it replaces `ZeroPadding`.
- Every codec reports a value that does not fit as `codec_value_out_of_range`.
- `hexadecimal` accepts zero bytes after the digits, and `text` accepts an empty value.
- **BREAKING**: `quote<Open, Close, Escape>` has separate markers, as in `[a,b]`, and a doubled escape is one escape character.
- A new codec `escaped_text` reads and writes text without its escapes. Its value is a view of the input, so nothing is copied.
- **BREAKING**: every `content` starts with an ID, which never appears on the wire. The callback reads it as `data.id`.
- The unused `elib` dependency is removed.

```cpp
using speed = content<message::speed, match::equals<header::command, 0x02>, speed_field>;
```

**Out of scope:** the writer; the choice of quotes when writing; pending requests, timeouts, and retries; replies whose format only the request determines.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `value-codecs`: the `encode` contract, widths, and `escaped_text`.
- `container-splitting`: closing markers and the doubled escape.
- `schema-model`: message IDs.
- `frame-data-access`: the message ID.

## Impact

- All codecs, `schema/concepts.hpp`, `content`, `frame_data`, and the enclosure code of the parser.
- Custom codecs and every schema with `contents` must be updated.
- `CMakeLists.txt` (CMake 3.24 suffices again) and `README.md`.