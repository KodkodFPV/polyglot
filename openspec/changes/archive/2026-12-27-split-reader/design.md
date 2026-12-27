# Design

## Context

See `proposal.md` for the motivation and `specs/` for the rules of `decode` and `encode`. What takes part in reading a field today:

| Where | What it does |
| :-- | :-- |
| `parser.hpp`, `make_reader` | gives a field of the frame its limits |
| `parser/size.hpp` | finds the content of an element, one overload for each size policy |
| `parser/container.hpp` | walks through the positions of a container |
| `parser/reader.hpp` | moves, searches, reads quotes, keeps the endings |
| `parser/element.hpp`, `parser/framing.hpp` | interpret the bytes and store the result; clear a storage; hand out quotes |
| `frame_data.hpp` | uses a `reader` to remove escapes |

The tests do not name `reader` or any `parse_*` function, so they can check the parser without an edit.

## Goals / Non-Goals

**Goals:**

- One direction: the parser finds bytes, the field interprets them, the parser stores the result.
- Each part of the old `reader` can be read without the others.
- Fields that a writer can use as they are, in the same place and with the same knowledge.

**Non-Goals:**

- Fewer searches or another order of them. The code moves, but its decisions do not.
- The interface of the writer. It decides how values arrive and in which order fields are written.

## Decisions

### A field decodes its own bytes

```cpp
template<auto... Bytes>
  requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
struct stop : size_policy<size::fixed<sizeof...(Bytes)>>
{
  static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};

  static constexpr std::expected<void, err::id> decode(std::span<const std::uint8_t> bytes)
  {
    if (!std::ranges::equal(bytes, sequence))
      return std::unexpected(err::id::field_invalid_stop);

    return {};
  }

  static constexpr std::expected<std::size_t, err::id> encode(std::span<std::uint8_t> output)
  {
    return detail::copy_bytes(sequence, output);
  }
};
```

| Field | Value | `decode` | `encode` |
| :-- | :-- | :-- | :-- |
| `bytes` | the byte span | returns it | copies it |
| `value` | `Value` | calls the codec | calls the codec |
| `enumeration` | `Value` | finds the case, with zero padding under `size::fixed` | copies the sequence of the case |
| `start`, `stop`, `delimiter` | none | compares the bytes with the sequence | copies the sequence |
| `length` | `std::size_t` | calls the codec; any failure is `field_invalid_length` | the same |
| `checksum` | `Value` | calls the codec; any failure is `checksum_invalid` | the same |

- `field<Id, Element>` inherits the functions. `tuple`, `list`, and `content` have none, because only their members have values.
- The functions are static, handle only the bytes of the value, and do not know the storage. A schema is still described by its type alone.
- A codec knows a format. A field knows what the decoded value means in a frame, and which error to report. One codec serves `value`, `length`, `checksum`, and the prefix of `size::dynamic`, so its work cannot move into a field.

A codec is called only by the type that declares it. The prefix of `size::dynamic` therefore has the same two functions in the policy itself:

```cpp
static constexpr std::expected<std::size_t, err::id> decode(std::span<const std::uint8_t> prefix)
{
  const auto decoded = Codec{}.decode(prefix);

  // The prefix and the content must have a possible size together.
  if (!decoded || std::cmp_greater(*decoded, std::numeric_limits<std::size_t>::max() - N))
    return std::unexpected(err::id::field_invalid_length);

  return static_cast<std::size_t>(*decoded);
}
```

The one comparison replaces two in the parser: a value beyond `std::size_t` is also beyond this limit. The parser takes the prefix, asks the policy for the size, and takes the content.

It has one place for all fields without members:

```cpp
auto decoded = Element::decode(*bytes);
if (!decoded)
  return decoded.error();

if constexpr (requires { result.value; })
  result.value = std::move(*decoded);

return std::nullopt;
```

Alternatives that were rejected:

- The overloads stay in `parser/`. They take a `storage`, which belongs to the parser, so a writer would need its own list of the same fields.
- `value` has no functions of its own, and the parser calls the codec. This saves two lines in `value`, but the parser must then ask each field whether it has a codec.
- A `storage` inside each field. The change `separate-parser-storage` rejected this: a schema must not know what a parser stores.

### `encode` of a field follows the contract of a codec

It writes at the start of the output and returns the number of bytes, so a writer handles a marker, a number, and raw bytes alike: it passes the room that is left and moves on by the result.

```cpp
static constexpr std::expected<std::size_t, err::id> encode(Value value, std::span<std::uint8_t> output)
{
  return detail::write_field<Policy>(output, [&](std::span<std::uint8_t> field) { return Codec{}.encode(value, field); });
}
```

- **A fixed field fills itself.** `decode` gets all `N` bytes with their zeros, so `encode` writes all `N` as well. `size::detail::write_fixed` cuts the output to the fixed size, lets the field write its value, and fills the rest. It stands in `schema/policy/size.hpp`, because the prefix of `size::dynamic` needs it too. `detail::write_field` applies it to the elements whose policy is `size::fixed`. `move-quotes-to-size` decided that filling is a matter of the size policy and not of the codec. That holds: the field knows its size policy, and codecs still write only the value.
- **The width comes from the schema.** A value can no longer write beyond its field, and a binary codec, which takes its width from the output, gets the right one. Where the schema leaves the width open, a `value` takes the `encoded_size` of its codec. Otherwise the room in the buffer would decide how wide a binary number is, and with one byte left a `std::uint16_t` would silently take one byte.
- **`bytes` under `size::fixed` must have that size.** They are the only field without a rule for padding: a reader could not tell zeros of the writer from content.
- **Errors.** `length` and `checksum` report the same error in both directions, because the fault is in that field and not in a value of the application. Missing room is `codec_value_out_of_range`, as in the codecs. If the width is known, it is tested first, so the error does not depend on the integer type of a codec.
- **A `length` and a prefix write a size in the same way**, with `size::detail::encode_size`. Only their limits for reading differ, because a prefix must leave room for its own bytes.
- **Slots stay with the writer.** An element in a slot of `split::fixed<N>`, or at the end of a container with a fixed size, does not know that width, because only the container declares it.

`detail::copy_bytes` in `schema/fields/elements.hpp` tests the room and copies, for the five fields that write a known sequence.

Alternative that was tried first: `encode` writes only the value, and the writer fills every fixed size. A field could then not decode what it had just written, and the writer had to pass each codec the right width.

### Three files instead of one `reader`

| File | Contents | Knows |
| :-- | :-- | :-- |
| `parser/cursor.hpp` | class `cursor`: `position`, `is_finished`, `available`, `advance`, `take`, `behind`, `stands`, `find_longest`, `set_overflow` | the bytes, the position, and the permitted end |
| `parser/quote.hpp` | `escaped_width`, `take_enclosure`, `copy_text` | quotes and escapes |
| `parser/reader.hpp` | class `reader`: `rest`, `before`, `until`, `make_separator`, `with`, `has_endings`, `take_rest`, `find_place` | the endings and the reserved bytes |

`reader` derives from `cursor`: it is a cursor with endings. A member would need a forwarding function for each movement.

The functions for quotes are free and take a `cursor&`. They need no endings, because an enclosure finds its own end. `copy_text` moves here from `frame_data.hpp`: it must agree with `take_enclosure` on where an escape belongs, and both use `escaped_width`. An earlier `quote.hpp` was removed because it held only one or two helpers. This one holds everything that knows escapes.

### No function of the reader calls itself

`stands()` compares two sequences in a row with a loop:

```cpp
constexpr std::expected<bool, err::id> stands(byte_view first, byte_view second = {}) const
{
  if (first.size() + second.size() > m_end)
    return false;

  const auto bytes = available();
  for (std::size_t i = 0; i < first.size() + second.size(); ++i)
  {
    if (i == bytes.size())
      return std::unexpected(err::id::frame_not_ready);

    if (bytes[i] != (i < first.size() ? first[i] : second[i - first.size()]))
      return false;
  }

  return true;
}
```

The room for both sequences is still tested first. Two separate calls would answer `frame_not_ready` where the second sequence cannot fit any more.

A loop over the two sequences with `std::ranges::equal` was tried first and rejected. With GCC at `-O2`, the measured frame below took 10904 bytes, and one call about 45 % more time.

### The traversal of the schema stays

`parse_element`, `parse_content`, and `parse_position` still call each other, because containers nest. The depth is that of the schema, so it is known at compile time.

Alternatives that were rejected:

- Cutting the whole frame first, and decoding its parts afterwards. In `a,"x,y"` and a newline, the end of a row depends on the quotes of its elements, so the cutting has to follow the schema as well.
- A loop with a stack of its own. The types of the elements differ, so it would need function pointers and a state for each level.

### The rest of `parser/`

- `clear` and `set_quote` move to `parser/storage.hpp`, because they only walk through a storage.
- `parse_content` for fields without members moves to `parser/container.hpp`, next to its other overloads.
- `parser/element.hpp` and `parser/framing.hpp` are then empty and removed.

## Risks / Trade-offs

- **The schema is no longer only a description:** `schema/fields/` now also holds the rules for the bytes of a value. In return, a new field is declared, read, and written in one file.
- **`encode` has no caller yet:** only tests use it until the writer exists, and the writer may show that it needs more. It is a template, so it adds no code to a program that only parses.
- **Codecs of an application:** one that writes fewer bytes than its fixed field must accept zeros behind the value. All ASCII codecs of the library do, and the binary ones always write the whole width. No check can find a codec that does not.
- **A field decodes only bytes that fit its size policy:** `enumeration` under `size::fixed<N>` expects `N` bytes, as the parser gives them, and does not test it again.
- **A changed decision that no test notices** → code moves without other edits, except for `stands()` and the results of `decode`. Each step passes all tests. The old and the new parser also give the same values and errors for 1.5 million random inputs in each of six frames, which cover every size policy and the split policies `implicit` and `delimited`.
- **Overload resolution:** `parse_content` is found through its arguments when a template is instantiated, as today. The overload for fields without members only changes its file.
- **Memory:** `reader` has the same data as before, and the storage does not change.
- **Stack:** no effect is expected.
- **Code size and speed:** compared before and after with GCC 15.2 on a 64-bit PC, because `decode` now returns a value instead of writing it. The measured frame has a `start`, a `length`, a terminated list of up to 32 decimals, a `;`-delimited tuple of a quotable text and an `enumeration`, a `checksum`, and a `stop`. The times are the best ones of three alternating runs, for calls with 50 bytes:

  | | Before | After |
  | :-- | :-- | :-- |
  | `-O2`: code | 9860 bytes | 9628 bytes |
  | `-O2`: time | 601 ns | 596 ns |
  | `-Os`: code | 8476 bytes | 8372 bytes |
  | `-Os`: time | 2252 ns | 2145 ns |

  The times differ by less than they do between two runs of the same program.
- **Concurrency:** unchanged. A parser serves one caller at a time.
