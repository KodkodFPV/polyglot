# Design

## Context

See `proposal.md` for the motivation. Today, `err::id` is the only enumeration, and `polyglot::error` is `elib::error<err::id>` in all signatures.

Errors mix early. A codec and a marker each have one kind of error. Directly above them, the parser of an element already returns errors of the codec, of the field, and of the decoder, and it calls itself for nested elements. The writer stores the first error of any kind.

## Goals / Non-Goals

**Goals:**

- A signature tells which errors a call can return.
- The errors of a module, their texts, and their `switch` stand in one file.

**Non-Goals:**

- A smaller error inside the decoder and the encoder.

## Decisions

### Modules

| Enumeration | File | Used by |
| :-- | :-- | :-- |
| `err::codec` | `polyglot/codec/error.hpp` | `codec/` |
| `err::field` | `polyglot/schema/error.hpp` | `schema/`, and the decoder and the encoder for the same causes |
| `err::decoder` | `polyglot/decoder/error.hpp` | `decoder.hpp`, `decoder/` |
| `err::encoder` | `polyglot/encoder/error.hpp` | `encoder.hpp`, `encoder/` |
| `err::data` | `polyglot/frame_data/error.hpp` | `frame_data.hpp` |

Each file holds the enumeration and its `elib::error_traits` with the context and a `switch` without `default`. `error.hpp` includes all five and defines `polyglot::error`, so an application needs only this one. The file stands beside the code of its module, so whoever changes a module finds its errors there. `frame_data` gets a folder for it, as `decoder.hpp` and `encoder.hpp` have one. A module includes only the error files that it needs: a library codec sees no error of the decoder.

The enumerations stay in `polyglot::err`, because `polyglot::codec` is already a namespace and `polyglot::decoder` a class.

A cause belongs to the module that knows its rule, not to the one that finds it. The decoder returns `field::invalid_length` when a field contradicts the length, and `field::invalid_checksum` for a wrong checksum.

### Where errors become `polyglot::error`

`polyglot::error` is `elib::error_code_ext`. Every `elib::error` converts to it implicitly, and so does a `std::expected` that holds one, so no function needs a conversion in its source.

| Function | Error type |
| :-- | :-- |
| Library codecs | `elib::error<err::codec>` |
| `decode` and `encode` of markers, `bytes`, and `enumeration` | `elib::error<err::field>` |
| `decode` and `encode` of `value`, `length`, `checksum`, and `size::dynamic` | `polyglot::error`, because their codec may have any error |
| `cursor`, `reader`, `parse_*`, `output`, `process()`, `fill` | `polyglot::error` |
| `get` of a text | `elib::error<err::data>` |

Alternatives:

- One enumeration with ranges of numbers for the modules: smaller, but a codec could still return errors of the decoder, and every module would share one `switch`.
- `elib::error_code` without a text inside: 8 bytes, but the text would be lost at the end, because nothing maps a context back to its enumeration.

Three short names stand beside the enumerations, because these types repeat in the signatures: `polyglot::codec_error`, `polyglot::field_error`, and `polyglot::data_error`. The decoder and the encoder need none, since their errors leave only as `polyglot::error`.

### Errors pass unchanged

No layer replaces an error of a lower one. Whoever finds the cause names it, and the others only return it. A codec without room gives `codec::output_buffer_too_small`; the functions of `schema/` that copy bytes or need a stated width, and `output`, which leaves room for a prefix or an escape, give `field::output_buffer_too_small`. The encoder has no ID of its own for this.

This has two consequences:

- An application that wants to retry with a larger output compares with both IDs.
- A codec sees only its piece of memory. An ASCII number or a text that is too wide for `size::fixed` is therefore `codec::output_buffer_too_small`, although a larger output would not help. In quotes with an escape, the codec writes the text into all the free room, and the encoder finds out behind the escapes that it is too wide: `field::output_buffer_too_small`. A binary codec gives `codec::value_out_of_range`, because it writes the whole field.

An earlier version translated these errors in `value::encode` and in the encoder, to have one ID for each cause. It was dropped: two layers had to know the errors of the layers below them.

A `length`, a `checksum`, and a size prefix used to turn every error of their codec into their own ID. They pass it on now as well. `field::invalid_length` and `field::invalid_checksum` remain for what these fields find themselves: a number that its type or `std::size_t` cannot hold, a frame that contradicts the length, and a checksum that differs.

### Codecs of an application

The concept accepts every error type that converts to `polyglot::error`, except a bare enumeration. A bare one would convert too, but without `elib::error` an enumeration without traits would lose its origin unnoticed.

A codec with `polyglot::error` can return `decoder::frame_not_ready`, and `process()` passes it on. Nothing can prevent this at compile time, and a check at runtime would hide an error of the codec. An error with the number 0 is a success for elib; `README.md` says that own enumerations start at 1.

### Contexts

All contexts start with the bytes `PLG`, so `(context >> 8) == 0x504C47` recognizes polyglot, and the last byte names the module. They are read through `elib::error_traits`; `err::context` is removed.

## Risks / Trade-offs

- [Memory: an error grows from 1 to 24 bytes on x64, `std::optional` of it from 2 to 32, `std::expected<std::size_t, ...>` from 16 to 32, measured with GCC and MSVC] → Accepted: the parser holds one for each nested level. There is no heap.
- [All texts are in every program that parses or writes, because an error reads its text when it converts] → Accepted. They are short constants.
- [No `switch` covers all errors of `process()`] → An application compares IDs, or looks at the context first. `get` and codecs keep a complete `switch`.
- [`codec::output_buffer_too_small` does not tell whether the field or the whole output was too small] → Accepted for simple code. The schema shows which fields have a fixed size.
- [GCC reports a missing text, MSVC does not] → A test reads the text of every ID, as before.
