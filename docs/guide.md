# Build a frame schema

This guide builds a small binary frame schema and receives its data through a parser callback. The writer is not yet implemented. For all available fields, size policies, and data access methods, see the [schema reference](schema.md).

## Where polyglot fits

The receive path is:

```text
input source → application-owned buffer → polyglot frame parser → Bytes / Value / Enum → protocol-specific layer
```

The input source might be UART or another transport. The application decides how to collect incoming bytes. Polyglot uses a frame schema to find field boundaries and decode declared values. `Parser(frame, callback)` stores the callback once and calls it with `const schema::FrameData<Frame>&` after validating a complete frame. `process()` returns the consumed byte count or an error. A layer above polyglot interprets opaque `Bytes` as commands or other payload data. The planned writer will use the same schema and application-owned output buffers.

When `Parser::process` returns `FrameNotReady`, the application must keep the accumulated bytes at the same addresses and leave them unchanged until parsing completes or fails with another error. The next call must pass the same accumulated prefix with any new bytes appended. Do not move, reallocate, or shift the input buffer while the parser is waiting for the rest of a frame: it retains views into already parsed `Bytes` fields.

## 1. Start with the wire format

Suppose a frame contains a start byte, a one-byte payload length, the payload, and a stop byte:

```text
02  02  41 42  03
│   │   │      └─ Stop = 0x03
│   │   └──────── Payload = 0x41 0x42
│   └──────────── Length = 2 payload bytes
└──────────────── Start = 0x02
```

The second `02` is a count, not another marker. This example uses one-byte little-endian integer encoding for that count; for a single byte, endianness makes no difference.

## 2. Describe each field

```cpp
#include <cstdint>

#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/schema/fields.hpp>
#include <polyglot/schema/frame.hpp>

namespace field = polyglot::schema::field;
namespace size = polyglot::schema::size;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

using Header = field::Start<0x02>;
using PayloadLength = field::Length<2, 2, 1, U8>;
using Payload = field::Bytes<1, size::Remaining>;
using Tail = field::Stop<0x03>;
using Frame = polyglot::schema::Frame<Header, PayloadLength, Payload, Tail>;

Frame frame{Header{}, PayloadLength{}, Payload{}, Tail{}};
```

`Frame` keeps fields in wire order. The `Length` template arguments mean `From = 2`, `To = 2`, `N = 1`, and `Codec = U8`. Positions are zero-based, so this `Length` counts the physical bytes of field 2, `Payload`. `N` is the number of bytes occupied by the `Length` value itself.

| Position | Field           | Wire bytes | Purpose                         |
| :------: | :-------------- | :--------- | :------------------------------ |
| 0        | `Header`        | `02`       | Find the start of the frame.    |
| 1        | `PayloadLength` | `02`       | State that field 2 has 2 bytes. |
| 2        | `Payload`       | `41 42`    | Carry opaque payload bytes.     |
| 3        | `Tail`          | `03`       | Mark the end of the frame.      |

`Bytes<1, size::Remaining>` explicitly selects its size policy; `Bytes` has no default policy. The preceding `Length` covers it, so the payload boundary is known. The following `Stop` also marks the end of the frame. `Bytes` leaves the payload uninterpreted; a protocol-specific layer can decode `41 42` according to its own rules.

## 3. Choose a boundary for each payload

The example uses a frame-level `Length`, but fields can also carry their own boundary. These alternatives all describe two value bytes, `41 42`:

| Size policy             | Bytes occupied by the field | How the value ends                             |
| :---------------------- | :-------------------------- | :--------------------------------------------- |
| `size::Fixed<2>`        | `41 42`                     | After exactly two bytes.                       |
| `size::Dynamic<1, U8>`  | `02 41 42`                  | After the one-byte prefix says two bytes.      |
| `size::Terminated<','>` | `41 42 2C`                  | At the first comma byte (`2C`).                |
| `size::Remaining`       | `41 42`                     | At the known frame end, less any fixed suffix. |

`Dynamic<1, U8>` adds a **local** one-byte size prefix immediately before its own value. It is a different wire layout from the separate `Length` field in the running example. `Terminated<','>` includes the comma in its field on the wire, while the exposed value contains only `41 42`.

`Remaining` adds no local prefix or terminator. Its boundary needs a preceding `Length` range that includes the field, or a following `Stop` or `Delimiter` field. If fixed-size fields follow it, their widths are subtracted from the known frame end. The end of the currently available input does not establish a frame boundary.

An individual `Bytes` field may be empty with any of these policies. A `Value` field may have zero value bytes only if its codec accepts that representation. The complete frame must occupy at least one wire byte: structural validation rejects a frame made entirely of `Fixed<0>` fields. For example, `Bytes<1, Fixed<0>> → Stop` is valid because the stop marker occupies bytes. See [Structural rules](schema.md#structural-rules).

## 4. Decide whether bytes need decoding

Use `field::Bytes<ID, Policy>` when the framing layer only needs to expose a byte region. Use `field::Value<T, ID, Policy, Codec>` when the field itself has a known decoded value of type `T`. For example, a single-byte numeric field can be declared as:

```cpp
using Mode = field::Value<std::uint8_t, 2, polyglot::schema::size::Fixed<1>, U8>;
```

Both kinds use the same size policies. `T` must match the codec's `ValueT`. `Value` passes only the value bytes to its codec: any `Dynamic` prefix or `Terminated` terminator is handled by the framing layer. An ID identifies a field within its own kind; a `Bytes` and a `Value` may share an ID.

Use `field::Enum<T, ID, Policy, Cases...>` when a field maps a finite set of byte sequences to values. It matches declared cases directly, without a value codec:

```cpp
enum class Reply { Ok, Error };
using Status = field::Enum<Reply, 2, size::Terminated<'\n'>, field::Case<Reply::Ok, 'O', 'K'>, field::Case<Reply::Error, 'E', 'R', 'R'>>;
using ReplyFrame = polyglot::schema::Frame<Status>;
```

This separate schema accepts `OK\n` or `ERR\n`. The newline belongs to the field on the wire but is excluded from case matching. A complete field with no matching case returns `FieldInvalidEnum`; a missing newline returns `FrameNotReady`. `Enum` IDs are unique within their own kind, so `Status` and `Mode` can both use ID 2.

`Enum` supports the four policies above plus `ShortestMatch` and `LongestMatch`. With cases `A` and `AB`, `ShortestMatch` selects `A` as soon as that byte is available. `LongestMatch` waits for more input after `A`: it selects `AB` on input `AB`, or `A` on input `AX`, leaving `X` for the following field or frame. The current end of input does not rule out a longer match. See [Enum parsing](schema.md#enum-parsing) for padding, empty cases, and matching rules.

## 5. Receive a frame

Continuing with the `Frame` and `frame` from section 2:

```cpp
#include <cstddef>
#include <array>
#include <span>
#include <cassert>

#include <polyglot/parser.hpp>

int main()
{
  std::size_t received = 0;
  const std::array<std::uint8_t, 5> input{0x02, 0x02, 0x41, 0x42, 0x03};

  auto on_frame = [&](const polyglot::schema::FrameData<Frame>& data)
  {
    auto payload = data.get_bytes<1>();
    assert(payload.size() == 2);
    assert(payload.data() == input.data() + 2);

    // Runtime access uses the field position, not its ID.
    auto by_position = data.get_bytes(2);
    assert(by_position.has_value());
    assert(by_position->data() == payload.data());

    ++received;
  };

  polyglot::Parser parser{frame, on_frame};
  if (!parser.ok())
    return 1;

  auto partial = parser.process(std::span{input}.first(3));
  assert(!partial && partial.error() == polyglot::err::ID::FrameNotReady);
  assert(received == 0);

  auto consumed = parser.process(input);
  if (!consumed)
    return 2;

  assert(*consumed == input.size());
  assert(received == 1);
}
```

The parser stores the schema and the concrete callback object by value. Their template arguments are deduced from the constructor arguments. A compile-time assertion checks that the callback accepts `const schema::FrameData<Frame>&`; its diagnostic shows the recommended signature `void(const polyglot::schema::FrameData<Frame>&)`. A callback returning another type is also accepted, and its result is ignored. Storing the callback does not require `std::function` or heap allocation.

Check `ok()` before parsing; `error()` reports configuration validation errors. `process()` does not perform this check for the caller. A successful call consumes one frame, including framing fields, and invokes the callback exactly once after decoding and all applicable length and checksum checks. To parse another frame in the same input span, call `process()` again with the remaining suffix.

On `FrameNotReady`, no callback runs and parsing retains its current position. Supply the entire accumulated prefix again, with additional bytes appended in stable storage. Other parsing errors also skip the callback and reset the parsing cursors; they return an error without a consumed-byte count. The application decides how to recover or resynchronize its input.

After parsing all fields and validating length and checksum, `process()` rejects a total consumed size of zero with `FrameInvalidSize`. This can occur when matching policies select only empty cases. Individual empty fields remain valid in a frame that consumes at least one byte.

Before invoking the callback, the parser saves the consumed count and resets its parsing cursors for the next frame. Callback exceptions propagate to the caller; in that case `process()` does not return a consumed count. The parser does not interpret application processing failures.

## 6. Access values and retain data

For a schema containing the `Mode` field from section 4, access it inside the callback by ID:

```cpp
auto mode = data.get_value<2>();             // Copies the uint8_t value.
const auto& mode_ref = data.get_value<2>();  // Refers to the parser's value.
```

For runtime access, supply the exact decoded type and the field's zero-based position in the complete schema:

```cpp
auto mode = data.get_value<std::uint8_t>(mode_position);
if (mode)
{
  std::uint8_t value = mode->get();
  // Process value in the application.
}
```

See [Frame data access](schema.md#frame-data-access) for return types and errors. A successful callback receives a fully validated frame with populated fields, so the getters by compile-time ID can access them directly.

For the separate `ReplyFrame` from section 4, the callback uses `get_enum`:

```cpp
auto on_reply = [](const polyglot::schema::FrameData<ReplyFrame>& data)
{
  const Reply& reply = data.get_enum<2>();
  auto by_position = data.get_enum<Reply>(0);
  // Use reply or by_position->get() in the application.
};
```

Here ID 2 belongs to `Status`, while position 0 is its place in `ReplyFrame`. `get_value` accesses only `Value` fields; `get_enum` accesses only `Enum` fields. Both return references to stored values and require the exact type for runtime access.

`FrameData` holds a const reference to the parser's frame. Copying it does not create a snapshot. Byte spans refer to the application-owned input, and decoded-value references refer to fields that subsequent parsing can overwrite. Process the data during the callback, or copy what the application needs into its own storage. Retaining a byte span requires keeping its underlying input bytes alive and unchanged; copying a span or another view does not copy its bytes.

`Parser` cannot be copied or moved because its `FrameData` refers to its own frame. References captured by the callback must also remain valid while the parser uses them.

## Where this layer ends

The schema describes wire fields and their boundaries. The application decides how bytes arrive and where received frames or responses go. A layer above polyglot can interpret `Bytes` as commands, parameters, or another format. Serialization using the same schema remains planned.
