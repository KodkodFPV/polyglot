# Proposal

## Why

One enumeration holds the errors of codecs, fields, the decoder, the encoder, and `frame_data`. A codec can return `frame_not_ready`, and the application waits in vain. `codec_value_out_of_range` means a value that does not fit, but also an output that is too small.

## What Changes

- **BREAKING**: every module has its own enumeration, texts, and context in its own file, instead of `err::id`.
- **BREAKING**: a call in which one module can fail returns `elib::error` of that module. `process()`, `fill`, and the encoder callback return `polyglot::error`, which becomes `elib::error_code_ext`.
- **BREAKING**: `output_buffer_too_small` is an ID of its own.
- A codec and the encoder callback may return errors of the application. They leave `process()` unchanged.

| Module | IDs |
| :-- | :-- |
| `err::codec` | size, character, format, range, output buffer too small |
| `err::field` | start, stop, delimiter, length, checksum, enumeration, size, output buffer too small |
| `err::decoder` | not ready, unknown content, terminator, separator, quote, count, size |
| `err::encoder` | range, count, size |
| `err::data` | omitted, output buffer too small |

```cpp
if (result.error() == polyglot::err::decoder::frame_not_ready)
  return; // receive more bytes
```

An error leaves every call as the module that found it returned it.

**Out of scope:** when a frame is rejected, and which error comes first; other parts of elib.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `errors`: modules, contexts, and types.
- `value-codecs`: the error type of a codec, and an output that is too small.
- The new names of the IDs: `container-splitting`, `content-selection`, `enclosures`, `enum-matching`, `field-boundaries`, `frame-data-access`, `frame-filling`, `frame-parsing`, `frame-writing`, `framing-fields`.

## Impact

- `error.hpp`, a new error file for each module, and the signatures that return errors.
- Tests, `README.md`, and `docs/groups.dox`.
