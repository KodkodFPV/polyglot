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
| `size::Matched`         | `41 42`           | After the longest matching case.   |

Only an `Enum` accepts `size::Matched`, because the other elements have no cases.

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

## Handle different messages

Often the framing and header of a protocol stay the same, while the payload depends on the message. Here a frame starts with the length of its payload and a command byte, which says what the payload means:

```text
02 01 64 00    command 1: a 16-bit speed, 100
02 02 41 42    command 2: a name, "AB"
01 09 FF       a command this application does not know
```

`Contents` lists the possible messages. Each `Content` has a match policy, which selects it by the header, and its own fields:

```cpp
#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/policy/match.hpp>

namespace match = polyglot::match;
using U16 = polyglot::codec::bin::IntegerLE<std::uint16_t>;

enum class MessageID { Command, Speed, Name, Raw };

using MessageLength = polyglot::Length<2, 2, 1, U8>;
using Command = polyglot::Field<MessageID::Command, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>;

using Speed = polyglot::Content<match::Equals<MessageID::Command, 1>, polyglot::Field<MessageID::Speed, polyglot::Value<std::uint16_t, size::Fixed<2>, U16>>>;
using Name = polyglot::Content<match::Equals<MessageID::Command, 2>, polyglot::Field<MessageID::Name, polyglot::Bytes<size::ToRegionEnd>>>;
using Unknown = polyglot::Content<match::Always, polyglot::Field<MessageID::Raw, polyglot::Bytes<size::ToRegionEnd>>>;

using MessageFrame = polyglot::Frame<MessageLength, Command, polyglot::Contents<Speed, Name, Unknown>>;
```

The callback needs an overload for every message. Each one reads the header and its message from the same object, so a message must not reuse an ID of its frame. Two messages may share one.

```cpp
struct OnMessage
{
  void operator()(const polyglot::FrameData<MessageFrame, Speed>& data) const { set_speed(*data.get<MessageID::Speed>()); }
  void operator()(const polyglot::FrameData<MessageFrame, Name>& data) const { set_name(*data.get<MessageID::Name>()); }
  void operator()(const polyglot::FrameData<MessageFrame, Unknown>& data) const { log_unknown(*data.get<MessageID::Command>()); }
};

polyglot::Parser message_parser{MessageFrame{{}, {}, {}}, OnMessage{}};
```

Do not use this `FrameData` after the next `process()` call, which may replace the message that it refers to.

| Policy                     | When it matches                                                                      |
| :------------------------- | :----------------------------------------------------------------------------------- |
| `match::Equals<ID, Value>` | The `Value` or `Enum` field with this ID has this value. It must precede `Contents`. |
| `match::All<Equals...>`    | Every listed `match::Equals` matches.                                                |
| `match::Always`            | Always. Put it last, to receive messages that are not listed.                        |

The first `Content` that matches is parsed. If none does, `process()` returns `ContentUnknown`.

In `Length` and `Checksum`, `Contents` counts as one position, whichever message it carries. `ToRegionEnd` works in a message as it does directly in the frame.

In a text protocol, the start of a line is often the key. An `Enum` under `size::Matched` ends right after its case, so the keys can have different lengths:

```cpp
enum class LineKey { Ok, Quality, Other };
enum class LineID { Key, Text };

using Key = polyglot::Field<LineID::Key, polyglot::Enum<LineKey, size::Matched, polyglot::CaseStr<LineKey::Ok, "OK">, polyglot::CaseStr<LineKey::Quality, "+CSQ: ">, polyglot::CaseStr<LineKey::Other, "">>>;
using Text = polyglot::Field<LineID::Text, polyglot::Bytes<size::ToRegionEnd>>;

using Ok = polyglot::Content<match::Equals<LineID::Key, LineKey::Ok>>;
using Quality = polyglot::Content<match::Equals<LineID::Key, LineKey::Quality>, Text>;
using Other = polyglot::Content<match::Equals<LineID::Key, LineKey::Other>, Text>;

using LineFrame = polyglot::Frame<Key, polyglot::Contents<Ok, Quality, Other>, polyglot::Stop<'\r', '\n'>>;
```

| Line             | Message   | Text   |
| :--------------- | :-------- | :----- |
| `OK\r\n`         | `Ok`      | none   |
| `+CSQ: 21,0\r\n` | `Quality` | `21,0` |
| `RING\r\n`       | `Other`   | `RING` |

The empty case matches when no other one can. Without it, a line with an unlisted key is an error. A line that only starts with a listed key, such as `OKAY`, selects that key and is then an error too. If one key starts another, such as `+CREG` and `+CREGX`, the shorter one is complete only after the next byte arrives, so include the byte that follows a key in its case, as in `+CSQ: `.

The parser does not track requests. If a message is a response, the callback decides which request it answers.

## Exact behavior

The [specifications](openspec/specs/) define every rule, including edge cases, errors, and schema restrictions.
