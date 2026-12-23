#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/parser.hpp>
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
#include <polyglot/schema/frame_data.hpp>
#include <polyglot/schema/check/structure.hpp>
#include <polyglot/schema/policy/split.hpp>

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <array>
#include <string_view>
#include <span>
#include <optional>
#include <expected>
#include <tuple>

namespace size = polyglot::size;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

namespace fixed_size_contract
{
  template<std::size_t N>
  concept ValidFixed = requires { typename size::Fixed<N>; };

  static_assert(!ValidFixed<0>);
  static_assert(ValidFixed<1>);
  static_assert(size::Fixed<1>::size == 1);
}

namespace local_schema_contract
{
  namespace split = polyglot::split;
  using Byte = polyglot::Bytes<size::Fixed<1>>;
  using EmptyAllowed = polyglot::List<Byte, 0, 1, size::Fixed<1>, split::Implicit>;
  using Single = polyglot::Tuple<size::Fixed<1>, split::Implicit, polyglot::Field<1, Byte>>;

  static_assert(EmptyAllowed{}.count == 0);
  static_assert(EmptyAllowed::max_num == 1);
  static_assert(std::tuple_size_v<Single::Storage> == 1);

  using Short = split::Quote<split::Sequence<0xAA>>;
  using Long = split::Quote<split::Sequence<0xAA, 0x00>>;
  using Other = split::Quote<split::Sequence<0xAB, 0x00>, split::Sequence<0x7D, 0x7E>>;
  using SameEscape = split::Quote<split::Sequence<0x22>, split::Sequence<0x22>>;

  static_assert(sizeof(split::Quoted<split::Implicit, Short, Long, Other>) > 0);
  static_assert(sizeof(split::Quoted<split::Fixed<8>, Short, Long, Other>) > 0);
  static_assert(sizeof(split::Quoted<split::Delimited<0xAA, 0x01>, Short, Long, Other>) > 0);
  static_assert(sizeof(split::Quoted<split::Delimited<0xAA, 0x00, 0x01>, Short, Long>) > 0);
  static_assert(sizeof(split::Quoted<split::Delimited<0x22, 0x00>, SameEscape>) > 0);
}

namespace recursive_schema_contract
{
  using Rest = polyglot::Bytes<size::ToRegionEnd>;
  using Slots = polyglot::Tuple<size::Fixed<2>, polyglot::split::Fixed<1>, polyglot::Field<1, Rest>, polyglot::Field<2, Rest>>;
  using Frame = polyglot::Frame<polyglot::Field<1, Slots>>;
  using SeparateEnds = polyglot::Frame<polyglot::Length<1, 1, 1, U8>, polyglot::Field<1, Rest>, polyglot::Field<2, Rest>, polyglot::Stop<'!'>>;
  static_assert((polyglot::check::validate_structure(std::type_identity<Frame>{}), true));
  static_assert((polyglot::check::validate_structure(std::type_identity<SeparateEnds>{}), true));
}

namespace composition_examples
{
  namespace split = polyglot::split;
  using I16 = polyglot::codec::bin::IntegerLE<std::int16_t>;

  enum class RootID { Records };
  enum class RecordID { Channel, Signal };

  using Channel = polyglot::Field<RecordID::Channel, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>;
  using Signal = polyglot::Field<RecordID::Signal, polyglot::Value<std::int16_t, size::Fixed<2>, I16>>;
  using Record = polyglot::Tuple<size::Fixed<3>, split::Implicit, Channel, Signal>;
  using Records = polyglot::Field<RootID::Records, polyglot::List<Record, 0, 8, size::Dynamic<1, U8>, split::Implicit>>;
  using Packet = polyglot::Frame<Records>;

  using Rest = polyglot::Bytes<size::ToRegionEnd>;
  using DoubleQuote = split::Quote<split::Sequence<'"'>, split::Sequence<'\\'>>;
  using Csv = split::Quoted<split::Delimited<','>, DoubleQuote>;
  using Items = polyglot::List<Rest, 0, 8, size::ToRegionEnd, split::Delimited<','>>;
  using Row = polyglot::Tuple<size::Terminated<'\n'>, Csv, polyglot::Field<1, Rest>, polyglot::Field<2, Items>, polyglot::Field<3, Rest>>;
  using Message = polyglot::Frame<polyglot::Start<'@'>, polyglot::Field<10, Row>>;

  static_assert((polyglot::check::validate_structure(std::type_identity<Packet>{}), true));
  static_assert((polyglot::check::validate_structure(std::type_identity<Message>{}), true));

  static_assert(polyglot::traits::position_id<RootID::Records, Packet> == 0);
  static_assert(polyglot::traits::position_id<RecordID::Signal, Record> == 1);

  using PacketData = polyglot::FrameData<Packet>;

  // Target access: a local ID, then a runtime repetition index, then a local ID again.
  static_assert(std::is_same_v<decltype(std::declval<const PacketData&>().get<RootID::Records>()[2].get<RecordID::Signal>()), const std::optional<std::int16_t>&>);
  static_assert(std::is_same_v<decltype(std::declval<const PacketData&>().get<RootID::Records>().size()), std::size_t>);
}

namespace frame_data_contract
{
  using Leaf = polyglot::Value<std::uint8_t, size::Fixed<1>, U8>;
  using Record = polyglot::Tuple<size::ToRegionEnd, polyglot::split::Implicit, polyglot::Field<1, Leaf>>;
  using Records = polyglot::List<Record, 0, 3, size::ToRegionEnd, polyglot::split::Implicit>;
  using Frame = polyglot::Frame<polyglot::Field<1, Records>>;
  using Data = polyglot::FrameData<Frame>;

  static_assert(std::is_same_v<decltype(std::declval<const Data&>().get<1>().get<0>().get<1>()), const std::optional<std::uint8_t>&>);
  static_assert(std::is_same_v<decltype(std::declval<const Data&>().get<1>().size()), std::size_t>);
  static_assert(std::is_same_v<decltype(std::declval<const Data&>().get<1>().empty()), bool>);
}

template<typename T>
concept HasID = requires { T::id; };

using SplitPolicy = polyglot::split::Implicit;

using NumberElement = polyglot::Value<std::uint8_t, size::Fixed<1>, U8>;
using NumberField = polyglot::Field<1, NumberElement>;
using NumberList = polyglot::List<NumberElement, 0, 4, size::ToRegionEnd, SplitPolicy>;
using BytesList = polyglot::List<polyglot::Bytes<size::Fixed<1>>, 0, 3, size::ToRegionEnd, SplitPolicy>;
using EnumElement = polyglot::Enum<int, size::Fixed<1>, polyglot::CaseByte<1, 'A'>>;
using EnumList = polyglot::List<EnumElement, 0, 2, size::ToRegionEnd, SplitPolicy>;
using Record = polyglot::Tuple<size::ToRegionEnd, SplitPolicy, NumberField, polyglot::Field<2, EnumElement>>;

static_assert(!HasID<NumberElement>);
static_assert(!HasID<polyglot::Bytes<size::Fixed<1>>>);
static_assert(!HasID<EnumElement>);
static_assert(NumberField::id == 1);
static_assert(!HasID<NumberList> && !HasID<BytesList> && !HasID<EnumList> && !HasID<Record>);
static_assert(polyglot::Field<2, NumberList>::id == 2);
static_assert(NumberList::max_num == 4 && BytesList::max_num == 3 && EnumList::max_num == 2);
static_assert(std::is_same_v<NumberList::Storage, std::array<NumberElement, 4>>);
static_assert(std::is_same_v<NumberList::SplitPolicyT, SplitPolicy>);
static_assert(std::is_same_v<Record::Storage, std::tuple<NumberField, polyglot::Field<2, EnumElement>>>);
static_assert(std::is_same_v<NumberField::ElementT, NumberList::ElementT>);
static_assert(polyglot::traits::is_field<NumberField>);
static_assert(polyglot::traits::is_list<NumberList>);
static_assert(!polyglot::traits::is_field<NumberElement>);
static_assert(polyglot::traits::is_value<NumberElement>);
static_assert(!polyglot::traits::is_value<NumberList>);
static_assert(!polyglot::traits::is_field<NumberList>);
static_assert(!polyglot::traits::is_list<NumberField>);

static_assert(std::string_view{polyglot::version::str()} == POLYGLOT_PROJECT_VERSION);
static_assert(polyglot::version::major() == POLYGLOT_PROJECT_VERSION_MAJOR);
static_assert(polyglot::version::minor() == POLYGLOT_PROJECT_VERSION_MINOR);
static_assert(polyglot::version::patch() == POLYGLOT_PROJECT_VERSION_PATCH);
static_assert(polyglot::version::tweak() == POLYGLOT_PROJECT_VERSION_TWEAK);

template<typename Codec>
consteval bool codec_contract()
{
  using T = typename Codec::ValueT;
  static_assert(std::is_same_v<decltype(Codec{}.decode(std::declval<std::span<const std::uint8_t>>())), std::expected<T, polyglot::err::ID>>);
  static_assert(std::is_same_v<decltype(Codec{}.encode(std::declval<T>(), std::declval<std::span<std::uint8_t>>())), std::optional<polyglot::err::ID>>);
  return true;
}

static_assert(codec_contract<polyglot::codec::bin::IntegerLE<std::int64_t>>());
static_assert(codec_contract<polyglot::codec::bin::IntegerBE<std::uint64_t>>());
static_assert(codec_contract<polyglot::codec::bin::FloatLE<double>>());
static_assert(codec_contract<polyglot::codec::bin::FloatBE<float>>());
static_assert(codec_contract<polyglot::codec::ascii::Decimal<int>>());
static_assert(codec_contract<polyglot::codec::ascii::Hexadecimal<int>>());
static_assert(codec_contract<polyglot::codec::ascii::Binary<std::uint8_t>>());
static_assert(codec_contract<polyglot::codec::ascii::Float<float>>());
static_assert(codec_contract<polyglot::codec::ascii::Text>());

TEST_CASE("Parser deduction and FrameData contracts instantiate together")
{
  using Status = polyglot::Field<9, polyglot::Enum<int, size::Fixed<2>, polyglot::CaseByte<1, 'A'>, polyglot::CaseByte<2, 'A', 'B'>>>;
  using Frame = polyglot::Frame<polyglot::Field<7, polyglot::Bytes<size::Fixed<1>>>, polyglot::Field<8, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>, Status>;
  using Data = polyglot::FrameData<Frame>;

  std::size_t calls = 0;
  polyglot::Parser parser{Frame{{}, {}, {}}, [&](const Data& data) {
    ++calls;
    CHECK(data.get<7>()->size() == 1);
    CHECK(data.get<8>().value() == 9);
    CHECK(data.get<9>().value() == 2);
  }};
  static_assert(!std::is_copy_constructible_v<decltype(parser)>);
  static_assert(!std::is_copy_assignable_v<decltype(parser)>);
  static_assert(!std::is_move_constructible_v<decltype(parser)>);
  static_assert(!std::is_move_assignable_v<decltype(parser)>);
  static_assert(std::is_same_v<decltype(parser.process({})), std::expected<std::size_t, polyglot::err::ID>>);
  const std::array<std::uint8_t, 4> input{0xFF, 9, 'A', 'B'};
  CHECK(parser.process(input) == input.size());
  CHECK(calls == 1);
}
