#include <catch2/catch_test_macros.hpp>

#include <polyglot/decoder.hpp>
#include <polyglot/encoder.hpp>
#include <polyglot/codec/binary_float_be.hpp>
#include <polyglot/codec/binary_integer_be.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_hexadecimal.hpp>
#include <polyglot/codec/ascii_text.hpp>

#include "checksum.hpp"

#include <cstdint>
#include <cstddef>
#include <random>
#include <type_traits>
#include <algorithm>
#include <array>
#include <string_view>
#include <span>
#include <optional>
#include <expected>
#include <string>
#include <vector>

namespace size = polyglot::size;
namespace split = polyglot::split;
namespace match = polyglot::match;
using polyglot::field;
using polyglot::set;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;

namespace
{
  using double_quote = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'\\'>>;
  using brackets = size::quote<size::sequence<'['>, size::sequence<']'>, size::sequence<'%', '%'>>;

  template<typename Policy>
  using text = polyglot::value<std::string_view, Policy, polyglot::codec::ascii::text>;

  template<typename Policy>
  using decimal = polyglot::value<std::int16_t, Policy, polyglot::codec::ascii::decimal<std::int16_t>>;

  using byte = polyglot::value<std::uint8_t, size::fixed<1>, u8>;

  // Letters fit every text. The other characters are markers, escapes, separators, and terminators, so they need quotes.
  constexpr std::string_view letters = "abcxyz";
  constexpr std::string_view special = "ab\"\\[]%,;|\n\r";

  // The same values in every run
  class generator
  {
  public:
    template<typename T = int>
    T number(int first, int last)
    {
      return static_cast<T>(first + static_cast<int>(m_engine() % static_cast<unsigned>(last - first + 1)));
    }

    bool flip()
    {
      return number(0, 1) == 1;
    }

    std::string characters(std::string_view alphabet, int smallest, int largest)
    {
      std::string result(number<std::size_t>(smallest, largest), ' ');
      std::ranges::generate(result, [&] { return alphabet[number<std::size_t>(0, static_cast<int>(alphabet.size()) - 1)]; });

      return result;
    }

    std::vector<std::uint8_t> bytes(int smallest, int largest)
    {
      std::vector<std::uint8_t> result(number<std::size_t>(smallest, largest));
      std::ranges::generate(result, [&] { return number<std::uint8_t>(0, 255); });

      return result;
    }

    template<typename Create>
    auto list(int smallest, int largest, Create create)
    {
      std::vector<decltype(create())> result(number<std::size_t>(smallest, largest));
      std::ranges::generate(result, create);

      return result;
    }

  private:
    std::mt19937 m_engine{1};
  };

  bool equals(const std::expected<std::string_view, polyglot::err::id>& actual, std::string_view expected)
  {
    return actual && *actual == expected;
  }

  bool equals(const std::optional<std::span<const std::uint8_t>>& actual, const std::vector<std::uint8_t>& expected)
  {
    return actual && std::ranges::equal(*actual, expected);
  }

  // Writes random frames, parses each of them, and compares the values. Prepare makes new values, Fill gives them, and Compare tests the parsed ones.
  template<typename Frame, typename Message = void, typename Prepare, typename Fill, typename Compare>
  void check_round_trip(Prepare prepare, Fill fill, Compare compare)
  {
    constexpr int runs = 1000;

    bool is_equal = false;
    polyglot::encoder encoder{Frame{}, fill};
    polyglot::decoder decoder{Frame{}, [&]<typename Data>(const Data& data)
    {
      if constexpr (std::is_same_v<Data, polyglot::frame_data<Frame, Message>>)
        is_equal = compare(data);
    }};

    generator random;
    std::array<std::uint8_t, 2048> output{};
    std::array<std::uint8_t, 2048> other{};

    int same = 0;
    int exact = 0;
    int rejected = 0;
    for (int run = 0; run < runs; ++run)
    {
      prepare(random);

      const auto frame = encoder.template process<Message>(output);
      REQUIRE(frame);

      is_equal = false;
      same += decoder.process(*frame) == frame->size() && is_equal;

      // The room decides only between the same frame and an error.
      const auto again = encoder.template process<Message>(std::span{other}.first(frame->size()));
      exact += again && std::ranges::equal(*again, *frame);

      const auto shorter = encoder.template process<Message>(std::span{other}.first(random.template number<std::size_t>(0, static_cast<int>(frame->size()) - 1)));
      rejected += shorter == std::unexpected(polyglot::err::id::codec_value_out_of_range);
    }

    CHECK(same == runs);
    CHECK(exact == runs);
    CHECK(rejected == runs);
  }
}

TEST_CASE("decoder reads back a written binary frame")
{
  struct record
  {
    std::uint8_t channel;
    std::int16_t signal;
  };

  using record_type = polyglot::tuple<size::fixed<3>, split::implicit, field<1, byte>, field<2, polyglot::value<std::int16_t, size::fixed<2>, polyglot::codec::bin::integer_le<std::int16_t>>>>;
  using records = polyglot::list<record_type, 0, 6, size::dynamic<1, u8>, split::implicit>;
  using payload = polyglot::bytes<size::dynamic<2, polyglot::codec::bin::integer_be<std::uint16_t>>>;
  using level = polyglot::value<float, size::fixed<4>, polyglot::codec::bin::float_be<float>>;
  using state = polyglot::enumeration<int, size::fixed<3>, polyglot::case_str<1, "ON">, polyglot::case_str<2, "OFF">>;
  using length = polyglot::length<2, 7, 2, polyglot::codec::bin::integer_be<std::uint16_t>>;
  using checksum = polyglot::checksum<std::uint8_t, 1, 1, 6, u8, checksum8>;
  using frame = polyglot::frame<polyglot::start<0xAA, 0x55>, length, field<1, records>, field<2, payload>, field<3, text<size::fixed<6>>>, field<4, level>, field<5, state>, checksum, polyglot::stop<3>, polyglot::delimiter<0x55, 0xAA>>;

  std::vector<record> given_records;
  std::vector<std::uint8_t> bytes;
  std::string name;
  float ratio = 0;
  int mode = 0;

  check_round_trip<frame>([&](generator& random)
  {
    given_records = random.list(0, 6, [&] { return record{random.number<std::uint8_t>(0, 255), random.number<std::int16_t>(-32768, 32767)}; });
    bytes = random.bytes(0, 300);
    name = random.characters(letters, 0, 6);
    ratio = static_cast<float>(random.number(-1000, 1000)) / 8.0F;
    mode = random.number(1, 2);
  }, [&](auto& data)
  {
    return data.fill(set<5>(mode), set<4>(ratio), set<3>(name), set<2>(bytes), set<1>([&](auto& list)
    {
      for (const auto& [channel, signal] : given_records)
        list.append(set<2>(signal), set<1>(channel));
    }));
  }, [&](const polyglot::frame_data<frame>& data)
  {
    std::array<char, 6> buffer;
    const auto list = data.get<1>();
    bool same = list.size() == given_records.size() && equals(data.get<2>(), bytes) && equals(data.get<3>(buffer), name) && data.get<4>() == ratio && data.get<5>() == mode;
    for (std::size_t i = 0; same && i < list.size(); ++i)
      same = list[i].get<1>() == given_records[i].channel && list[i].get<2>() == given_records[i].signal;

    return same;
  });
}

TEST_CASE("decoder reads back a written line of text")
{
  using cells = polyglot::list<decimal<size::implicit>, 0, 5, size::quoted<brackets>, split::delimited<'|'>>;
  using names = polyglot::list<text<size::quoted<double_quote, brackets>>, 0, 4, size::implicit, split::delimited<';'>>;
  using state = polyglot::enumeration<int, size::implicit, polyglot::case_str<1, "ON">, polyglot::case_str<2, "OFF">>;
  using row = polyglot::tuple<size::terminated<'*'>, split::delimited<','>, field<1, text<size::quoted<double_quote>>>, field<2, text<size::quotable<double_quote, brackets>>>, field<3, text<size::quotable<double_quote, brackets>>>, field<4, decimal<size::implicit>>, field<5, cells>, field<6, state>, field<7, names>>;
  using checksum = polyglot::checksum<std::uint8_t, 2, 1, 1, polyglot::codec::ascii::hexadecimal<std::uint8_t, polyglot::codec::ascii::hex::prefix::none, polyglot::codec::ascii::hex::letter_case::upper, 2>, checksum8>;
  using frame = polyglot::frame<polyglot::start<'$'>, field<0, row>, checksum, polyglot::delimiter<'\r', '\n'>>;

  std::string first;
  std::string second;
  std::string third;
  std::optional<int> code;
  std::vector<int> numbers;
  int mode = 0;
  std::vector<std::string> given_names;

  check_round_trip<frame>([&](generator& random)
  {
    first = random.characters(special, 0, 10);
    second = random.characters(special, 0, 10);
    third = random.characters(letters, 1, 10);
    code = random.flip() ? std::optional{random.number(-32768, 32767)} : std::nullopt;
    numbers = random.list(0, 5, [&] { return random.number(-32768, 32767); });
    mode = random.number(1, 2);
    given_names = random.list(0, 4, [&] { return random.characters(special, 0, 6); });
  }, [&](auto& data)
  {
    auto append_names = [&](polyglot::list_builder<names>& list)
    {
      for (std::size_t i = 0; i < given_names.size(); ++i)
        if (i % 2 == 0)
          list.append<double_quote>(given_names[i]);
        else
          list.append<brackets>(given_names[i]);
    };

    return data.fill(set<0>(set<7>(append_names), set<6>(mode), set<5, brackets>(numbers), set<4>(code), set<3>(third), set<2, brackets>(second), set<1, double_quote>(first)));
  }, [&](const polyglot::frame_data<frame>& data)
  {
    std::array<char, 10> buffer;
    const auto line = data.get<0>();
    bool same = equals(line.get<1>(buffer), first) && equals(line.get<2>(buffer), second) && equals(line.get<3>(buffer), third);
    same = same && line.get<4>().has_value() == code.has_value() && (!code || *line.get<4>() == *code) && line.get<6>() == mode;
    same = same && line.get<5>().size() == numbers.size() && line.get<7>().size() == given_names.size();
    for (std::size_t i = 0; same && i < numbers.size(); ++i)
      same = line.get<5>()[i] == numbers[i];
    for (std::size_t i = 0; same && i < given_names.size(); ++i)
      same = equals(line.get<7>().get(i, buffer), given_names[i]);

    return same;
  });
}

TEST_CASE("decoder reads back written texts in an enclosed container")
{
  using separated = polyglot::list<text<size::implicit>, 0, 4, size::quoted<double_quote>, split::delimited<','>>;
  using prefixed = polyglot::list<text<size::dynamic<1, u8>>, 0, 4, size::quoted<double_quote>, split::implicit>;
  using padded = polyglot::tuple<size::quoted<brackets>, split::implicit, field<1, text<size::fixed<12>>>, field<2, byte>>;
  using frame = polyglot::frame<field<1, separated>, field<2, prefixed>, field<3, padded>, polyglot::stop<'\n'>>;

  // The separator of the first list is no part of these texts.
  constexpr std::string_view alphabet = "ab\"\\[]%\n";

  std::vector<std::string> first;
  std::vector<std::string> second;
  std::string third;
  int number = 0;

  check_round_trip<frame>([&](generator& random)
  {
    first = random.list(0, 4, [&] { return random.characters(alphabet, 1, 8); });
    second = random.list(0, 4, [&] { return random.characters(alphabet, 0, 8); });
    third = random.characters(alphabet, 0, 4);
    number = random.number(0, 9);
  }, [&](auto& data)
  {
    return data.fill(set<1, double_quote>(first), set<2, double_quote>(second), set<3, brackets>(set<1>(third), set<2>(number)));
  }, [&](const polyglot::frame_data<frame>& data)
  {
    std::array<char, 12> buffer;
    bool same = data.get<1>().size() == first.size() && data.get<2>().size() == second.size() && equals(data.get<3>().get<1>(buffer), third) && data.get<3>().get<2>() == number;
    for (std::size_t i = 0; same && i < first.size(); ++i)
      same = equals(data.get<1>().get(i, buffer), first[i]);
    for (std::size_t i = 0; same && i < second.size(); ++i)
      same = equals(data.get<2>().get(i, buffer), second[i]);

    return same;
  });
}

TEST_CASE("decoder reads back written elements of a known width")
{
  using number = polyglot::value<std::uint32_t, size::fixed<3>, polyglot::codec::bin::integer_be<std::uint32_t>>;
  using sole = polyglot::list<number, 1, 1, size::fixed<3>, split::implicit>;
  using parts = polyglot::tuple<size::fixed<12>, split::implicit, field<1, text<size::fixed<3>>>, field<2, number>, field<3, sole>, field<4, polyglot::bytes<size::fixed<3>>>>;
  using decimals = polyglot::list<decimal<size::fixed<6>>, 0, 6, size::dynamic<1, u8>, split::implicit>;
  using middle = polyglot::tuple<size::fixed<6>, split::implicit, field<1, byte>, field<2, text<size::fixed<4>>>, field<3, byte>>;
  using frame = polyglot::frame<field<1, parts>, field<2, decimals>, field<3, middle>>;

  std::string name;
  std::uint32_t first = 0;
  std::uint32_t second = 0;
  std::vector<std::uint8_t> bytes;
  std::vector<int> numbers;
  std::string word;

  check_round_trip<frame>([&](generator& random)
  {
    name = random.characters(letters, 0, 3);
    first = random.number<std::uint32_t>(0, 0xFFFFFF);
    second = random.number<std::uint32_t>(0, 0xFFFFFF);
    bytes = random.bytes(3, 3);
    numbers = random.list(0, 6, [&] { return random.number(-32768, 32767); });
    word = random.characters(letters, 0, 4);
  }, [&](auto& data)
  {
    auto append_second = [&](auto& list) { list.append(second); };
    return data.fill(set<1>(set<1>(name), set<2>(first), set<3>(append_second), set<4>(bytes)), set<2>(numbers), set<3>(set<1>(1), set<2>(word), set<3>(2)));
  }, [&](const polyglot::frame_data<frame>& data)
  {
    std::array<char, 4> buffer;
    const auto values = data.get<1>();
    bool same = equals(values.get<1>(buffer), name) && values.get<2>() == first && values.get<3>().size() == 1 && values.get<3>()[0] == second && equals(values.get<4>(), bytes);
    same = same && data.get<2>().size() == numbers.size() && data.get<3>().get<1>() == 1 && equals(data.get<3>().get<2>(buffer), word) && data.get<3>().get<3>() == 2;
    for (std::size_t i = 0; same && i < numbers.size(); ++i)
      same = data.get<2>()[i] == numbers[i];

    return same;
  });
}

TEST_CASE("decoder reads back written containers that end themselves")
{
  using option = polyglot::tuple<size::implicit, split::implicit, field<1, byte>, field<2, polyglot::bytes<size::dynamic<1, u8>>>>;
  using options = polyglot::list<option, 0, 5, size::dynamic<1, u8>, split::implicit>;
  using triple = polyglot::list<decimal<size::terminated<','>>, 3, 3, size::implicit, split::implicit>;
  using frame = polyglot::frame<field<1, options>, field<2, option>, field<3, triple>, field<4, byte>>;

  std::vector<std::vector<std::uint8_t>> data_of_options;
  std::vector<std::uint8_t> single;
  std::array<int, 3> numbers{};

  check_round_trip<frame>([&](generator& random)
  {
    data_of_options = random.list(0, 5, [&] { return random.bytes(0, 9); });
    single = random.bytes(0, 9);
    std::ranges::generate(numbers, [&] { return random.number(-32768, 32767); });
  }, [&](auto& data)
  {
    auto append_options = [&](polyglot::list_builder<options>& list)
    {
      for (std::size_t i = 0; i < data_of_options.size(); ++i)
        list.append(set<1>(i), set<2>(data_of_options[i]));
    };

    return data.fill(set<1>(append_options), set<2>(set<1>(7), set<2>(single)), set<3>(numbers), set<4>(8));
  }, [&](const polyglot::frame_data<frame>& data)
  {
    bool same = data.get<1>().size() == data_of_options.size() && data.get<2>().get<1>() == 7 && equals(data.get<2>().get<2>(), single) && data.get<3>().size() == 3 && data.get<4>() == 8;
    for (std::size_t i = 0; same && i < data_of_options.size(); ++i)
      same = data.get<1>()[i].get<1>() == i && equals(data.get<1>()[i].get<2>(), data_of_options[i]);
    for (std::size_t i = 0; same && i < numbers.size(); ++i)
      same = data.get<3>()[i] == numbers[i];

    return same;
  });
}

TEST_CASE("decoder reads back written lists in a list")
{
  using row = polyglot::list<decimal<size::implicit>, 1, 4, size::terminated<';'>, split::delimited<',', ' '>>;
  using rows = polyglot::list<row, 0, 3, size::terminated<'\n'>, split::implicit>;
  using frame = polyglot::frame<field<1, rows>, polyglot::delimiter<'\r'>>;

  std::vector<std::vector<int>> given;

  check_round_trip<frame>([&](generator& random)
  {
    given = random.list(0, 3, [&] { return random.list(1, 4, [&] { return random.number(-32768, 32767); }); });
  }, [&](auto& data) { return data.fill(set<1>(given)); }, [&](const polyglot::frame_data<frame>& data)
  {
    const auto list = data.get<1>();
    bool same = list.size() == given.size();
    for (std::size_t i = 0; same && i < given.size(); ++i)
    {
      same = list[i].size() == given[i].size();
      for (std::size_t j = 0; same && j < given[i].size(); ++j)
        same = list[i][j] == given[i][j];
    }

    return same;
  });
}

TEST_CASE("decoder reads back written messages")
{
  using speed = polyglot::content<match::all<match::equals<1, 1>, match::equals<2, 7>>, field<4, decimal<size::implicit>>>;
  using name = polyglot::content<match::equals<1, 2>, field<4, text<size::implicit>>, field<5, byte>>;
  using raw = polyglot::content<match::always, field<4, polyglot::bytes<size::implicit>>>;
  using checksum = polyglot::checksum<std::uint8_t, 1, 0, 4, u8, checksum8>;
  using frame = polyglot::frame<polyglot::length<4, 4, 1, u8>, field<1, byte>, field<2, byte>, field<3, byte>, polyglot::contents<speed, name, raw>, checksum>;

  int group = 0;
  int sequence = 0;
  int value = 0;
  std::string word;
  std::vector<std::uint8_t> bytes;

  auto prepare = [&](generator& random)
  {
    group = random.number(3, 255);
    sequence = random.number(0, 255);
    value = random.number(-32768, 32767);
    word = random.characters(letters, 0, 12);
    bytes = random.bytes(0, 100);
  };

  check_round_trip<frame, speed>(prepare, [&](auto& data) { return data.fill(set<3>(sequence), set<4>(value)); }, [&](const polyglot::frame_data<frame, speed>& data)
  {
    return data.get<1>() == 1 && data.get<2>() == 7 && data.get<3>() == sequence && data.get<4>() == value;
  });

  check_round_trip<frame, name>(prepare, [&](auto& data) { return data.fill(set<2>(group), set<3>(sequence), set<4>(word), set<5>(9)); }, [&](const polyglot::frame_data<frame, name>& data)
  {
    std::array<char, 12> buffer;
    return data.get<1>() == 2 && data.get<2>() == group && data.get<3>() == sequence && equals(data.get<4>(buffer), word) && data.get<5>() == 9;
  });

  check_round_trip<frame, raw>(prepare, [&](auto& data) { return data.fill(set<1>(group), set<2>(group), set<3>(sequence), set<4>(bytes)); }, [&](const polyglot::frame_data<frame, raw>& data)
  {
    return data.get<1>() == group && data.get<2>() == group && data.get<3>() == sequence && equals(data.get<4>(), bytes);
  });
}

TEST_CASE("decoder reads back written lines with a matched key")
{
  enum class line_key { ok, quality };

  using key = field<1, polyglot::enumeration<line_key, size::matched, polyglot::case_str<line_key::ok, "OK">, polyglot::case_str<line_key::quality, "+CSQ: ">>>;
  using ok = polyglot::content<match::equals<1, line_key::ok>>;
  using quality = polyglot::content<match::equals<1, line_key::quality>, field<2, polyglot::tuple<size::implicit, split::delimited<','>, field<1, decimal<size::implicit>>, field<2, decimal<size::implicit>>>>>;
  using frame = polyglot::frame<key, polyglot::contents<ok, quality>, polyglot::stop<'\r'>, polyglot::delimiter<'\n'>>;

  int first = 0;
  int second = 0;
  auto prepare = [&](generator& random)
  {
    first = random.number(-32768, 32767);
    second = random.number(-32768, 32767);
  };

  check_round_trip<frame, ok>(prepare, [](auto& data) { return data.fill(); }, [](const polyglot::frame_data<frame, ok>& data) { return data.get<1>() == line_key::ok; });
  check_round_trip<frame, quality>(prepare, [&](auto& data) { return data.fill(set<2>(set<2>(second), set<1>(first))); }, [&](const polyglot::frame_data<frame, quality>& data)
  {
    return data.get<1>() == line_key::quality && data.get<2>().get<1>() == first && data.get<2>().get<2>() == second;
  });
}
