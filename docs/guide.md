# Build a frame schema

This guide walks through a basic binary frame. The [specifications](../openspec/specs/) define the full behavior. The writer is not yet implemented; see the [notes on its design](writer.md).

## Where polyglot fits

The receive path is:

```text
input source → application-owned buffer → polyglot frame parser → Bytes / Value / Enum → protocol-specific layer
```

The application collects bytes from any transport. Polyglot finds field boundaries, decodes declared values, and passes a validated frame to a callback. A layer above interprets opaque `Bytes` as commands or other payload data.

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
#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>
#include <polyglot/schema/fields/framing.hpp>
#include <polyglot/schema/frame.hpp>

namespace size = polyglot::size;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

using Header = polyglot::Start<0x02>;
using PayloadLength = polyglot::Length<2, 2, 1, U8>;
using Payload = polyglot::Field<1, polyglot::Bytes<size::ToRegionEnd>>;
using Tail = polyglot::Stop<0x03>;
using Frame = polyglot::Frame<Header, PayloadLength, Payload, Tail>;

Frame frame{Header{}, PayloadLength{}, Payload{}, Tail{}};
```

`Frame` keeps fields in wire order. The `Length` template arguments mean `From = 2`, `To = 2`, `N = 1`, and `Codec = U8`. Positions are zero-based, so this `Length` counts the physical bytes of field 2, `Payload`. `N` is the number of bytes occupied by the `Length` value itself.

| Position | Field           | Wire bytes | Purpose                         |
| :------: | :-------------- | :--------- | :------------------------------ |
| 0        | `Header`        | `02`       | Find the start of the frame.    |
| 1        | `PayloadLength` | `02`       | State that field 2 has 2 bytes. |
| 2        | `Payload`       | `41 42`    | Carry opaque payload bytes.     |
| 3        | `Tail`          | `03`       | Mark the end of the frame.      |

`Field<1, Bytes<size::ToRegionEnd>>` explicitly selects its size policy; `Bytes` has no default policy. The preceding `Length` covers it, so the payload boundary is known. The following `Stop` also marks the end of the frame. `Bytes` leaves the payload uninterpreted; a protocol-specific layer can decode `41 42` according to its own rules.

## 3. Choose a boundary for each payload

The example uses a frame-level `Length`, but fields can also carry their own boundary. These alternatives all describe two value bytes, `41 42`:

| Size policy             | Bytes occupied by the field | How the value ends                           |
| :---------------------- | :-------------------------- | :------------------------------------------- |
| `size::Fixed<2>`        | `41 42`                     | After exactly two bytes.                     |
| `size::Dynamic<1, U8>`  | `02 41 42`                  | After the one-byte prefix says two bytes.    |
| `size::Terminated<','>` | `41 42 2C`                  | At the first comma byte (`2C`).              |
| `size::ToRegionEnd`     | `41 42`                     | At the permitted end assigned by the parent. |

`Dynamic<1, U8>` adds a **local** size prefix immediately before its own value, unlike the separate `Length` field in the running example. `Terminated<','>` ends at the first comma, so the payload itself must not contain one.

`ToRegionEnd` adds nothing to the wire and takes its end from its parent. In this example that is the `Length` covering the payload; without one, the parser would search for the `Stop` marker. The amount of received input is never a boundary. Inside containers, fixed and delimited splitting give every child its own slot. See the [field boundaries](../openspec/specs/field-boundaries/spec.md) specification.

## 4. Decide whether bytes need decoding

Use `polyglot::Field<ID, polyglot::Bytes<Policy>>` when the framing layer only needs to expose a byte region. Use `polyglot::Field<ID, polyglot::Value<T, Policy, Codec>>` when the field itself has a known decoded value of type `T`. For example, a single-byte numeric field can be declared as:

```cpp
using Mode = polyglot::Field<2, polyglot::Value<std::uint8_t, polyglot::size::Fixed<1>, U8>>;
```

`T` must match the codec's `ValueT`. The codec receives only the value bytes, without a prefix or terminator. IDs must be unique within one `Frame` or `Tuple`, whatever the element kind.

Use `polyglot::Field<ID, polyglot::Enum<T, Policy, Cases...>>` when a field maps a finite set of byte sequences to values. It matches declared cases directly, without a value codec:

```cpp
enum class Reply { Ok, Error };
using Status = polyglot::Field<2, polyglot::Enum<Reply, size::Terminated<'\n'>, polyglot::CaseStr<Reply::Ok, "OK">, polyglot::CaseStr<Reply::Error, "ERR">>>;
using ReplyFrame = polyglot::Frame<Status>;
```

This separate schema accepts `OK\n` or `ERR\n`. The newline is not part of the matched value. A complete field with no matching case returns `FieldInvalidEnum`; a missing newline returns `FrameNotReady`. See the [enum matching](../openspec/specs/enum-matching/spec.md) specification for padding and empty cases.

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

  auto on_frame = [&](const polyglot::FrameData<Frame>& data)
  {
    const auto& payload = data.get<1>();
    assert(payload.has_value());
    assert(payload->size() == 2);
    assert(payload->data() == input.data() + 2);

    ++received;
  };

  polyglot::Parser parser{frame, on_frame};

  auto partial = parser.process(std::span{input}.first(3));
  assert(!partial && partial.error() == polyglot::err::ID::FrameNotReady);
  assert(received == 0);

  auto consumed = parser.process(input);
  if (!consumed)
    return 1;

  assert(*consumed == input.size());
  assert(received == 1);
}
```

The parser stores the schema and the callback by value. An invalid schema or an unsuitable callback is a compile-time error, so a parser that compiles is ready to use.

A successful call consumes one frame and invokes the callback once, after all length and checksum checks. To parse another frame from the same input, call `process()` with the remaining bytes.

On `FrameNotReady`, receive more bytes and call `process()` again with the frame from its first byte. The parser keeps nothing between calls, so the application may move or reallocate its buffer in the meantime. Any other error means the frame is invalid; the application decides how to resynchronize.

Do not call `process()` on the same parser from its callback. Callback exceptions propagate to the caller.

## 6. Access values and retain data

Access selects a field by its local ID inside its own `Frame` or `Tuple`, and a list repetition by a runtime index. For a schema containing the `Mode` field from section 4:

```cpp
const auto& mode = data.get<2>();  // const std::optional<std::uint8_t>&
if (mode)
{
  std::uint8_t value = *mode;
  // Process value in the application.
}
```

Every leaf returns `const std::optional<T>&`: a byte span for `Bytes`, the decoded value for `Value` and `Enum`. A position omitted from delimited content has no value.

A container returns a view object by value, which is traversed with the same `get<ID>()`:

```cpp
auto records = data.get<RootID::Records>();
for (std::size_t index = 0; index < records.size(); ++index)
  if (const auto& signal = records[index].get<RecordID::Signal>())
    use(*signal);
```

For the separate `ReplyFrame` from section 4, the callback reads its enum the same way:

```cpp
auto on_reply = [](const polyglot::FrameData<ReplyFrame>& data)
{
  if (const auto& reply = data.get<2>())
    use(*reply);
};
```

`FrameData` is a view, not a snapshot. The next `process()` call overwrites decoded values, and byte spans refer to the application's input. Process the data during the callback or copy what must outlive it.

`Parser` cannot be copied or moved. References captured by the callback must remain valid while the parser is in use.

## 7. Compose containers

These examples use names from `polyglot`. `tests/compile_check.cpp` instantiates both of them.

### Length-prefixed binary records

```cpp
using namespace polyglot;
using U8 = codec::bin::IntegerLE<std::uint8_t>;
using I16 = codec::bin::IntegerLE<std::int16_t>;

enum class RootID { Records };
enum class RecordID { Channel, Signal };

using Channel = Field<RecordID::Channel, Value<std::uint8_t, size::Fixed<1>, U8>>;
using Signal = Field<RecordID::Signal, Value<std::int16_t, size::Fixed<2>, I16>>;
using Record = Tuple<size::Fixed<3>, split::Implicit, Channel, Signal>;
using Records = Field<RootID::Records, List<Record, 0, 8, size::Dynamic<1, U8>, split::Implicit>>;
using Packet = Frame<Records>;
```

The prefix counts record bytes, not records: six content bytes give two records, and zero gives an empty list. A length that is not divisible by three, or that needs more than eight records, is invalid.

### Nested delimited content

```cpp
using namespace polyglot;
using Rest = Bytes<size::ToRegionEnd>;
using DoubleQuote = split::Quote<split::Sequence<'"'>, split::Sequence<'\\'>>;
using Csv = split::Quoted<split::Delimited<','>, DoubleQuote>;

using Items = List<Rest, 0, 8, size::ToRegionEnd, split::Delimited<','>>;
using Row = Tuple<size::Terminated<'\n'>, Csv, Field<1, Rest>, Field<2, Items>, Field<3, Rest>>;
using Message = Frame<Start<'@'>, Field<10, Row>>;
```

For input `@12,"1,2,3",34\n` (`tests/parser_quoted.cpp` parses exactly this frame):

1. `Start` consumes `@`.
2. The row's terminator establishes its content before splitting.
3. The outer split produces three positions: `12`, `"1,2,3"`, and `34`.
4. Removing the second position's markers gives the slot `1,2,3`.
5. The nested list takes that slot and splits it into three elements.

## Where this layer ends

The schema describes wire fields and their boundaries. The application owns transport, buffers, and recovery; a protocol-specific layer interprets `Bytes`.
