# polyglot

Polyglot is a C++23, header-only library for describing and parsing text and binary frames. A schema lists the fields of a frame in wire order, and the parser finds their boundaries, decodes their values, and passes each valid frame to a callback.

It never allocates and never copies the input. The application owns the transport and the buffers, and decides what the payload means.

> **Status:** Parsing is implemented and covered by tests. Writing frames is not available yet.

## Add it to a project

```cmake
add_subdirectory(third_party/polyglot)
target_link_libraries(your_target PRIVATE polyglot)
```

## Parse a frame

Suppose a frame has a start byte, a one-byte payload length, the payload, and a stop byte:

```text
02  02  41 42  03
│   │   │      └─ Stop
│   │   └──────── Payload
│   └──────────── Length: the payload has 2 bytes
└──────────────── Start
```

The schema lists the same four fields, and the parser takes the schema and a callback:

```cpp
#include <cstdint>
#include <cstddef>
#include <cassert>
#include <array>
#include <span>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/schema/frame.hpp>
#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>
#include <polyglot/schema/fields/framing.hpp>

namespace size = polyglot::size;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

using Header = polyglot::Start<0x02>;
using PayloadLength = polyglot::Length<2, 2, 1, U8>;
using Payload = polyglot::Field<1, polyglot::Bytes<size::ToRegionEnd>>;
using Tail = polyglot::Stop<0x03>;
using Frame = polyglot::Frame<Header, PayloadLength, Payload, Tail>;

int main()
{
  const std::array<std::uint8_t, 5> input{0x02, 0x02, 0x41, 0x42, 0x03};

  auto on_frame = [](const polyglot::FrameData<Frame>& data)
  {
    const auto& payload = data.get<1>();
    assert(payload && payload->size() == 2);
  };

  polyglot::Parser parser{Frame{Header{}, PayloadLength{}, Payload{}, Tail{}}, on_frame};

  // The frame is not complete yet.
  auto partial = parser.process(std::span{input}.first(3));
  assert(!partial && partial.error() == polyglot::err::ID::FrameNotReady);

  // The whole frame has arrived: the callback runs once.
  auto consumed = parser.process(input);
  assert(consumed && *consumed == 5);
}
```

Each call to `process()` parses one frame from the start of its input:

| Result          | What to do                                                                                             |
| :-------------- | :----------------------------------------------------------------------------------------------------- |
| A byte count    | The callback has run. Call `process()` again with the bytes after the frame to parse the next one.     |
| `FrameNotReady` | Receive more bytes and call `process()` again with the frame from its first byte. The buffer may move. |
| Another error   | The frame is invalid and the callback has not run. The application decides how to resynchronize.       |

An invalid schema does not compile. The parser cannot be copied or moved, and its callback must not call `process()` on the same parser.

## Describe the fields

### Framing fields

These appear only directly in a `Frame`, at most one of each. All are optional.

| Field                                        | Purpose                                                          |
| :------------------------------------------- | :--------------------------------------------------------------- |
| `Start<Bytes...>`                            | Marks the start of the frame.                                    |
| `Stop<Bytes...>`                             | Marks the end of the frame.                                      |
| `Delimiter<Bytes...>`                        | Separates frames; always the last field.                         |
| `Length<From, To, N, Codec>`                 | An `N`-byte count of the bytes in fields `From` through `To`.    |
| `Checksum<T, N, From, To, Codec, Calculate>` | An `N`-byte checksum of the bytes in fields `From` through `To`. |

`From` and `To` are zero-based positions in the frame, not field IDs. In the example, `Length<2, 2, 1, U8>` covers only the payload, which is at position 2.

### Data fields

`Field<ID, Element>` gives an element the ID that the callback uses to read it. IDs are integers or enum values, unique within their `Frame` or `Tuple`.

| Element                   | What the callback gets                                         |
| :------------------------ | :------------------------------------------------------------- |
| `Bytes<Size>`             | The raw bytes, as a span over the input.                       |
| `Value<T, Size, Codec>`   | A value of type `T`, decoded by the codec.                     |
| `Enum<T, Size, Cases...>` | The value of the case whose bytes match. No match is an error. |

```cpp
enum class Reply { Ok, Error };

using Mode = polyglot::Field<1, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>;
using Status = polyglot::Field<2, polyglot::Enum<Reply, size::Terminated<'\n'>, polyglot::CaseStr<Reply::Ok, "OK">, polyglot::CaseStr<Reply::Error, "ERR">>>;
```

The codecs in [include/polyglot/codec](include/polyglot/codec/) cover little- and big-endian integers and floats, and ASCII numbers and text.

### Size policies

Every element states how its end is found. These policies all describe the value `41 42`:

| Policy                  | Bytes on the wire | Where the value ends               |
| :---------------------- | :---------------- | :--------------------------------- |
| `size::Fixed<2>`        | `41 42`           | After exactly two bytes.           |
| `size::Dynamic<1, U8>`  | `02 41 42`        | After the count in its own prefix. |
| `size::Terminated<','>` | `41 42 2C`        | At the first comma.                |
| `size::ToRegionEnd`     | `41 42`           | Where the surrounding region ends. |

For a field directly in a frame, `ToRegionEnd` takes its end from a `Length` that covers it, or from the marker that follows. The amount of received input is never a boundary.

### Containers

`Tuple<Size, Split, Fields...>` holds different fields. `List<Element, Min, Max, Size, Split>` repeats one element. Both can be nested. The split policy says how the content is divided:

| Policy                            | How elements are separated                                      |
| :-------------------------------- | :-------------------------------------------------------------- |
| `split::Implicit`                 | They follow one another, and each finds its own end.            |
| `split::Fixed<N>`                 | Each occupies a slot of `N` bytes.                              |
| `split::Delimited<Bytes...>`      | A separator stands between them.                                |
| `split::Quoted<Split, Quotes...>` | As in `Split`, but an element may be enclosed, as in `"1,2,3"`. |

This frame is a length-prefixed list of up to eight three-byte records:

```cpp
namespace split = polyglot::split;
using I16 = polyglot::codec::bin::IntegerLE<std::int16_t>;

enum class RootID { Records };
enum class RecordID { Channel, Signal };

using Channel = polyglot::Field<RecordID::Channel, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>;
using Signal = polyglot::Field<RecordID::Signal, polyglot::Value<std::int16_t, size::Fixed<2>, I16>>;
using Record = polyglot::Tuple<size::Fixed<3>, split::Implicit, Channel, Signal>;
using Records = polyglot::Field<RootID::Records, polyglot::List<Record, 0, 8, size::Dynamic<1, U8>, split::Implicit>>;
using Packet = polyglot::Frame<Records>;
```

The prefix counts bytes, not records: `06` means two records.

## Read the data

`get<ID>()` reads a field. For `Bytes`, `Value`, and `Enum` it returns a `const std::optional<T>&`, which is empty when a delimited position was omitted. For a container it returns a view that is read the same way:

```cpp
auto on_packet = [](const polyglot::FrameData<Packet>& data)
{
  auto records = data.get<RootID::Records>();
  for (std::size_t index = 0; index < records.size(); ++index)
    if (const auto& signal = records[index].get<RecordID::Signal>())
      use(*signal);
};
```

`FrameData` is a view. The next `process()` call overwrites decoded values, and byte spans point into the application's input, so copy whatever must outlive the callback.

## Exact behavior

The [specifications](openspec/specs/) define every rule, including edge cases, errors, and schema restrictions.
