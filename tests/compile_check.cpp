#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/decoder.hpp>
#include <polyglot/encoder.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/binary_integer_be.hpp>
#include <polyglot/codec/binary_float_le.hpp>
#include <polyglot/codec/binary_float_be.hpp>
#include <polyglot/codec/ascii_decimal.hpp>
#include <polyglot/codec/ascii_hexadecimal.hpp>
#include <polyglot/codec/ascii_binary.hpp>
#include <polyglot/codec/ascii_float.hpp>
#include <polyglot/codec/ascii_text.hpp>
#include <polyglot/version.hpp>
#include <polyglot/frame_data.hpp>
#include <polyglot/schema/check/structure.hpp>
#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/policy/match.hpp>
#include <polyglot/schema/policy/split.hpp>

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <charconv>
#include <array>
#include <string_view>
#include <span>
#include <optional>
#include <expected>

namespace size = polyglot::size;
using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;

namespace local_schema_contract
{
  namespace split = polyglot::split;
  using byte = polyglot::bytes<size::fixed<1>>;
  using empty_allowed = polyglot::list<byte, 0, 1, size::fixed<1>, split::implicit>;

  static_assert(empty_allowed::max_num == 1);

  using short_type = size::quote<size::sequence<0xAA>, size::sequence<0xAA>>;
  using long_type = size::quote<size::sequence<0xAA, 0x00>, size::sequence<0xAA, 0x00>>;
  using other = size::quote<size::sequence<0xAB, 0x00>, size::sequence<0xAB, 0x00>, size::sequence<0x7D, 0x7E>>;
  using same_escape = size::quote<size::sequence<0x22>, size::sequence<0x22>, size::sequence<0x22>>;

  // An opening marker may start with the doubled escape, because no escape is read there.
  using escaped_open = size::quote<size::sequence<'#', '#'>, size::sequence<'!'>, size::sequence<'#'>>;
  static_assert(sizeof(size::quoted<escaped_open>) > 0);

  // A closing marker is only rejected when the whole doubled escape starts it.
  using escape_prefix = size::quote<size::sequence<'#', '"'>, size::sequence<'#', '"'>, size::sequence<'#'>>;
  static_assert(sizeof(size::quoted<escape_prefix>) > 0);

  static_assert(sizeof(size::quoted<short_type, long_type, other>) > 0 && sizeof(size::quotable<same_escape>) > 0);
}

// An application with its own functions for a conversion and a test, which its types find first.
namespace application
{
  enum class mode { off, on };

  template<typename To>
  To convert(mode value);

  bool is_omitted(mode value) = delete;

  using mode_field = polyglot::field<1, polyglot::enumeration<mode, size::fixed<1>, polyglot::case_byte<mode::off, 'F'>, polyglot::case_byte<mode::on, 'N'>>>;

  void write_mode(std::span<std::uint8_t> output)
  {
    polyglot::encoder encoder{polyglot::frame<mode_field>{}, [](auto& data) { return data.fill(polyglot::set<1>(mode::on)); }};
    static_cast<void>(encoder.process(output));
  }

  using mode_row = polyglot::tuple<size::terminated<'\n'>, polyglot::split::delimited<','>, polyglot::optional<mode_field>>;

  void write_optional_mode(std::span<std::uint8_t> output)
  {
    polyglot::encoder encoder{polyglot::frame<polyglot::field<1, mode_row>>{}, [](auto& data) { return data.fill(polyglot::set<1>(polyglot::set<1>(mode::on))); }};
    static_cast<void>(encoder.process(output));
  }
}

namespace composition_examples
{
  namespace split = polyglot::split;
  using i16 = polyglot::codec::bin::integer_le<std::int16_t>;

  enum class root_id { records };
  enum class record_id { channel, signal };

  using channel = polyglot::field<record_id::channel, polyglot::value<std::uint8_t, size::fixed<1>, u8>>;
  using signal = polyglot::field<record_id::signal, polyglot::value<std::int16_t, size::fixed<2>, i16>>;
  using record = polyglot::tuple<size::implicit, split::implicit, channel, signal>;
  using records = polyglot::field<root_id::records, polyglot::list<record, 0, 8, size::dynamic<1, u8>, split::implicit>>;
  using packet = polyglot::frame<records>;

  using rest = polyglot::bytes<size::implicit>;
  using double_quote = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'\\'>>;
  using cell = polyglot::bytes<size::quotable<double_quote>>;
  using items = polyglot::list<rest, 0, 8, size::quotable<double_quote>, split::delimited<','>>;
  using row = polyglot::tuple<size::terminated<'\n'>, split::delimited<','>, polyglot::field<1, cell>, polyglot::field<2, items>, polyglot::field<3, cell>>;
  using message = polyglot::frame<polyglot::start<'@'>, polyglot::field<10, row>>;

  static_assert((polyglot::check::validate_structure(std::type_identity<packet>{}), true));
  static_assert((polyglot::check::validate_structure(std::type_identity<message>{}), true));

  using text = polyglot::codec::ascii::text;
  using name = polyglot::field<1, polyglot::value<std::string_view, size::quoted<double_quote>, text>>;
  using code = polyglot::field<2, polyglot::value<std::uint16_t, size::quotable<double_quote>, polyglot::codec::ascii::decimal<std::uint16_t>>>;
  using greeting = polyglot::frame<name, polyglot::stop<'\r', '\n'>>;
  using place = polyglot::frame<polyglot::field<10, polyglot::tuple<size::terminated<'\n'>, split::delimited<','>, name, code>>>;
  using numbers = polyglot::frame<polyglot::field<10, polyglot::list<rest, 0, 8, size::quoted<double_quote>, split::delimited<','>>>>;

  using key = polyglot::field<1, polyglot::value<std::string_view, size::implicit, text>>;
  using argument = polyglot::field<2, polyglot::value<std::string_view, size::quotable<double_quote>, text>>;
  using pair = polyglot::tuple<size::implicit, split::delimited<'='>, key, argument>;
  using pairs = polyglot::frame<polyglot::field<10, polyglot::list<pair, 0, 8, size::terminated<'\n'>, split::delimited<';'>>>>;

  static_assert((polyglot::check::validate_structure(std::type_identity<greeting>{}), true));
  static_assert((polyglot::check::validate_structure(std::type_identity<place>{}), true));
  static_assert((polyglot::check::validate_structure(std::type_identity<numbers>{}), true));
  static_assert((polyglot::check::validate_structure(std::type_identity<pairs>{}), true));

  static_assert(polyglot::traits::position_id<root_id::records, packet> == 0);
  static_assert(polyglot::traits::position_id<record_id::signal, record> == 1);

  using packet_data = polyglot::frame_data<packet>;

  // Target access: a local ID, then a runtime repetition index, then a local ID again.
  static_assert(std::is_same_v<decltype(std::declval<const packet_data&>().get<root_id::records>()[2].get<record_id::signal>()), const std::optional<std::int16_t>&>);
  static_assert(std::is_same_v<decltype(std::declval<const packet_data&>().get<root_id::records>().size()), std::size_t>);

  static_assert(std::is_same_v<polyglot::error, elib::error_code_ext>);

  // The error type of a text in a frame, in a tuple, and in a list, and of fill.
  using text_result = std::expected<std::string_view, elib::error<polyglot::err::data>>;
  using texts = polyglot::list<name::element_type, 0, 8, size::terminated<'\n'>, split::delimited<','>>;
  using texts_frame = polyglot::frame<polyglot::field<10, texts>>;

  static_assert(std::is_same_v<decltype(std::declval<const polyglot::frame_data<greeting>&>().get<1>(std::declval<std::span<char>>())), text_result>);
  static_assert(std::is_same_v<decltype(std::declval<const polyglot::frame_data<place>&>().get<10>().get<1>(std::declval<std::span<char>>())), text_result>);
  static_assert(std::is_same_v<decltype(std::declval<const polyglot::frame_data<texts_frame>&>().get<10>().get(0, std::declval<std::span<char>>())), text_result>);
  static_assert(std::is_same_v<decltype(std::declval<polyglot::frame_builder<greeting>&>().fill(polyglot::set<1>(std::string_view{}))), std::expected<std::span<const std::uint8_t>, polyglot::error>>);

  using polyglot::set;

  // Writes each of these frames. Together, the calls use every form of an argument.
  void write_examples(std::span<std::uint8_t> output)
  {
    auto write = [&]<typename Frame, typename Callback>(Frame frame, Callback callback)
    {
      polyglot::encoder encoder{frame, callback};
      static_assert(std::is_same_v<decltype(encoder.process(output)), std::expected<std::span<const std::uint8_t>, polyglot::error>>);
      static_cast<void>(encoder.process(output));
    };

    const std::array<std::uint8_t, 2> letters{'a', 'b'};

    write(packet{}, [](polyglot::frame_builder<packet>& data)
    {
      return data.fill(set<root_id::records>([](polyglot::list_builder<records::element_type>& list) { list.append(set<record_id::channel>(1), set<record_id::signal>(-50)); }));
    });
    write(message{}, [&](auto& data) { return data.fill(set<10>(set<1, double_quote>(letters), set<2, double_quote>(std::array{letters, letters}), set<3>(std::nullopt))); });
    write(greeting{}, [](auto& data) { return data.fill(set<1, double_quote>("hello")); });
    write(place{}, [](auto& data) { return data.fill(set<10>(set<2>(42), set<1, double_quote>("home"))); });
    write(numbers{}, [&](auto& data) { return data.fill(set<10, double_quote>(std::array{letters, letters})); });
    write(pairs{}, [](auto& data) { return data.fill(set<10>([](auto& list) { list.append(set<1>("key"), set<2, double_quote>("a;b")); })); });
  }
}

namespace empty_schema
{
  namespace split = polyglot::split;

  template<typename... T>
  inline constexpr bool all_empty = (std::is_empty_v<T> && ...);

  std::uint8_t calculate(std::span<const std::uint8_t>);

  using raw = polyglot::field<1, polyglot::bytes<size::dynamic<1, u8>>>;
  using number = polyglot::field<2, polyglot::value<std::uint8_t, size::fixed<1>, u8>>;
  using text = polyglot::field<3, polyglot::value<std::string_view, size::fixed<4>, polyglot::codec::ascii::text>>;
  using state = polyglot::field<4, polyglot::enumeration<int, size::fixed<1>, polyglot::case_byte<1, 'A'>>>;
  using pair = polyglot::field<5, polyglot::tuple<size::fixed<2>, split::implicit, number, state>>;
  using numbers = polyglot::field<6, polyglot::list<number::element_type, 0, 400, size::dynamic<1, u8>, split::implicit>>;
  using message = polyglot::content<polyglot::match::equals<2, 1>, raw>;
  using messages = polyglot::contents<message>;

  using start = polyglot::start<2>;
  using length = polyglot::length<2, 8, 1, u8>;
  using checksum = polyglot::checksum<std::uint8_t, 1, 0, 8, u8, calculate>;
  using stop = polyglot::stop<3>;
  using delimiter = polyglot::delimiter<'\n'>;

  static_assert(all_empty<raw, number, text, state, pair, numbers, message, messages>);
  static_assert(all_empty<start, length, checksum, stop, delimiter>);
  static_assert(all_empty<polyglot::frame<start, length, number, text, state, pair, numbers, messages, checksum, stop, delimiter>>);
}

namespace optional_fields
{
  namespace split = polyglot::split;

  template<auto Id>
  using number = polyglot::field<Id, polyglot::value<std::uint16_t, size::implicit, polyglot::codec::ascii::decimal<std::uint16_t>>>;

  template<typename... Fields>
  using row = polyglot::tuple<size::terminated<'\n'>, split::delimited<','>, Fields...>;

  using mixed = row<number<1>, polyglot::optional<number<2>>, polyglot::optional<number<3>>>;
  using open = row<polyglot::optional<number<1>>, polyglot::optional<number<2>>>;

  using mixed_frame = polyglot::frame<polyglot::field<1, mixed>>;
  using open_frame = polyglot::frame<polyglot::field<1, open>>;

  static_assert((polyglot::check::validate_structure(std::type_identity<mixed_frame>{}), true));
  static_assert((polyglot::check::validate_structure(std::type_identity<open_frame>{}), true));
  static_assert(empty_schema::all_empty<mixed, open, polyglot::optional<number<1>>>);

  static_assert(polyglot::traits::position_id<3, mixed> == 2 && polyglot::traits::position_id<4, mixed> == polyglot::traits::npos);
  static_assert(polyglot::traits::required_count<number<1>, polyglot::optional<number<2>>, polyglot::optional<number<3>>> == 1);

  template<auto Id, std::size_t N>
  using fixed = polyglot::field<Id, polyglot::bytes<size::fixed<N>>>;

  template<typename... Fields>
  using arrows = polyglot::tuple<size::implicit, split::delimited<'-', '>'>, Fields...>;

  template<typename Element, std::size_t Minimum, std::size_t Maximum>
  inline constexpr bool has_sizes = polyglot::check::content_size<Element>.minimum == Minimum && polyglot::check::content_size<Element>.maximum == Maximum;

  static_assert(has_sizes<arrows<polyglot::optional<fixed<1, 3>>>, 0, 3>);
  static_assert(has_sizes<arrows<polyglot::optional<fixed<1, 3>>, polyglot::optional<fixed<2, 4>>>, 0, 9>);
  static_assert(has_sizes<arrows<fixed<1, 3>>, 3, 3>);
  static_assert(has_sizes<arrows<fixed<1, 1>, polyglot::optional<fixed<2, 4>>, polyglot::optional<fixed<3, 4>>>, 1, 13>);
  static_assert(has_sizes<arrows<fixed<1, 3>, polyglot::optional<fixed<2, 4>>>, 2, 9>);
  static_assert(has_sizes<arrows<fixed<1, 3>, fixed<2, 4>, polyglot::optional<fixed<3, 1>>>, 2, 12>);
  static_assert(has_sizes<arrows<fixed<1, 3>, fixed<2, 4>, fixed<3, 1>>, 4, 12>);

  // The first field alone fills the tuple.
  using narrow = polyglot::tuple<size::fixed<1>, split::delimited<'-', '>'>, fixed<1, 1>, polyglot::optional<fixed<2, 4>>, polyglot::optional<fixed<3, 4>>>;
  static_assert((polyglot::check::validate_structure(std::type_identity<polyglot::frame<polyglot::field<1, narrow>>>{}), true));

  // The marker does not change how a field is read.
  using mixed_data = decltype(std::declval<const polyglot::frame_data<mixed_frame>&>().get<1>());
  static_assert(std::is_same_v<decltype(std::declval<const mixed_data&>().get<2>()), const std::optional<std::uint16_t>&>);

  void write_and_read(std::span<std::uint8_t> output)
  {
    using polyglot::set;

    polyglot::encoder encoder{mixed_frame{}, [](auto& data) { return data.fill(set<1>(set<1>(5), set<2>(std::optional{7}), set<3>(std::nullopt))); }};
    polyglot::decoder decoder{mixed_frame{}, [](const auto& data) { static_cast<void>(data.template get<1>().template get<2>()); }};
    static_cast<void>(encoder.process(output).and_then([&](std::span<const std::uint8_t> frame) { return decoder.process(frame); }));
  }
}

namespace storage_layout
{
  namespace split = polyglot::split;
  using polyglot::detail::storage;

  using number = polyglot::value<std::uint8_t, size::fixed<1>, u8>;
  using numbers = polyglot::list<number, 0, 4, size::implicit, split::implicit>;

  static_assert(std::is_same_v<decltype(storage<numbers>::elements), std::array<storage<number>, 4>>);

  template<auto Key>
  using message = polyglot::content<polyglot::match::equals<1, Key>, polyglot::field<2, polyglot::list<number, 0, 64, size::fixed<8>, split::implicit>>>;

  static_assert(sizeof(storage<polyglot::contents<message<1>, message<2>>>) < sizeof(storage<message<1>>) + sizeof(storage<message<2>>));
}

template<typename T>
concept has_id = requires { T::id; };

using split_policy = polyglot::split::implicit;

using number_element = polyglot::value<std::uint8_t, size::fixed<1>, u8>;
using number_field = polyglot::field<1, number_element>;
using number_list = polyglot::list<number_element, 0, 4, size::implicit, split_policy>;
using bytes_list = polyglot::list<polyglot::bytes<size::fixed<1>>, 0, 3, size::implicit, split_policy>;
using enum_element = polyglot::enumeration<int, size::fixed<1>, polyglot::case_byte<1, 'A'>>;
using enum_list = polyglot::list<enum_element, 0, 2, size::implicit, split_policy>;
using record = polyglot::tuple<size::implicit, split_policy, number_field, polyglot::field<2, enum_element>>;

static_assert(!has_id<number_element>);
static_assert(!has_id<polyglot::bytes<size::fixed<1>>>);
static_assert(!has_id<enum_element>);
static_assert(number_field::id == 1);
static_assert(!has_id<number_list> && !has_id<bytes_list> && !has_id<enum_list> && !has_id<record>);
static_assert(polyglot::field<2, number_list>::id == 2);
static_assert(number_list::max_num == 4 && bytes_list::max_num == 3 && enum_list::max_num == 2);
static_assert(std::is_same_v<number_list::split_policy_type, split_policy>);
static_assert(std::is_same_v<number_field::element_type, number_list::element_type>);
static_assert(polyglot::traits::is_list<number_list>);
static_assert(!polyglot::traits::is_field<number_element>);
static_assert(!polyglot::traits::is_value<number_list>);
static_assert(!polyglot::traits::is_field<number_list>);
static_assert(!polyglot::traits::is_list<number_field>);

static_assert(std::string_view{polyglot::version::str()} == POLYGLOT_PROJECT_VERSION);
static_assert(polyglot::version::major() == POLYGLOT_PROJECT_VERSION_MAJOR);
static_assert(polyglot::version::minor() == POLYGLOT_PROJECT_VERSION_MINOR);
static_assert(polyglot::version::patch() == POLYGLOT_PROJECT_VERSION_PATCH);
static_assert(polyglot::version::tweak() == POLYGLOT_PROJECT_VERSION_TWEAK);

template<typename Codec>
consteval bool codec_contract()
{
  using t = typename Codec::value_type;
  static_assert(std::is_same_v<decltype(Codec{}.decode(std::declval<std::span<const std::uint8_t>>())), std::expected<t, elib::error<polyglot::err::codec>>>);
  static_assert(std::is_same_v<decltype(Codec{}.encode(std::declval<t>(), std::declval<std::span<std::uint8_t>>())), std::expected<std::size_t, elib::error<polyglot::err::codec>>>);
  return true;
}

static_assert(codec_contract<polyglot::codec::bin::integer_le<std::int64_t>>());
static_assert(codec_contract<polyglot::codec::bin::integer_be<std::uint64_t>>());
static_assert(codec_contract<polyglot::codec::bin::float_le<double>>());
static_assert(codec_contract<polyglot::codec::bin::float_be<float>>());
static_assert(codec_contract<polyglot::codec::ascii::decimal<int>>());
static_assert(codec_contract<polyglot::codec::ascii::hexadecimal<int>>());
static_assert(codec_contract<polyglot::codec::ascii::binary<std::uint8_t>>());
static_assert(codec_contract<polyglot::codec::ascii::floating_point<float>>());
static_assert(codec_contract<polyglot::codec::ascii::text>());

// An ID of another module is no error of a library codec.
static_assert(std::is_convertible_v<polyglot::err::codec, elib::error<polyglot::err::codec>>);
static_assert(!std::is_convertible_v<polyglot::err::decoder, elib::error<polyglot::err::codec>>);
static_assert(!std::is_convertible_v<elib::error<polyglot::err::decoder>, elib::error<polyglot::err::codec>>);

// A field with a codec may have errors of several modules.
template<typename Field, typename Error>
consteval bool field_errors()
{
  using input = std::span<const std::uint8_t>;
  using output = std::span<std::uint8_t>;

  if constexpr (requires { Field::encode(std::declval<output>()); })
  {
    static_assert(std::is_same_v<decltype(Field::decode(std::declval<input>())), std::expected<void, Error>>);
    static_assert(std::is_same_v<decltype(Field::encode(std::declval<output>())), std::expected<std::size_t, Error>>);
  }
  else
  {
    using value_type = typename decltype(Field::decode(std::declval<input>()))::value_type;
    static_assert(std::is_same_v<decltype(Field::decode(std::declval<input>())), std::expected<value_type, Error>>);
    static_assert(std::is_same_v<decltype(Field::encode(std::declval<value_type>(), std::declval<output>())), std::expected<std::size_t, Error>>);
  }

  return true;
}

using field_error = elib::error<polyglot::err::field>;
static_assert(field_errors<polyglot::start<2>, field_error>() && field_errors<polyglot::stop<3>, field_error>() && field_errors<polyglot::delimiter<4>, field_error>());
static_assert(field_errors<polyglot::bytes<size::implicit>, field_error>() && field_errors<polyglot::bytes<size::fixed<2>>, field_error>());
static_assert(field_errors<polyglot::enumeration<int, size::fixed<1>, polyglot::case_byte<1, 'A'>>, field_error>());
static_assert(field_errors<polyglot::value<std::uint8_t, size::fixed<1>, u8>, polyglot::error>() && field_errors<size::dynamic<1, u8>, polyglot::error>());
static_assert(field_errors<polyglot::length<0, 0, 1, u8>, polyglot::error>() && field_errors<empty_schema::checksum, polyglot::error>());

template<typename Codec>
concept has_encoded_size = requires { Codec::encoded_size; };

static_assert(!has_encoded_size<polyglot::codec::ascii::decimal<int>>);
static_assert(!has_encoded_size<polyglot::codec::ascii::hexadecimal<int>>);
static_assert(!has_encoded_size<polyglot::codec::ascii::binary<std::uint8_t>>);
static_assert(!has_encoded_size<polyglot::codec::ascii::floating_point<float>>);
static_assert(!has_encoded_size<polyglot::codec::ascii::text>);

template<typename Codec, std::size_t Size>
concept fits_field = requires { typename polyglot::value<typename Codec::value_type, size::fixed<Size>, Codec>; };

using wide_decimal = polyglot::codec::ascii::decimal<std::uint16_t, 5>;
using prefixed_hexadecimal = polyglot::codec::ascii::hexadecimal<std::uint8_t, polyglot::codec::ascii::hex::prefix::lower>;
using narrow_binary = polyglot::codec::ascii::binary<std::uint8_t, polyglot::codec::ascii::bin::prefix::lower, 1>;
using wide_float = polyglot::codec::ascii::floating_point<float, std::chars_format::fixed, 2, 6>;

static_assert(!fits_field<wide_decimal, 2> && !fits_field<wide_decimal, 4> && fits_field<wide_decimal, 5> && fits_field<wide_decimal, 8>);
static_assert(!fits_field<prefixed_hexadecimal, 2> && fits_field<prefixed_hexadecimal, 3>);
static_assert(!fits_field<narrow_binary, 2> && fits_field<narrow_binary, 3>);
static_assert(!fits_field<polyglot::codec::ascii::binary<std::uint8_t>, 7> && fits_field<polyglot::codec::ascii::binary<std::uint8_t>, 8>);
static_assert(!fits_field<wide_float, 5> && fits_field<wide_float, 6>);

TEST_CASE("decoder deduction and frame_data contracts instantiate together")
{
  using status = polyglot::field<9, polyglot::enumeration<int, size::fixed<2>, polyglot::case_byte<1, 'A'>, polyglot::case_byte<2, 'A', 'B'>>>;
  using frame = polyglot::frame<polyglot::field<7, polyglot::bytes<size::fixed<1>>>, polyglot::field<8, polyglot::value<std::uint8_t, size::fixed<1>, u8>>, status>;
  using data_type = polyglot::frame_data<frame>;

  std::size_t calls = 0;
  polyglot::decoder decoder{frame{}, [&](const data_type& data) {
    ++calls;
    CHECK(data.get<7>()->size() == 1);
    CHECK(data.get<8>().value() == 9);
    CHECK(data.get<9>().value() == 2);
  }};
  static_assert(!std::is_copy_constructible_v<decltype(decoder)>);
  static_assert(!std::is_copy_assignable_v<decltype(decoder)>);
  static_assert(!std::is_move_constructible_v<decltype(decoder)>);
  static_assert(!std::is_move_assignable_v<decltype(decoder)>);
  static_assert(std::is_same_v<decltype(decoder.process({})), std::expected<std::size_t, polyglot::error>>);
  const std::array<std::uint8_t, 4> input{0xFF, 9, 'A', 'B'};
  CHECK(decoder.process(input) == input.size());
  CHECK(calls == 1);
}

TEST_CASE("matched key and contents instantiate together")
{
  using key_type = polyglot::field<1, polyglot::enumeration<int, size::matched, polyglot::case_str<1, "OK">, polyglot::case_str<0, "">>>;
  using ok = polyglot::content<polyglot::match::equals<1, 1>>;
  using other = polyglot::content<polyglot::match::always, polyglot::field<2, polyglot::bytes<size::implicit>>>;
  using frame = polyglot::frame<key_type, polyglot::contents<ok, other>, polyglot::stop<'!'>>;

  int key = -1;
  polyglot::decoder decoder{frame{}, [&](const auto& data) { key = data.template get<1>().value(); }};
  CHECK(decoder.process(std::array<std::uint8_t, 3>{'O', 'K', '!'}) == 3);
  CHECK(key == 1);
  CHECK(decoder.process(std::array<std::uint8_t, 2>{'A', '!'}) == 2);
  CHECK(key == 0);
}
