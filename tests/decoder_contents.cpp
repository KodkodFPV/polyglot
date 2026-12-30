#include <catch2/catch_test_macros.hpp>

#include <polyglot/decoder.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_text.hpp>

#include "ascii.hpp"
#include "checksum.hpp"

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <array>
#include <string_view>
#include <span>
#include <expected>
#include <string>
#include <vector>

namespace
{
  namespace match = polyglot::match;
  namespace size = polyglot::size;
  namespace split = polyglot::split;

  using polyglot::content;
  using polyglot::contents;
  using polyglot::field;
  using polyglot::frame_data;

  using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
  using u16 = polyglot::codec::bin::integer_le<std::uint16_t>;
  using number = polyglot::value<std::uint8_t, size::fixed<1>, u8>;
  using rest = polyglot::bytes<size::implicit>;

  enum class header { command, message_class, id, name };

  using command = field<header::command, number>;

  template<typename... Callbacks>
  struct overloaded : Callbacks...
  {
    using Callbacks::operator()...;
  };

  template<std::size_t N>
  using input_type = std::array<std::uint8_t, N>;

  // Adds the offset to the byte on the wire.
  template<std::uint8_t Offset>
  struct shifted
  {
    using value_type = std::uint8_t;

    static constexpr bool accepts_size(std::size_t size) noexcept { return size == 1; }

    std::expected<std::uint8_t, polyglot::err::id> decode(std::span<const std::uint8_t> bytes) const noexcept
    {
      return static_cast<std::uint8_t>(bytes[0] + Offset);
    }

    std::expected<std::size_t, polyglot::err::id> encode(std::uint8_t value, std::span<std::uint8_t> bytes) const noexcept
    {
      bytes[0] = static_cast<std::uint8_t>(value - Offset);
      return 1;
    }
  };

  constexpr auto failed(polyglot::err::id error)
  {
    return std::unexpected(error);
  }
}

TEST_CASE("decoder selects a message by a header field")
{
  using pair = content<match::equals<header::command, 1>, field<1, number>, field<2, number>>;
  using word = content<match::equals<header::command, 2>, field<1, polyglot::value<std::uint16_t, size::fixed<2>, u16>>>;
  using frame = polyglot::frame<command, contents<pair, word>>;

  std::size_t pairs = 0;
  std::size_t words = 0;
  polyglot::decoder decoder{frame{}, overloaded{
    [&](const frame_data<frame, pair>& data)
    {
      ++pairs;
      CHECK(data.get<header::command>() == 1);
      CHECK(data.get<1>() == 5);
      CHECK(data.get<2>() == 6);
    },
    [&](const frame_data<frame, word>& data)
    {
      ++words;
      CHECK(data.get<header::command>() == 2);
      CHECK(data.get<1>() == 1541);
    }}};

  CHECK(decoder.process(input_type<3>{1, 5, 6}) == 3);
  CHECK((pairs == 1 && words == 0));
  CHECK(decoder.process(input_type<3>{2, 5, 6}) == 3);
  CHECK((pairs == 1 && words == 1));

  // The key alone decides, before any byte of the message or a later field.
  CHECK(decoder.process(input_type<1>{9}) == failed(polyglot::err::id::content_unknown));
  CHECK((pairs == 1 && words == 1));
}

TEST_CASE("decoder selects the first message whose conditions hold")
{
  using class_type = field<header::message_class, number>;
  using id = field<header::id, number>;
  using exact_type = content<match::all<match::equals<header::message_class, 1>, match::equals<header::id, 7>>, field<1, number>>;
  using general_type = content<match::equals<header::message_class, 1>, field<1, number>>;

  SECTION("a specific message precedes a general one")
  {
    using frame = polyglot::frame<class_type, id, contents<exact_type, general_type>>;
    std::size_t exact = 0;
    std::size_t general = 0;
    polyglot::decoder decoder{frame{}, overloaded{[&](const frame_data<frame, exact_type>&) { ++exact; }, [&](const frame_data<frame, general_type>&) { ++general; }}};

    CHECK(decoder.process(input_type<3>{1, 7, 0}) == 3);
    CHECK((exact == 1 && general == 0));
    CHECK(decoder.process(input_type<3>{1, 3, 0}) == 3);
    CHECK((exact == 1 && general == 1));
  }
  SECTION("every condition must hold")
  {
    using frame = polyglot::frame<class_type, id, contents<exact_type>>;
    std::size_t calls = 0;
    polyglot::decoder decoder{frame{}, [&](const frame_data<frame, exact_type>&) { ++calls; }};

    CHECK(decoder.process(input_type<3>{1, 7, 0}) == 3);
    CHECK(decoder.process(input_type<3>{1, 3, 0}) == failed(polyglot::err::id::content_unknown));
    CHECK(decoder.process(input_type<3>{2, 7, 0}) == failed(polyglot::err::id::content_unknown));
    CHECK(calls == 1);
  }
}

TEST_CASE("decoder does not try another message after an invalid one")
{
  using letter = content<match::equals<header::command, 1>, field<1, polyglot::enumeration<int, size::fixed<1>, polyglot::case_byte<1, 'A'>>>>;
  using any = content<match::always, field<1, polyglot::bytes<size::fixed<1>>>>;
  using frame = polyglot::frame<command, contents<letter, any>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const auto&) { ++calls; }};

  CHECK(decoder.process(input_type<2>{1, 'X'}) == failed(polyglot::err::id::field_invalid_enum));
  CHECK(calls == 0);
  CHECK(decoder.process(input_type<2>{1, 'A'}) == 2);
  CHECK(decoder.process(input_type<2>{2, 'X'}) == 2);
  CHECK(calls == 2);
}

TEST_CASE("decoder selects a message by a text key")
{
  enum class reply_type { signal, network };

  using name = field<header::name, polyglot::enumeration<reply_type, size::terminated<':'>, polyglot::case_str<reply_type::signal, "+CSQ">, polyglot::case_str<reply_type::network, "+CREG">>>;
  using signal = content<match::equals<header::name, reply_type::signal>, field<1, rest>>;
  using network = content<match::equals<header::name, reply_type::network>, field<1, rest>>;
  using any = content<match::always, field<1, rest>>;
  using frame = polyglot::frame<name, contents<signal, network, any>, polyglot::stop<'\r'>>;

  std::size_t networks = 0;
  polyglot::decoder decoder{frame{}, overloaded{
    [](const frame_data<frame, signal>&) { FAIL("the key names another message"); },
    [&](const frame_data<frame, network>& data)
    {
      ++networks;
      CHECK(data.get<header::name>() == reply_type::network);
      CHECK(ascii_text(*data.get<1>()).compare("0,1") == 0);
    },
    [](const frame_data<frame, any>&) { FAIL("an invalid header must not reach the selection"); }}};

  CHECK(decoder.process(ascii_bytes("+CREG:0,1\r")) == 10);
  CHECK(networks == 1);
  CHECK(decoder.process(ascii_bytes("+CSCA:0,1\r")) == failed(polyglot::err::id::field_invalid_enum));
}

TEST_CASE("decoder selects a message by a key of its own length")
{
  enum class reply_type { unknown, ok, signal };

  using key = field<header::name, polyglot::enumeration<reply_type, size::matched, polyglot::case_str<reply_type::ok, "OK">, polyglot::case_str<reply_type::signal, "+CSQ: ">, polyglot::case_str<reply_type::unknown, "">>>;
  using text_type = field<1, rest>;
  using ok = content<match::equals<header::name, reply_type::ok>>;
  using signal = content<match::equals<header::name, reply_type::signal>, text_type>;
  using unknown_type = content<match::equals<header::name, reply_type::unknown>, text_type>;
  using frame = polyglot::frame<key, contents<ok, signal, unknown_type>, polyglot::stop<'\r', '\n'>>;

  std::vector<reply_type> replies;
  std::string text;
  polyglot::decoder decoder{frame{}, overloaded{
    [&](const frame_data<frame, ok>&)
    {
      replies.push_back(reply_type::ok);
      text.clear();
    },
    [&](const frame_data<frame, signal>& data)
    {
      replies.push_back(reply_type::signal);
      text = ascii_text(*data.get<1>());
    },
    [&](const frame_data<frame, unknown_type>& data)
    {
      replies.push_back(reply_type::unknown);
      text = ascii_text(*data.get<1>());
    }}};

  SECTION("every split of each reply")
  {
    struct example_type
    {
      std::string_view input;
      reply_type       reply;
      std::string_view text;
    };

    for (const auto& example : {example_type{"OK\r\n", reply_type::ok, ""}, example_type{"+CSQ: 21,0\r\n", reply_type::signal, "21,0"}, example_type{"RING\r\n", reply_type::unknown, "RING"}, example_type{"+CREG: 1\r\n", reply_type::unknown, "+CREG: 1"}})
    {
      CAPTURE(std::string{example.input});
      replies.clear();

      for (std::size_t size = 0; size < example.input.size(); ++size)
        CHECK(decoder.process(ascii_bytes(example.input.substr(0, size))) == failed(polyglot::err::id::frame_not_ready));
      CHECK(replies.empty());

      CHECK(decoder.process(ascii_bytes(example.input)) == example.input.size());
      CHECK(replies == std::vector{example.reply});
      CHECK(text.compare(example.text) == 0);
    }
  }
  SECTION("two replies in one input")
  {
    const auto input = ascii_bytes("+CSQ: 21,0\r\nOK\r\n");
    const auto first = decoder.process(input);
    REQUIRE(first == 12);
    CHECK(text.compare("21,0") == 0);
    CHECK(decoder.process(input.subspan(*first)) == 4);
    CHECK(replies == std::vector{reply_type::signal, reply_type::ok});
  }
  SECTION("a key that only starts like a listed one")
  {
    CHECK(decoder.process(ascii_bytes("OKAY\r\n")) == failed(polyglot::err::id::field_invalid_stop));
    CHECK(replies.empty());
  }
}

TEST_CASE("decoder delivers an unknown message as raw bytes")
{
  using known_type = content<match::equals<header::command, 1>, field<1, number>>;
  using unknown_type = content<match::always, field<2, rest>>;
  using frame = polyglot::frame<polyglot::length<2, 2, 1, u8>, command, contents<known_type, unknown_type>>;

  std::size_t known = 0;
  std::size_t unknown = 0;
  polyglot::decoder decoder{frame{}, overloaded{
    [&](const frame_data<frame, known_type>& data)
    {
      ++known;
      CHECK(data.get<1>() == 8);
    },
    [&](const frame_data<frame, unknown_type>& data)
    {
      ++unknown;
      CHECK(data.get<header::command>() == 9);
      REQUIRE(data.get<2>().has_value());
      CHECK(std::ranges::equal(*data.get<2>(), input_type<3>{0x41, 0x42, 0x43}));
    }}};

  const input_type<8> input{3, 9, 0x41, 0x42, 0x43, 1, 1, 8};
  const auto first = decoder.process(input);
  REQUIRE(first == 5);
  CHECK((known == 0 && unknown == 1));
  CHECK(decoder.process(std::span{input}.subspan(*first)) == 3);
  CHECK((known == 1 && unknown == 1));
}

TEST_CASE("decoder reports every partial message as not ready")
{
  using pair = content<match::equals<header::command, 1>, field<1, number>, field<2, rest>>;
  using any = content<match::always, field<1, rest>>;
  using frame = polyglot::frame<polyglot::length<2, 2, 1, u8>, command, contents<pair, any>, polyglot::stop<3>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, overloaded{
    [&](const frame_data<frame, pair>& data)
    {
      ++calls;
      CHECK(data.get<1>() == 5);
      CHECK(std::ranges::equal(*data.get<2>(), input_type<2>{6, 7}));
    },
    [](const frame_data<frame, any>&) { FAIL("the key names another message"); }}};

  const input_type<6> input{3, 1, 5, 6, 7, 3};
  for (std::size_t size = 0; size < input.size(); ++size)
    for (int repeat = 0; repeat < 2; ++repeat)
      CHECK(decoder.process(std::span{input}.first(size)) == failed(polyglot::err::id::frame_not_ready));

  CHECK(calls == 0);
  CHECK(decoder.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("decoder applies the same framing ranges to messages of different sizes")
{
  using one = content<match::equals<header::command, 1>, field<1, number>>;
  using three = content<match::equals<header::command, 2>, field<1, number>, field<2, number>, field<3, number>>;
  using frame = polyglot::frame<polyglot::length<2, 2, 1, u8>, command, contents<one, three>, polyglot::checksum<std::uint8_t, 1, 0, 2, u8, checksum8>>;

  std::size_t ones = 0;
  std::size_t threes = 0;
  polyglot::decoder decoder{frame{}, overloaded{
    [&](const frame_data<frame, one>& data) { ++ones; CHECK(data.get<1>() == 5); },
    [&](const frame_data<frame, three>& data) { ++threes; CHECK((data.get<1>() == 5 && data.get<2>() == 6 && data.get<3>() == 7)); }}};

  CHECK(decoder.process(input_type<4>{1, 1, 5, 7}) == 4);
  CHECK(decoder.process(input_type<6>{3, 2, 5, 6, 7, 23}) == 6);
  CHECK((ones == 1 && threes == 1));

  CHECK(decoder.process(input_type<6>{3, 2, 5, 6, 7, 22}) == failed(polyglot::err::id::checksum_invalid));

  // An unlisted key is reported before the checksum arrives, and also when the checksum is wrong.
  CHECK(decoder.process(input_type<2>{1, 9}) == failed(polyglot::err::id::content_unknown));
  CHECK(decoder.process(input_type<4>{1, 9, 5, 0}) == failed(polyglot::err::id::content_unknown));
  CHECK((ones == 1 && threes == 1));
}

TEST_CASE("decoder delivers a message without fields")
{
  using empty = content<match::equals<header::command, 1>>;

  std::size_t calls = 0;
  SECTION("before a stop")
  {
    using frame = polyglot::frame<command, contents<empty>, polyglot::stop<3>>;
    polyglot::decoder decoder{frame{}, [&](const frame_data<frame, empty>& data) { ++calls; CHECK(data.get<header::command>() == 1); }};
    CHECK(decoder.process(input_type<2>{1, 3}) == 2);
  }
  SECTION("inside a length")
  {
    using frame = polyglot::frame<polyglot::length<2, 2, 1, u8>, command, contents<empty>>;
    polyglot::decoder decoder{frame{}, [&](const frame_data<frame, empty>&) { ++calls; }};
    CHECK(decoder.process(input_type<3>{1, 1, 0}) == failed(polyglot::err::id::field_invalid_length));
    CHECK(calls == 0);
    CHECK(decoder.process(input_type<2>{0, 1}) == 2);
  }
  CHECK(calls == 1);
}

TEST_CASE("decoder continues with the frame after a message")
{
  using message = content<match::equals<header::command, 1>, field<1, polyglot::bytes<size::fixed<2>>>>;
  using frame = polyglot::frame<polyglot::start<2>, command, contents<message>, polyglot::stop<3>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const frame_data<frame, message>& data)
  {
    ++calls;
    CHECK(std::ranges::equal(*data.get<1>(), input_type<2>{0x41, 0x42}));
  }};

  CHECK(decoder.process(input_type<5>{2, 1, 0x41, 0x42, 3}) == 5);
  CHECK(calls == 1);
  CHECK(decoder.process(input_type<5>{2, 1, 0x41, 0x42, 4}) == failed(polyglot::err::id::field_invalid_stop));
  CHECK(calls == 1);
}

TEST_CASE("decoder clears a message before parsing it again")
{
  using row = polyglot::tuple<size::terminated<'\n'>, split::delimited<','>, field<1, rest>, field<2, rest>>;
  using message = content<match::always, field<1, row>>;
  using frame = polyglot::frame<contents<message>>;

  std::vector<bool> present;
  polyglot::decoder decoder{frame{}, [&](const frame_data<frame, message>& data) { present.push_back(data.get<1>().get<2>().has_value()); }};

  CHECK(decoder.process(ascii_bytes("a,b\n")) == 4);
  CHECK(decoder.process(ascii_bytes("a,\n")) == 3);
  CHECK(present == std::vector{true, false});
}

TEST_CASE("decoder lets each message find its own end")
{
  using prefixed = content<match::equals<header::command, 1>, field<1, polyglot::bytes<size::dynamic<1, u8>>>>;
  using open = content<match::equals<header::command, 2>, field<1, rest>>;
  using frame = polyglot::frame<command, contents<prefixed, open>, polyglot::stop<0x03>>;

  std::vector<std::uint8_t> bytes;
  polyglot::decoder decoder{frame{}, [&](const auto& data) { bytes.assign(data.template get<1>()->begin(), data.template get<1>()->end()); }};

  // The prefix ends the first message, so its stop byte is data; the second message ends at the stop.
  CHECK(decoder.process(input_type<5>{1, 2, 0x03, 0x41, 0x03}) == 5);
  CHECK(bytes == std::vector<std::uint8_t>{0x03, 0x41});
  CHECK(decoder.process(input_type<4>{2, 0x41, 0x42, 0x03}) == 4);
  CHECK(bytes == std::vector<std::uint8_t>{0x41, 0x42});
}

TEST_CASE("decoder reserves the fields after an open-ended message field")
{
  using message = content<match::always, field<1, rest>, field<2, number>>;

  std::size_t calls = 0;
  auto check = [&](const auto& data)
  {
    ++calls;
    CHECK(std::ranges::equal(*data.template get<1>(), input_type<2>{0x41, 0x42}));
    CHECK(data.template get<2>() == 0x55);
  };

  SECTION("inside a length")
  {
    using frame = polyglot::frame<polyglot::length<1, 1, 1, u8>, contents<message>>;
    polyglot::decoder decoder{frame{}, check};
    CHECK(decoder.process(input_type<4>{3, 0x41, 0x42, 0x55}) == 4);
  }
  SECTION("together with a frame field before the stop")
  {
    using frame = polyglot::frame<contents<message>, field<3, number>, polyglot::stop<0x03>>;
    polyglot::decoder decoder{frame{}, [&](const frame_data<frame, message>& data) { check(data); CHECK(data.get<3>() == 9); }};
    CHECK(decoder.process(input_type<5>{0x41, 0x42, 0x55, 9, 0x03}) == 5);
  }
  CHECK(calls == 1);
}

TEST_CASE("decoder requires a message to fill its length")
{
  using message = content<match::always, field<1, polyglot::bytes<size::fixed<2>>>>;
  using frame = polyglot::frame<polyglot::length<1, 1, 1, u8>, contents<message>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const auto&) { ++calls; }};

  CHECK(decoder.process(input_type<3>{3, 1, 2}) == failed(polyglot::err::id::field_invalid_length));
  CHECK(decoder.process(input_type<1>{1}) == failed(polyglot::err::id::field_invalid_length));
  CHECK(calls == 0);
  CHECK(decoder.process(input_type<3>{2, 1, 2}) == 3);
  CHECK(calls == 1);
}

TEST_CASE("decoder reads an open-ended header field before a message")
{
  using message = content<match::equals<header::command, 1>, field<1, number>>;
  using frame = polyglot::frame<polyglot::length<1, 1, 1, u8>, field<header::name, rest>, command, contents<message>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const frame_data<frame, message>& data)
  {
    ++calls;
    CHECK(std::ranges::equal(*data.get<header::name>(), input_type<2>{0x41, 0x42}));
    CHECK(data.get<1>() == 9);
  }};

  CHECK(decoder.process(input_type<5>{2, 0x41, 0x42, 1, 9}) == 5);
  CHECK(calls == 1);
}

TEST_CASE("decoder reads a text of the frame and of its message through one scope")
{
  using text = polyglot::value<std::string_view, size::fixed<2>, polyglot::codec::ascii::text>;
  using message = content<match::equals<header::command, 1>, field<1, text>, field<2, number>>;
  using frame = polyglot::frame<command, field<header::name, text>, contents<message>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const frame_data<frame, message>& data)
  {
    ++calls;

    std::array<char, 2> buffer{};
    CHECK(data.get<header::name>(buffer).value().compare("ab") == 0);
    CHECK(data.get<1>(buffer).value().compare("cd") == 0);
    CHECK(data.get<2>() == 7);
  }};
  CHECK(decoder.process(ascii_bytes("\x01" "abcd\x07")) == 6);
  CHECK(calls == 1);
}

TEST_CASE("decoder reserves the fields behind a message inside the length")
{
  // The length covers the message and the two bytes behind it.
  using message = content<match::equals<header::command, 1>, field<1, rest>>;
  using known = content<match::equals<header::command, 2>, field<1, number>>;
  using frame = polyglot::frame<command, polyglot::length<2, 3, 1, u8>, contents<message, known>, field<2, polyglot::bytes<size::fixed<2>>>>;

  std::vector<std::size_t> sizes;
  polyglot::decoder decoder{frame{}, overloaded{
    [&](const frame_data<frame, message>& data) { sizes.push_back(data.get<1>()->size()); },
    [&](const frame_data<frame, known>& data) { sizes.push_back(*data.get<1>()); }}};

  CHECK(decoder.process(input_type<7>{1, 5, 7, 8, 9, 0, 0}) == 7);
  CHECK(decoder.process(input_type<4>{1, 2, 0, 0}) == 4);
  CHECK(decoder.process(input_type<5>{2, 3, 7, 0, 0}) == 5);
  CHECK(sizes == std::vector<std::size_t>{3, 0, 7});

  // Without room for them, the frame is invalid before any byte of the message has arrived.
  CHECK(decoder.process(input_type<2>{1, 1}) == failed(polyglot::err::id::field_invalid_length));
  CHECK(decoder.process(input_type<2>{2, 1}) == failed(polyglot::err::id::field_invalid_length));

  // A message that needs more bytes than the length leaves is invalid as well, and so is one that needs fewer.
  CHECK(decoder.process(input_type<4>{2, 2, 7, 0}) == failed(polyglot::err::id::field_invalid_length));
  CHECK(decoder.process(input_type<6>{2, 4, 7, 0, 0, 0}) == failed(polyglot::err::id::field_invalid_length));
  CHECK(sizes.size() == 3);
}

TEST_CASE("decoder limits the fields of a message by the length")
{
  // The first field leaves no room for the last one, which the open-ended field reserves.
  using message = content<match::equals<header::command, 1>, field<1, number>, field<2, rest>, field<3, number>>;
  using frame = polyglot::frame<command, polyglot::length<2, 2, 1, u8>, contents<message>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const frame_data<frame, message>& data)
  {
    ++calls;
    CHECK(data.get<2>()->empty());
    CHECK(data.get<3>() == 9);
  }};

  CHECK(decoder.process(input_type<3>{1, 1, 7}) == failed(polyglot::err::id::field_invalid_length));
  CHECK(calls == 0);
  CHECK(decoder.process(input_type<4>{1, 2, 7, 9}) == 4);
  CHECK(calls == 1);

  // The field behind the message has no known size, but the length still limits the message.
  using wide = content<match::equals<header::command, 1>, field<1, polyglot::bytes<size::fixed<2>>>>;
  using open_frame = polyglot::frame<command, polyglot::length<2, 3, 1, u8>, contents<wide>, field<2, polyglot::bytes<size::dynamic<1, u8>>>>;

  polyglot::decoder limited{open_frame{}, [&](const frame_data<open_frame, wide>& data)
  {
    ++calls;
    CHECK(data.get<2>()->size() == 1);
  }};

  CHECK(limited.process(input_type<2>{1, 1}) == failed(polyglot::err::id::field_invalid_length));
  CHECK(limited.process(input_type<6>{1, 4, 7, 8, 1, 5}) == 6);
  CHECK(calls == 2);
}

TEST_CASE("decoder decodes with the settings in the type of a codec")
{
  using items = polyglot::list<polyglot::value<std::uint8_t, size::fixed<1>, shifted<20>>, 0, 4, size::implicit, split::implicit>;
  using message = content<match::always, field<1, items>>;
  using frame = polyglot::frame<field<header::command, polyglot::value<std::uint8_t, size::fixed<1>, shifted<10>>>, contents<message>, polyglot::stop<'!'>>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const frame_data<frame, message>& data)
  {
    ++calls;
    CHECK(data.get<header::command>() == 11);
    REQUIRE(data.get<1>().size() == 2);
    CHECK(data.get<1>()[0] == 21);
    CHECK(data.get<1>()[1] == 22);
  }};

  CHECK(decoder.process(input_type<4>{1, 1, 2, '!'}) == 4);
  CHECK(calls == 1);
}
