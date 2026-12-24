#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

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

  using polyglot::Content;
  using polyglot::Contents;
  using polyglot::Field;
  using polyglot::FrameData;

  using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;
  using U16 = polyglot::codec::bin::IntegerLE<std::uint16_t>;
  using Number = polyglot::Value<std::uint8_t, size::Fixed<1>, U8>;
  using Rest = polyglot::Bytes<size::ToRegionEnd>;

  enum class Header { Command, Class, ID, Name };

  using Command = Field<Header::Command, Number>;

  template<typename... Callbacks>
  struct Overloaded : Callbacks...
  {
    using Callbacks::operator()...;
  };

  template<std::size_t N>
  using Input = std::array<std::uint8_t, N>;

  constexpr auto failed(polyglot::err::ID error)
  {
    return std::unexpected(error);
  }
}

TEST_CASE("parser selects a message by a header field")
{
  using Pair = Content<match::Equals<Header::Command, 1>, Field<1, Number>, Field<2, Number>>;
  using Word = Content<match::Equals<Header::Command, 2>, Field<1, polyglot::Value<std::uint16_t, size::Fixed<2>, U16>>>;
  using Frame = polyglot::Frame<Command, Contents<Pair, Word>>;

  std::size_t pairs = 0;
  std::size_t words = 0;
  polyglot::Parser parser{Frame{{}, {}}, Overloaded{
    [&](const FrameData<Frame, Pair>& data)
    {
      ++pairs;
      CHECK(data.get<Header::Command>() == 1);
      CHECK(data.get<1>() == 5);
      CHECK(data.get<2>() == 6);
    },
    [&](const FrameData<Frame, Word>& data)
    {
      ++words;
      CHECK(data.get<Header::Command>() == 2);
      CHECK(data.get<1>() == 1541);
    }}};

  CHECK(parser.process(Input<3>{1, 5, 6}) == 3);
  CHECK((pairs == 1 && words == 0));
  CHECK(parser.process(Input<3>{2, 5, 6}) == 3);
  CHECK((pairs == 1 && words == 1));

  // The key alone decides, before any byte of the message or a later field.
  CHECK(parser.process(Input<1>{9}) == failed(polyglot::err::ID::ContentUnknown));
  CHECK((pairs == 1 && words == 1));
}

TEST_CASE("parser selects the first message whose conditions hold")
{
  using Class = Field<Header::Class, Number>;
  using ID = Field<Header::ID, Number>;
  using Exact = Content<match::All<match::Equals<Header::Class, 1>, match::Equals<Header::ID, 7>>, Field<1, Number>>;
  using General = Content<match::Equals<Header::Class, 1>, Field<1, Number>>;

  SECTION("a specific message precedes a general one")
  {
    using Frame = polyglot::Frame<Class, ID, Contents<Exact, General>>;
    std::size_t exact = 0;
    std::size_t general = 0;
    polyglot::Parser parser{Frame{{}, {}, {}}, Overloaded{[&](const FrameData<Frame, Exact>&) { ++exact; }, [&](const FrameData<Frame, General>&) { ++general; }}};

    CHECK(parser.process(Input<3>{1, 7, 0}) == 3);
    CHECK((exact == 1 && general == 0));
    CHECK(parser.process(Input<3>{1, 3, 0}) == 3);
    CHECK((exact == 1 && general == 1));
  }
  SECTION("every condition must hold")
  {
    using Frame = polyglot::Frame<Class, ID, Contents<Exact>>;
    std::size_t calls = 0;
    polyglot::Parser parser{Frame{{}, {}, {}}, [&](const FrameData<Frame, Exact>&) { ++calls; }};

    CHECK(parser.process(Input<3>{1, 7, 0}) == 3);
    CHECK(parser.process(Input<3>{1, 3, 0}) == failed(polyglot::err::ID::ContentUnknown));
    CHECK(parser.process(Input<3>{2, 7, 0}) == failed(polyglot::err::ID::ContentUnknown));
    CHECK(calls == 1);
  }
}

TEST_CASE("parser does not try another message after an invalid one")
{
  using Letter = Content<match::Equals<Header::Command, 1>, Field<1, polyglot::Enum<int, size::Fixed<1>, polyglot::CaseByte<1, 'A'>>>>;
  using Any = Content<match::Always, Field<1, polyglot::Bytes<size::Fixed<1>>>>;
  using Frame = polyglot::Frame<Command, Contents<Letter, Any>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const auto&) { ++calls; }};

  CHECK(parser.process(Input<2>{1, 'X'}) == failed(polyglot::err::ID::FieldInvalidEnum));
  CHECK(calls == 0);
  CHECK(parser.process(Input<2>{1, 'A'}) == 2);
  CHECK(parser.process(Input<2>{2, 'X'}) == 2);
  CHECK(calls == 2);
}

TEST_CASE("parser selects a message by a text key")
{
  enum class Reply { Signal, Network };

  using Name = Field<Header::Name, polyglot::Enum<Reply, size::Terminated<':'>, polyglot::CaseStr<Reply::Signal, "+CSQ">, polyglot::CaseStr<Reply::Network, "+CREG">>>;
  using Signal = Content<match::Equals<Header::Name, Reply::Signal>, Field<1, Rest>>;
  using Network = Content<match::Equals<Header::Name, Reply::Network>, Field<1, Rest>>;
  using Any = Content<match::Always, Field<1, Rest>>;
  using Frame = polyglot::Frame<Name, Contents<Signal, Network, Any>, polyglot::Stop<'\r'>>;

  std::size_t networks = 0;
  polyglot::Parser parser{Frame{{}, {}, {}}, Overloaded{
    [](const FrameData<Frame, Signal>&) { FAIL("the key names another message"); },
    [&](const FrameData<Frame, Network>& data)
    {
      ++networks;
      CHECK(data.get<Header::Name>() == Reply::Network);
      CHECK(ascii_text(*data.get<1>()).compare("0,1") == 0);
    },
    [](const FrameData<Frame, Any>&) { FAIL("an invalid header must not reach the selection"); }}};

  CHECK(parser.process(ascii_bytes("+CREG:0,1\r")) == 10);
  CHECK(networks == 1);
  CHECK(parser.process(ascii_bytes("+CSCA:0,1\r")) == failed(polyglot::err::ID::FieldInvalidEnum));
}

TEST_CASE("parser selects a message by a key of its own length")
{
  enum class Reply { Unknown, Ok, Signal };

  using Key = Field<Header::Name, polyglot::Enum<Reply, size::Matched, polyglot::CaseStr<Reply::Ok, "OK">, polyglot::CaseStr<Reply::Signal, "+CSQ: ">, polyglot::CaseStr<Reply::Unknown, "">>>;
  using Text = Field<1, Rest>;
  using Ok = Content<match::Equals<Header::Name, Reply::Ok>>;
  using Signal = Content<match::Equals<Header::Name, Reply::Signal>, Text>;
  using Unknown = Content<match::Equals<Header::Name, Reply::Unknown>, Text>;
  using Frame = polyglot::Frame<Key, Contents<Ok, Signal, Unknown>, polyglot::Stop<'\r', '\n'>>;

  std::vector<Reply> replies;
  std::string text;
  polyglot::Parser parser{Frame{{}, {}, {}}, Overloaded{
    [&](const FrameData<Frame, Ok>&)
    {
      replies.push_back(Reply::Ok);
      text.clear();
    },
    [&](const FrameData<Frame, Signal>& data)
    {
      replies.push_back(Reply::Signal);
      text = ascii_text(*data.get<1>());
    },
    [&](const FrameData<Frame, Unknown>& data)
    {
      replies.push_back(Reply::Unknown);
      text = ascii_text(*data.get<1>());
    }}};

  SECTION("every split of each reply")
  {
    struct Example
    {
      std::string_view input;
      Reply            reply;
      std::string_view text;
    };

    for (const auto& example : {Example{"OK\r\n", Reply::Ok, ""}, Example{"+CSQ: 21,0\r\n", Reply::Signal, "21,0"}, Example{"RING\r\n", Reply::Unknown, "RING"}, Example{"+CREG: 1\r\n", Reply::Unknown, "+CREG: 1"}})
    {
      CAPTURE(std::string{example.input});
      replies.clear();

      for (std::size_t size = 0; size < example.input.size(); ++size)
        CHECK(parser.process(ascii_bytes(example.input.substr(0, size))) == failed(polyglot::err::ID::FrameNotReady));
      CHECK(replies.empty());

      CHECK(parser.process(ascii_bytes(example.input)) == example.input.size());
      CHECK(replies == std::vector{example.reply});
      CHECK(text.compare(example.text) == 0);
    }
  }
  SECTION("two replies in one input")
  {
    const auto input = ascii_bytes("+CSQ: 21,0\r\nOK\r\n");
    const auto first = parser.process(input);
    REQUIRE(first == 12);
    CHECK(text.compare("21,0") == 0);
    CHECK(parser.process(input.subspan(*first)) == 4);
    CHECK(replies == std::vector{Reply::Signal, Reply::Ok});
  }
  SECTION("a key that only starts like a listed one")
  {
    CHECK(parser.process(ascii_bytes("OKAY\r\n")) == failed(polyglot::err::ID::FieldInvalidStop));
    CHECK(replies.empty());
  }
}

TEST_CASE("parser delivers an unknown message as raw bytes")
{
  using Known = Content<match::Equals<Header::Command, 1>, Field<1, Number>>;
  using Unknown = Content<match::Always, Field<2, Rest>>;
  using Frame = polyglot::Frame<polyglot::Length<2, 2, 1, U8>, Command, Contents<Known, Unknown>>;

  std::size_t known = 0;
  std::size_t unknown = 0;
  polyglot::Parser parser{Frame{{}, {}, {}}, Overloaded{
    [&](const FrameData<Frame, Known>& data)
    {
      ++known;
      CHECK(data.get<1>() == 8);
    },
    [&](const FrameData<Frame, Unknown>& data)
    {
      ++unknown;
      CHECK(data.get<Header::Command>() == 9);
      REQUIRE(data.get<2>().has_value());
      CHECK(std::ranges::equal(*data.get<2>(), Input<3>{0x41, 0x42, 0x43}));
    }}};

  const Input<8> input{3, 9, 0x41, 0x42, 0x43, 1, 1, 8};
  const auto first = parser.process(input);
  REQUIRE(first == 5);
  CHECK((known == 0 && unknown == 1));
  CHECK(parser.process(std::span{input}.subspan(*first)) == 3);
  CHECK((known == 1 && unknown == 1));
}

TEST_CASE("parser reports every partial message as not ready")
{
  using Pair = Content<match::Equals<Header::Command, 1>, Field<1, Number>, Field<2, Rest>>;
  using Any = Content<match::Always, Field<1, Rest>>;
  using Frame = polyglot::Frame<polyglot::Length<2, 2, 1, U8>, Command, Contents<Pair, Any>, polyglot::Stop<3>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}}, Overloaded{
    [&](const FrameData<Frame, Pair>& data)
    {
      ++calls;
      CHECK(data.get<1>() == 5);
      CHECK(std::ranges::equal(*data.get<2>(), Input<2>{6, 7}));
    },
    [](const FrameData<Frame, Any>&) { FAIL("the key names another message"); }}};

  const Input<6> input{3, 1, 5, 6, 7, 3};
  for (std::size_t size = 0; size < input.size(); ++size)
    for (int repeat = 0; repeat < 2; ++repeat)
      CHECK(parser.process(std::span{input}.first(size)) == failed(polyglot::err::ID::FrameNotReady));

  CHECK(calls == 0);
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("parser applies the same framing ranges to messages of different sizes")
{
  using One = Content<match::Equals<Header::Command, 1>, Field<1, Number>>;
  using Three = Content<match::Equals<Header::Command, 2>, Field<1, Number>, Field<2, Number>, Field<3, Number>>;
  using Frame = polyglot::Frame<polyglot::Length<2, 2, 1, U8>, Command, Contents<One, Three>, polyglot::Checksum<std::uint8_t, 1, 0, 2, U8, checksum8>>;

  std::size_t ones = 0;
  std::size_t threes = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}}, Overloaded{
    [&](const FrameData<Frame, One>& data) { ++ones; CHECK(data.get<1>() == 5); },
    [&](const FrameData<Frame, Three>& data) { ++threes; CHECK((data.get<1>() == 5 && data.get<2>() == 6 && data.get<3>() == 7)); }}};

  CHECK(parser.process(Input<4>{1, 1, 5, 7}) == 4);
  CHECK(parser.process(Input<6>{3, 2, 5, 6, 7, 23}) == 6);
  CHECK((ones == 1 && threes == 1));

  CHECK(parser.process(Input<6>{3, 2, 5, 6, 7, 22}) == failed(polyglot::err::ID::ChecksumInvalid));

  // An unlisted key is reported before the checksum arrives, and also when the checksum is wrong.
  CHECK(parser.process(Input<2>{1, 9}) == failed(polyglot::err::ID::ContentUnknown));
  CHECK(parser.process(Input<4>{1, 9, 5, 0}) == failed(polyglot::err::ID::ContentUnknown));
  CHECK((ones == 1 && threes == 1));
}

TEST_CASE("parser delivers a message without fields")
{
  using Empty = Content<match::Equals<Header::Command, 1>>;

  std::size_t calls = 0;
  SECTION("before a stop")
  {
    using Frame = polyglot::Frame<Command, Contents<Empty>, polyglot::Stop<3>>;
    polyglot::Parser parser{Frame{{}, {}, {}}, [&](const FrameData<Frame, Empty>& data) { ++calls; CHECK(data.get<Header::Command>() == 1); }};
    CHECK(parser.process(Input<2>{1, 3}) == 2);
  }
  SECTION("inside a length")
  {
    using Frame = polyglot::Frame<polyglot::Length<2, 2, 1, U8>, Command, Contents<Empty>>;
    polyglot::Parser parser{Frame{{}, {}, {}}, [&](const FrameData<Frame, Empty>&) { ++calls; }};
    CHECK(parser.process(Input<3>{1, 1, 0}) == failed(polyglot::err::ID::FieldInvalidLength));
    CHECK(calls == 0);
    CHECK(parser.process(Input<2>{0, 1}) == 2);
  }
  CHECK(calls == 1);
}

TEST_CASE("parser continues with the frame after a message")
{
  using Message = Content<match::Equals<Header::Command, 1>, Field<1, polyglot::Bytes<size::Fixed<2>>>>;
  using Frame = polyglot::Frame<polyglot::Start<2>, Command, Contents<Message>, polyglot::Stop<3>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}}, [&](const FrameData<Frame, Message>& data)
  {
    ++calls;
    CHECK(std::ranges::equal(*data.get<1>(), Input<2>{0x41, 0x42}));
  }};

  CHECK(parser.process(Input<5>{2, 1, 0x41, 0x42, 3}) == 5);
  CHECK(calls == 1);
  CHECK(parser.process(Input<5>{2, 1, 0x41, 0x42, 4}) == failed(polyglot::err::ID::FieldInvalidStop));
  CHECK(calls == 1);
}

TEST_CASE("parser clears a message before parsing it again")
{
  using Row = polyglot::Tuple<size::Terminated<'\n'>, split::Delimited<','>, Field<1, Rest>, Field<2, Rest>>;
  using Message = Content<match::Always, Field<1, Row>>;
  using Frame = polyglot::Frame<Contents<Message>>;

  std::vector<bool> present;
  polyglot::Parser parser{Frame{{}}, [&](const FrameData<Frame, Message>& data) { present.push_back(data.get<1>().get<2>().has_value()); }};

  CHECK(parser.process(ascii_bytes("a,b\n")) == 4);
  CHECK(parser.process(ascii_bytes("a,\n")) == 3);
  CHECK(present == std::vector{true, false});
}

TEST_CASE("parser lets each message find its own end")
{
  using Prefixed = Content<match::Equals<Header::Command, 1>, Field<1, polyglot::Bytes<size::Dynamic<1, U8>>>>;
  using Open = Content<match::Equals<Header::Command, 2>, Field<1, Rest>>;
  using Frame = polyglot::Frame<Command, Contents<Prefixed, Open>, polyglot::Stop<0x03>>;

  std::vector<std::uint8_t> bytes;
  polyglot::Parser parser{Frame{{}, {}, {}}, [&](const auto& data) { bytes.assign(data.template get<1>()->begin(), data.template get<1>()->end()); }};

  // The prefix ends the first message, so its stop byte is data; the second message ends at the stop.
  CHECK(parser.process(Input<5>{1, 2, 0x03, 0x41, 0x03}) == 5);
  CHECK(bytes == std::vector<std::uint8_t>{0x03, 0x41});
  CHECK(parser.process(Input<4>{2, 0x41, 0x42, 0x03}) == 4);
  CHECK(bytes == std::vector<std::uint8_t>{0x41, 0x42});
}

TEST_CASE("parser reserves the fields after an open-ended message field")
{
  using Message = Content<match::Always, Field<1, Rest>, Field<2, Number>>;

  std::size_t calls = 0;
  auto check = [&](const auto& data)
  {
    ++calls;
    CHECK(std::ranges::equal(*data.template get<1>(), Input<2>{0x41, 0x42}));
    CHECK(data.template get<2>() == 0x55);
  };

  SECTION("inside a length")
  {
    using Frame = polyglot::Frame<polyglot::Length<1, 1, 1, U8>, Contents<Message>>;
    polyglot::Parser parser{Frame{{}, {}}, check};
    CHECK(parser.process(Input<4>{3, 0x41, 0x42, 0x55}) == 4);
  }
  SECTION("together with a frame field before the stop")
  {
    using Frame = polyglot::Frame<Contents<Message>, Field<3, Number>, polyglot::Stop<0x03>>;
    polyglot::Parser parser{Frame{{}, {}, {}}, [&](const FrameData<Frame, Message>& data) { check(data); CHECK(data.get<3>() == 9); }};
    CHECK(parser.process(Input<5>{0x41, 0x42, 0x55, 9, 0x03}) == 5);
  }
  CHECK(calls == 1);
}

TEST_CASE("parser requires a message to fill its length")
{
  using Message = Content<match::Always, Field<1, polyglot::Bytes<size::Fixed<2>>>>;
  using Frame = polyglot::Frame<polyglot::Length<1, 1, 1, U8>, Contents<Message>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}}, [&](const auto&) { ++calls; }};

  CHECK(parser.process(Input<3>{3, 1, 2}) == failed(polyglot::err::ID::FieldInvalidLength));
  CHECK(parser.process(Input<1>{1}) == failed(polyglot::err::ID::FieldInvalidLength));
  CHECK(calls == 0);
  CHECK(parser.process(Input<3>{2, 1, 2}) == 3);
  CHECK(calls == 1);
}

TEST_CASE("parser reads an open-ended header field before a message")
{
  using Message = Content<match::Equals<Header::Command, 1>, Field<1, Number>>;
  using Frame = polyglot::Frame<polyglot::Length<1, 1, 1, U8>, Field<Header::Name, Rest>, Command, Contents<Message>>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}, {}}, [&](const FrameData<Frame, Message>& data)
  {
    ++calls;
    CHECK(std::ranges::equal(*data.get<Header::Name>(), Input<2>{0x41, 0x42}));
    CHECK(data.get<1>() == 9);
  }};

  CHECK(parser.process(Input<5>{2, 0x41, 0x42, 1, 9}) == 5);
  CHECK(calls == 1);
}
