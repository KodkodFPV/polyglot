# polyglot

Polyglot is a C++23, header-only library for describing, parsing, and writing text and binary frames. A schema lists the fields of a frame in wire order. The decoder finds their boundaries, decodes their values, and passes each valid frame to a callback. The encoder takes the values from a callback and builds the frame around them.

It never allocates. The decoder copies nothing from the input except a text, which goes into a buffer of the application. The application owns the transport and the buffers, and decides what the payload means.

## Add it to a project

```cmake
add_subdirectory(third_party/polyglot)
target_link_libraries(your_target PRIVATE polyglot)
```

Polyglot needs CMake 3.25 and [elib](https://github.com/senkivvadym/elib), from which it uses only the error type. If your project already has a target `elib::elib`, from `add_subdirectory` or `find_package`, polyglot takes it: add it first, in version 2.9.0 or newer. Otherwise CMake downloads version 2.10.0.

## Parse a frame

Suppose a frame has a start byte, a one-byte payload length, the payload, and a stop byte:

```text
02  02  41 42  03
│   │   │      └─ Stop
│   │   └──────── Payload
│   └──────────── Length: the payload has 2 bytes
└──────────────── Start
```

The schema lists the same four fields, and the decoder takes the schema and a callback:

```cpp
#include <cstdint>
#include <cstddef>
#include <cassert>
#include <array>
#include <span>

#include <polyglot/decoder.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/schema/frame.hpp>
#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>
#include <polyglot/schema/fields/framing.hpp>

namespace size = polyglot::size;
using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;

using header = polyglot::start<0x02>;
using payload_length = polyglot::length<2, 2, 1, u8>;
using payload = polyglot::field<1, polyglot::bytes<size::implicit>>;
using tail = polyglot::stop<0x03>;
using frame = polyglot::frame<header, payload_length, payload, tail>;

int main()
{
  const std::array<std::uint8_t, 5> input{0x02, 0x02, 0x41, 0x42, 0x03};

  auto on_frame = [](const polyglot::frame_data<frame>& data)
  {
    const auto& payload = data.get<1>();
    assert(payload && payload->size() == 2);
  };

  polyglot::decoder decoder{frame{}, on_frame};

  // The frame is not complete yet.
  auto partial = decoder.process(std::span{input}.first(3));
  assert(!partial && partial.error() == polyglot::err::decoder::frame_not_ready);

  // The whole frame has arrived: the callback runs once.
  auto consumed = decoder.process(input);
  assert(consumed && *consumed == 5);
}
```

Each call to `process()` parses one frame from the start of its input:

| Result            | What to do                                                                                             |
| :---------------- | :----------------------------------------------------------------------------------------------------- |
| A byte count      | The callback has run. Call `process()` again with the bytes after the frame to parse the next one.     |
| `frame_not_ready` | Receive more bytes and call `process()` again with the frame from its first byte. The buffer may move. |
| Another error     | The frame is invalid and the callback has not run. The application decides how to resynchronize.       |

An invalid schema does not compile. The decoder cannot be copied or moved, and its callback must not call `process()` on the same decoder.

## Write a frame

The encoder takes the same schema. Its callback gives the values, and the encoder adds everything else, here the start byte, the length, and the stop byte:

```cpp
#include <polyglot/encoder.hpp>

using polyglot::set;

int main()
{
  const std::array<std::uint8_t, 2> letters{0x41, 0x42};

  polyglot::encoder encoder{frame{}, [&](auto& data) { return data.fill(set<1>(letters)); }};

  std::array<std::uint8_t, 64> output;
  auto written = encoder.process(output); // 02 02 41 42 03
  assert(written && written->size() == 5);
}
```

`set<Id>(value)` gives the value of one field. One call of `fill` gives all of them, in any order, and the callback returns its result. A field that is missing, repeated, or unknown does not compile, and neither does a value that would be narrowed, or a callback that forgets `fill`. An integer or character of another type is accepted if its number fits the field.

Each call to `process()` runs the callback once and writes one frame at the start of the output:

| Result   | What to do                                                                                                                   |
| :------- | :--------------------------------------------------------------------------------------------------------------------------- |
| A span   | It shows exactly the bytes of the frame, inside your output. Send them before you use this part of the output again.         |
| An error | There is no frame, and the output holds unspecified bytes. The reason is, for example, a value or an output that is too small. |

An output without enough room gives `output_buffer_too_small`, from `codec` if an ASCII number or a text of an open size finds no room, and otherwise from `field`, so compare with both. An ASCII number or a text that is too wide for a fixed size gives one of them as well, although a larger output does not help there. A binary number that is too wide gives `codec::value_out_of_range`, and a number that the type of the field cannot hold gives `encoder::value_out_of_range`. `bytes` of a wrong size give `field::invalid_size`, and a content whose size the number type of its prefix cannot hold gives `field::invalid_length`.

If the application cannot give the values, the callback returns an error of the application, and `process()` returns it unchanged, as [Handle errors](#handle-errors) shows. The callback then needs an explicit return type, `std::expected<std::span<const std::uint8_t>, polyglot::error>`.

The encoder keeps neither the values nor the output, so a value only has to live until `fill` returns. It must not stand in the output, because the encoder overwrites it. The result of `set` only refers to its value: pass it on directly, and do not store it or return it from a function.

## Handle errors

Each module has its own errors, in a file beside its code:

| Errors         | File                                                          | When                                                                     |
| :------------- | :------------------------------------------------------------ | :----------------------------------------------------------------------- |
| `err::codec`   | [codec/error.hpp](include/polyglot/codec/error.hpp)           | Bytes and a value do not convert.                                        |
| `err::field`   | [schema/error.hpp](include/polyglot/schema/error.hpp)         | A marker, a length, a checksum, or a case is wrong, or there is no room. |
| `err::decoder` | [decoder/error.hpp](include/polyglot/decoder/error.hpp)       | The frame is incomplete, or its parts do not end where they must.        |
| `err::encoder` | [encoder/error.hpp](include/polyglot/encoder/error.hpp)       | The given values do not fit the schema.                                  |
| `err::data`    | [frame_data/error.hpp](include/polyglot/frame_data/error.hpp) | A text is omitted, or its buffer is too small.                           |

`process()` can return an error of any module, so its error type is `polyglot::error`, a short name for `elib::error_code_ext`. It compares with every ID and holds its number, its text, and the context of its module:

```cpp
void report(polyglot::error error);

void receive(std::span<const std::uint8_t> input)
{
  const auto consumed = decoder.process(input);
  if (consumed || consumed.error() == polyglot::err::decoder::frame_not_ready)
    return;

  // For example: invalid checksum
  std::cout << consumed.error().description() << '\n';

  report(consumed.error());
}
```

The same type takes the errors of other libraries that use elib, so `report` can be one place for all of them. The numbers of two modules may be equal, so compare with an ID and not with a number. The contexts of polyglot all start with the bytes `PLG`: `error.context() >> 8 == 0x504C47`. The texts are constants, but their wording may change.

A call in which only one module can fail names it in its type: reading a text returns `polyglot::data_error`, and a codec of the library `polyglot::codec_error`. Their `value()` is the ID itself, for a `switch` over all of them.

An application can have errors of its own. Their numbers start at 1, because 0 means success:

```cpp
enum class sensor_error : std::uint8_t { offline = 1 };

template<>
struct elib::error_traits<sensor_error>
{
  static constexpr std::uint32_t context = 0x53454E53;
  static constexpr std::string_view message(sensor_error) { return "sensor is offline"; }
};

auto on_measure = [](auto& data) -> std::expected<std::span<const std::uint8_t>, polyglot::error>
{
  const std::optional<std::uint8_t> measured = read_sensor();
  if (!measured)
    return std::unexpected(sensor_error::offline);

  return data.fill(polyglot::set<1>(*measured));
};
```

`process()` then returns `sensor_error::offline`. A codec of the application can do the same. No call replaces an error with another one.

## Describe the fields

### Framing fields

These appear only directly in a `frame`, at most one of each. All are optional.

| Field                                        | Purpose                                                          |
| :------------------------------------------- | :--------------------------------------------------------------- |
| `start<Bytes...>`                            | Marks the start of the frame.                                    |
| `stop<Bytes...>`                             | Marks the end of the frame.                                      |
| `delimiter<Bytes...>`                        | Separates frames; always the last field.                         |
| `length<From, To, N, Codec>`                 | An `N`-byte count of the bytes in fields `From` through `To`.    |
| `checksum<T, N, From, To, Codec, Calculate>` | An `N`-byte checksum of the bytes in fields `From` through `To`. |

`From` and `To` are zero-based positions in the frame, not field IDs. In the example, `length<2, 2, 1, u8>` covers only the payload, which is at position 2.

### Data fields

`field<Id, Element>` gives an element the ID that the callback uses to read it. IDs are integers or enum values, unique within their `frame` or `tuple`.

| Element                          | What the callback gets                                         |
| :------------------------------- | :------------------------------------------------------------- |
| `bytes<Size>`                    | The raw bytes, as a span over the input.                       |
| `value<T, Size, Codec>`          | A value of type `T`, decoded by the codec.                     |
| `enumeration<T, Size, Cases...>` | The value of the case whose bytes match. No match is an error. |

```cpp
enum class reply { ok, error };

using mode = polyglot::field<1, polyglot::value<std::uint8_t, size::fixed<1>, u8>>;
using status = polyglot::field<2, polyglot::enumeration<reply, size::terminated<'\n'>, polyglot::case_str<reply::ok, "OK">, polyglot::case_str<reply::error, "ERR">>>;
```

The codecs in [include/polyglot/codec](include/polyglot/codec/) cover little- and big-endian integers and floats, and ASCII numbers and text. A codec has no state: its settings are template parameters, as in `decimal<T, Width>`.

You can write your own codec. This one reads two decimal digits from one byte, so `42` on the wire is the number 42:

```cpp
struct packed_decimal
{
  using value_type = std::uint8_t;

  static constexpr bool accepts_size(std::size_t size) { return size == 1; }

  constexpr std::expected<std::uint8_t, polyglot::codec_error> decode(std::span<const std::uint8_t> bytes) const
  {
    if (bytes.size() != 1)
      return std::unexpected(polyglot::err::codec::invalid_size);

    const unsigned tens = bytes[0] >> 4;
    const unsigned ones = bytes[0] & 0x0F;
    if (tens > 9 || ones > 9)
      return std::unexpected(polyglot::err::codec::invalid_format);

    return static_cast<std::uint8_t>(tens * 10 + ones);
  }

  constexpr std::expected<std::size_t, polyglot::codec_error> encode(std::uint8_t value, std::span<std::uint8_t> output) const
  {
    if (value > 99)
      return std::unexpected(polyglot::err::codec::value_out_of_range);
    if (output.empty())
      return std::unexpected(polyglot::err::codec::output_buffer_too_small);

    output[0] = static_cast<std::uint8_t>((value / 10) << 4 | value % 10);
    return 1;
  }
};

using minute = polyglot::field<1, polyglot::value<std::uint8_t, size::fixed<1>, packed_decimal>>;
```

`decode` can get any number of bytes from the wire, so it checks the size itself. Instead of `polyglot::codec_error`, the error type may be `elib::error` of your own enumeration, or `polyglot::error` for both. [concepts.hpp](include/polyglot/schema/concepts.hpp) lists everything that a codec provides.

### Size policies

Every element states how its end is found. These policies all describe the value `41 42`:

| Policy                  | Bytes on the wire | Where the value ends               |
| :---------------------- | :---------------- | :--------------------------------- |
| `size::fixed<2>`        | `41 42`           | After exactly two bytes.           |
| `size::dynamic<1, u8>`  | `02 41 42`        | After the count in its own prefix. |
| `size::terminated<','>` | `41 42 2C`        | At the first comma.                |
| `size::implicit`        | `41 42`           | Nothing on the wire says it.       |
| `size::matched`         | `41 42`           | After the longest matching case.   |

Only an `enumeration` accepts `size::matched`, because the other elements have no cases. Two more policies, `size::quoted` and `size::quotable`, are described under [Quotes](#quotes).

An element under `size::implicit` ends where its surroundings end it: at the end of a prefixed or fixed container, or at the nearest separator, terminator, or closing marker. For a field directly in a frame, this is the end of a `length` that covers it, or the marker that follows. A container can also end by itself, see [Containers](#containers). The amount of received input is never a boundary.

### Containers

`tuple<Size, Split, Fields...>` holds different fields. `list<Element, Min, Max, Size, Split>` repeats one element. Both can be nested. The split policy says how the content is divided:

| Policy                       | How elements are separated            |
| :--------------------------- | :------------------------------------ |
| `split::implicit`            | They follow one another directly.     |
| `split::delimited<Bytes...>` | A separator stands between them.      |

Every element finds its own end, except a single value under `size::implicit`: it stops at the next separator, or at the end of a container around it. In all other elements, these bytes are content: a list that ends with `00` can hold prefixed elements that contain `00`. Without separators, a list therefore cannot repeat such an open value.

This frame is a length-prefixed list of up to eight three-byte records:

```cpp
namespace split = polyglot::split;
using i16 = polyglot::codec::bin::integer_le<std::int16_t>;

enum class root_id { records };
enum class record_id { channel, signal };

using channel_field = polyglot::field<record_id::channel, polyglot::value<std::uint8_t, size::fixed<1>, u8>>;
using signal_field = polyglot::field<record_id::signal, polyglot::value<std::int16_t, size::fixed<2>, i16>>;
using record = polyglot::tuple<size::implicit, split::implicit, channel_field, signal_field>;
using records = polyglot::field<root_id::records, polyglot::list<record, 0, 8, size::dynamic<1, u8>, split::implicit>>;
using packet = polyglot::frame<records>;
```

The prefix counts bytes, not records: `06` means two records.

The record needs no size. If the elements of a container follow one another directly, find their own ends, and are of a fixed number, the container ends behind the last one. This is true for a `tuple`, and for a `list` whose `Min` and `Max` are equal. The records may therefore have different lengths, as here, where each one has a type and data with their own prefix:

```cpp
enum class option_id { options, type, data };

using option_type = polyglot::field<option_id::type, polyglot::value<std::uint8_t, size::fixed<1>, u8>>;
using option_data = polyglot::field<option_id::data, polyglot::bytes<size::dynamic<1, u8>>>;
using option = polyglot::tuple<size::implicit, split::implicit, option_type, option_data>;
using options = polyglot::field<option_id::options, polyglot::list<option, 0, 16, size::dynamic<1, u8>, split::implicit>>;
using option_frame = polyglot::frame<options>;
```

`07 01 02 61 62 02 01 63` holds the option 1 with `61 62` and the option 2 with `63`.

A `list` of exactly eight numbers is `polyglot::list<number, 8, 8, size::implicit, split::implicit>`. A list with a variable number of elements, and every container with separators, needs a size or surroundings that end it.

### Quotes

A `size::quote` has an opening marker, a closing marker, and optionally an escape. Two size policies use it:

| Policy                      | What it accepts                                                        |
| :-------------------------- | :--------------------------------------------------------------------- |
| `size::quoted<Quotes...>`   | Only an element in quotes.                                             |
| `size::quotable<Quotes...>` | An element in quotes, or one without them that ends as `size::implicit`. |

This row has a name in quotes and a number that may have them:

```cpp
#include <string_view>

#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_text.hpp>

using double_quote = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'\\'>>;

enum class place_id { row, name, code };

using place_name = polyglot::field<place_id::name, polyglot::value<std::string_view, size::quoted<double_quote>, polyglot::codec::ascii::text>>;
using place_code = polyglot::field<place_id::code, polyglot::value<std::uint16_t, size::quotable<double_quote>, polyglot::codec::ascii::decimal<std::uint16_t>>>;
using place_row = polyglot::tuple<size::terminated<'\n'>, split::delimited<','>, place_name, place_code>;
using place_frame = polyglot::frame<polyglot::field<place_id::row, place_row>>;
```

| Line             | Name      | Code                            |
| :--------------- | :-------- | :------------------------------ |
| `"my home",42\n` | `my home` | 42                              |
| `"a,b","42"\n`   | `a,b`     | 42                              |
| `my home,42\n`   |           | Error: `decoder::invalid_quote` |

Inside quotes, separators and terminators are content. Codecs get the bytes without the markers, so any element can have quotes.

On a `tuple` or `list`, the quotes stand around the whole content. This list reads `"1,2,3"`:

```cpp
using number_list = polyglot::list<polyglot::bytes<size::implicit>, 0, 8, size::quoted<double_quote>, split::delimited<','>>;
```

The closing marker ends a container like a terminator: inside an element that finds its own end, it is content. Elements in brackets can therefore hold texts in quotes, or further brackets. This list reads `(2,"a)b"),(1,"c")`:

```cpp
enum class entry_id { entries, state, name };

using parentheses = size::quote<size::sequence<'('>, size::sequence<')'>>;
using entry_state = polyglot::field<entry_id::state, polyglot::value<std::uint16_t, size::implicit, polyglot::codec::ascii::decimal<std::uint16_t>>>;
using entry_name = polyglot::field<entry_id::name, polyglot::value<std::string_view, size::quoted<double_quote>, polyglot::codec::ascii::text>>;
using entry = polyglot::tuple<size::quoted<parentheses>, split::delimited<','>, entry_state, entry_name>;
using entries = polyglot::field<entry_id::entries, polyglot::list<entry, 0, 8, size::implicit, split::delimited<','>>>;
using entry_frame = polyglot::frame<entries, polyglot::stop<'\n'>>;
```

If a closing marker gets lost, the decoder takes the following lines as content and returns `frame_not_ready` until another marker arrives. The application limits this wait, for example by the size of its buffer.

### Optional fields

Some formats leave out the last fields of a row together with their separators. `polyglot::optional` marks a field that a `tuple` may end before:

```cpp
enum class network_id { row, channel, name, width };

using network_channel = polyglot::field<network_id::channel, polyglot::value<std::uint16_t, size::implicit, polyglot::codec::ascii::decimal<std::uint16_t>>>;
using network_name = polyglot::field<network_id::name, polyglot::value<std::string_view, size::implicit, polyglot::codec::ascii::text>>;
using network_width = polyglot::field<network_id::width, polyglot::value<std::uint16_t, size::implicit, polyglot::codec::ascii::decimal<std::uint16_t>>>;
using network_row = polyglot::tuple<size::terminated<'\n'>, split::delimited<','>, network_channel, polyglot::optional<network_name>, polyglot::optional<network_width>>;
using network_frame = polyglot::frame<polyglot::field<network_id::row, network_row>>;
```

| Line            | Channel | Name   | Width                           |
| :-------------- | :------ | :----- | :------------------------------ |
| `5,home,20\n`   | 5       | `home` | 20                              |
| `5,,20\n`       | 5       |        | 20                              |
| `5,home\n`      | 5       | `home` |                                 |
| `5\n`           | 5       |        |                                 |
| `5,home,20,1\n` |         |        | Error: `decoder::invalid_count` |

The marker is about the position, not about the value. Between separators, any field can be left empty, as the name in the second line, also one without the marker. Without it, only the separator must be there.

Optional fields stand at the end of a `tuple` with separators. If all its fields are optional, the tuple may also be empty.

### Fields before a marker

Often a checksum or another field of a known width stands between the data and the marker, and nothing states the length of the data. This frame has a row, four characters, and a `;`:

```text
a,"x;y"1234;
```

Each field starts where the one before it ends. A value in quotes, with a prefix, or of a fixed size shows its end, and a container with separators ends behind the first element that no separator follows. Only a single value under `size::implicit` and a list without separators show no end. They get everything before the nearest separator or marker, and leave the fields in front of it their bytes.

Use a `length`, or a terminator in front of these fields, in the following cases. Otherwise the decoder returns an error or, less often, a wrong frame:

- The checksum is binary, or another field before the marker can hold any byte. It may then contain the marker or a separator.
- The marker can stand in the elements of a list without separators, even in quotes.
- A list of containers, or of elements that need their quotes, may be empty or end with an omitted element.
- A tuple with optional fields may hold no values at all, and its first or second field needs bytes, such as its quotes.

## Read the data

`get<Id>()` reads a field. For `bytes`, `value`, and `enumeration` it returns a `const std::optional<T>&`, which is empty when a delimited position was omitted or an optional field is missing. For a container it returns a view that is read the same way:

```cpp
auto on_packet = [](const polyglot::frame_data<packet>& data)
{
  auto records = data.get<root_id::records>();
  for (std::size_t index = 0; index < records.size(); ++index)
    if (const auto& signal = records[index].get<record_id::signal>())
      use(*signal);
};
```

A text, which is a `value` of type `std::string_view`, may contain escapes. Read it into a buffer, which receives the text without them:

```cpp
auto on_place = [](const polyglot::frame_data<place_frame>& data)
{
  std::array<char, 32> buffer;

  // "say \"hi\"" becomes: say "hi"
  if (const auto name = data.get<place_id::row>().get<place_id::name>(buffer))
    use_name(*name);
};
```

The result is a `std::expected<std::string_view, polyglot::data_error>`. Its error is `data::omitted` for an omitted position or a missing optional field, and `data::output_buffer_too_small` if the buffer is too small. In a list, call `get(index, buffer)`. To read the raw bytes without a copy, declare the element as `bytes`.

`frame_data` is a view. The next `process()` call overwrites decoded values, and byte spans point into the application's input, so copy whatever must outlive the callback. A text in your own buffer stays valid.

## Give the values

For a `tuple`, `set` takes the `set` of every member, again in any order. This line holds a time and a point:

```cpp
enum class sample_id { line, time, point, x, y };

template<sample_id Id>
using decimal_field = polyglot::field<Id, polyglot::value<std::uint16_t, size::implicit, polyglot::codec::ascii::decimal<std::uint16_t>>>;

using point = polyglot::field<sample_id::point, polyglot::tuple<size::implicit, split::delimited<'/'>, decimal_field<sample_id::x>, decimal_field<sample_id::y>>>;
using sample_line = polyglot::tuple<size::terminated<'\n'>, split::delimited<','>, decimal_field<sample_id::time>, point>;
using sample_frame = polyglot::frame<polyglot::field<sample_id::line, sample_line>>;

polyglot::encoder sample_encoder{sample_frame{}, [](auto& data)
{
  return data.fill(set<sample_id::line>(set<sample_id::time>(7), set<sample_id::point>(set<sample_id::x>(1), set<sample_id::y>(2))));
}};
```

This writes `7,1/2\n`. Under `split::delimited`, `std::nullopt` or an empty `std::optional` omits a position: with `set<sample_id::point>(std::nullopt)`, the line is `7,\n`.

`set` also gives every [optional field](#optional-fields), with `std::nullopt` or an empty `std::optional` for a missing one. Those at the end get no separators:

```cpp
polyglot::encoder network_encoder{network_frame{}, [](auto& data)
{
  return data.fill(set<network_id::row>(set<network_id::channel>(5), set<network_id::name>("home"), set<network_id::width>(std::nullopt)));
}};
```

This writes `5,home\n`. If the name is missing as well, the line is `5\n`, and with only the width it is `5,,20\n`. Without any value, the line is `,\n`, because a tuple that needs a field must not be empty.

`set<Id, Quote>` names the quotes around an element, one of those in its size policy. Here is an encoder for the row with a name and a code from [Quotes](#quotes):

```cpp
polyglot::encoder place_encoder{place_frame{}, [](auto& data)
{
  return data.fill(set<place_id::row>(set<place_id::name, double_quote>("say \"hi\""), set<place_id::code>(42)));
}};
```

This writes the following line:

```text
"say \"hi\"",42\n
```

In a text, the encoder puts the escape before every closing marker and every escape. An element under `size::quoted` must name its quotes, and one under `size::quotable` stands without them if you name none. The encoder never chooses quotes itself. It writes `bytes` as given, so they must already hold their escapes.

A `list` takes a range of values, such as a `std::array` or a `std::vector`, or a function that appends the elements:

```cpp
using quoted_text = polyglot::value<std::string_view, size::quoted<double_quote>, polyglot::codec::ascii::text>;
using name_list = polyglot::list<quoted_text, 0, 8, size::terminated<'\n'>, split::delimited<','>>;
using name_frame = polyglot::frame<polyglot::field<1, name_list>>;

void append_names(polyglot::list_builder<name_list>& list)
{
  for (const std::string_view name : {"home", "my car"})
    list.append<double_quote>(name);
}

polyglot::encoder name_encoder{name_frame{}, [](auto& data) { return data.fill(set<1>(append_names)); }};
```

This writes `"home","my car"\n`. `append` takes what `set` takes: a value, the `set` of every member of a tuple, or the source of an inner list. The function is called once, while the frame is written, and may also be a lambda. In a lambda with `auto& list`, C++ needs the word `template` before a name with quotes: `list.template append<double_quote>(name)`. A range works only for elements that need neither `set` nor quotes, and a string literal is no range here, because it ends with a zero.

The function must not call `fill`.

The encoder does not search your values. A text with a separator or a terminator, and without quotes, gives a frame that the decoder reads differently. Use values that fit the schema, or put them in quotes.

The encoder does not report these conflicts either:

- Quotes protect every text only if they have an escape, and if their closing marker has one byte. With `>>`, a text that ends with `>` closes them one byte too early.
- A calculated prefix can equal a terminator or marker of the container around it. The prefix of a ten-byte text is `0A`, which ends a list that is terminated by `\n`.
- A calculated checksum can equal the marker behind it. Then the decoder ends a `size::implicit` field one byte too early. A `length` that covers the field avoids this, because the decoder does not search for a marker then.

## Handle different messages

Often the framing and header of a protocol stay the same, while the payload depends on the message. Here a frame starts with the length of its payload and a command byte, which says what the payload means:

```text
02 01 64 00    command 1: a 16-bit speed, 100
02 02 41 42    command 2: a name, "AB"
01 09 FF       a command this application does not know
```

`contents` lists the possible messages. Each `content` has a match policy, which selects it by the header, and its own fields:

```cpp
#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/policy/match.hpp>

namespace match = polyglot::match;
using u16 = polyglot::codec::bin::integer_le<std::uint16_t>;

enum class message_id { command, speed, name, raw };

using message_length = polyglot::length<2, 2, 1, u8>;
using command = polyglot::field<message_id::command, polyglot::value<std::uint8_t, size::fixed<1>, u8>>;

using speed = polyglot::content<match::equals<message_id::command, 1>, polyglot::field<message_id::speed, polyglot::value<std::uint16_t, size::fixed<2>, u16>>>;
using name = polyglot::content<match::equals<message_id::command, 2>, polyglot::field<message_id::name, polyglot::bytes<size::implicit>>>;
using unknown = polyglot::content<match::always, polyglot::field<message_id::raw, polyglot::bytes<size::implicit>>>;

using message_frame = polyglot::frame<message_length, command, polyglot::contents<speed, name, unknown>>;
```

The callback needs an overload for every message. Each one reads the header and its message from the same object, so a message must not reuse an ID of its frame. Two messages may share one.

```cpp
struct on_message
{
  void operator()(const polyglot::frame_data<message_frame, speed>& data) const { set_speed(*data.get<message_id::speed>()); }
  void operator()(const polyglot::frame_data<message_frame, name>& data) const { set_name(*data.get<message_id::name>()); }
  void operator()(const polyglot::frame_data<message_frame, unknown>& data) const { log_unknown(*data.get<message_id::command>()); }
};

polyglot::decoder message_decoder{message_frame{}, on_message{}};
```

Do not use this `frame_data` after the next `process()` call, which may replace the message that it refers to.

| Policy                     | When it matches                                                                             |
| :------------------------- | :------------------------------------------------------------------------------------------ |
| `match::equals<Id, Value>` | The `value` or `enumeration` field with this ID has this value. It must precede `contents`. |
| `match::all<Equals...>`    | Every listed `match::equals` matches.                                                       |
| `match::always`            | Always. Put it last, to receive messages that are not listed.                               |

The first `content` that matches is parsed. If none does, `process()` returns `decoder::unknown_content`.

In `length` and `checksum`, `contents` counts as one position, whichever message it carries. `size::implicit` works in a message as it does directly in the frame.

To write a message, name it in the call. The encoder sets the fields that its match policy requires, here the command, so `fill` gives only the others:

```cpp
polyglot::encoder speed_encoder{message_frame{}, [](auto& data) { return data.fill(set<message_id::speed>(100)); }};

std::array<std::uint8_t, 64> output;
auto written = speed_encoder.process<speed>(output); // 02 01 64 00
```

One encoder can also write several messages. Its callback then has an overload for each of them, which takes a `polyglot::frame_builder<message_frame, Message>&`. A message without fields to give still needs the call `fill()`.

If the command had a size with quotes, `set<message_id::command, double_quote>()` without a value would name them next to the other fields. Under `size::quoted`, this is required.

In a text protocol, the start of a line is often the key. An `enumeration` under `size::matched` ends right after its case, so the keys can have different lengths:

```cpp
enum class line_key { ok, quality, other };
enum class line_id { key, text };

using key = polyglot::field<line_id::key, polyglot::enumeration<line_key, size::matched, polyglot::case_str<line_key::ok, "OK">, polyglot::case_str<line_key::quality, "+CSQ: ">, polyglot::case_str<line_key::other, "">>>;
using text = polyglot::field<line_id::text, polyglot::bytes<size::implicit>>;

using ok = polyglot::content<match::equals<line_id::key, line_key::ok>>;
using quality = polyglot::content<match::equals<line_id::key, line_key::quality>, text>;
using other = polyglot::content<match::equals<line_id::key, line_key::other>, text>;

using line_frame = polyglot::frame<key, polyglot::contents<ok, quality, other>, polyglot::stop<'\r', '\n'>>;
```

| Line             | Message   | Text   |
| :--------------- | :-------- | :----- |
| `OK\r\n`         | `ok`      | none   |
| `+CSQ: 21,0\r\n` | `quality` | `21,0` |
| `RING\r\n`       | `other`   | `RING` |

The empty case matches when no other one can. Without it, a line with an unlisted key is an error. A line that only starts with a listed key, such as `OKAY`, selects that key and is then an error too. If one key starts another, such as `+CREG` and `+CREGX`, the shorter one is complete only after the next byte arrives, so include the byte that follows a key in its case, as in `+CSQ: `.

The decoder does not track requests. If a message is a response, the callback decides which request it answers.

## Reference

The headers describe every type and function that an application uses, so an editor shows the description next to the name. With Doxygen installed, the same text is available as pages. Run this in the folder of polyglot itself:

```text
cmake -S . -B build
cmake --build build --target polyglot_docs
```

Then open `build/docs/html/index.html`.

## Exact behavior

The [specifications](openspec/specs/) define every rule, including edge cases, errors, and schema restrictions.
