#include <catch2/catch_test_macros.hpp>

#include <polyglot/schema/frame_data.hpp>
#include <polyglot/schema/policy/split.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <array>
#include <span>
#include <optional>
#include <variant>
#include <tuple>

namespace
{
  namespace size = polyglot::size;
  using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;
  using Number = polyglot::Value<std::uint8_t, size::Fixed<1>, U8>;
  using Bytes = polyglot::Bytes<size::ToRegionEnd>;
  using State = polyglot::Enum<int, size::Fixed<1>, polyglot::CaseByte<1, 'A'>>;
  using Split = polyglot::split::Implicit;

  template<typename Data, auto ID>
  concept HasGet = requires(const Data& data) { data.template get<ID>(); };

  template<typename Data>
  concept HasIndex = requires(const Data& data) { data[0]; };

  template<typename Data>
  concept HasSize = requires(const Data& data) { data.size(); data.empty(); };
}

TEST_CASE("frame data returns optional leaf references by local ID")
{
  using Frame = polyglot::Frame<polyglot::Field<1, Bytes>, polyglot::Field<2, Number>, polyglot::Field<3, State>>;
  Frame frame{{}, {}, {}};
  const polyglot::FrameData data{frame};
  const auto copied = data;

  static_assert(HasGet<decltype(data), 1>);
  static_assert(!HasGet<decltype(data), 99>);
  static_assert(!HasIndex<decltype(data)>);
  static_assert(!HasSize<decltype(data)>);
  static_assert(std::is_same_v<decltype(data.get<1>()), const std::optional<std::span<const std::uint8_t>>&>);
  static_assert(std::is_same_v<decltype(data.get<2>()), const std::optional<std::uint8_t>&>);
  static_assert(std::is_same_v<decltype(data.get<3>()), const std::optional<int>&>);

  CHECK_FALSE(data.get<1>().has_value());
  CHECK_FALSE(data.get<2>().has_value());
  CHECK_FALSE(data.get<3>().has_value());

  const std::array<std::uint8_t, 2> payload{0x41, 0x42};
  polyglot::traits::field<1>(frame).value = payload;
  polyglot::traits::field<2>(frame).value = 7;
  polyglot::traits::field<3>(frame).value = 1;
  CHECK(data.get<1>()->data() == payload.data());
  CHECK(data.get<1>()->size() == payload.size());
  CHECK(&data.get<2>() == &polyglot::traits::field<2>(frame).value);
  CHECK(&data.get<3>() == &polyglot::traits::field<3>(frame).value);

  polyglot::traits::field<2>(frame).value = 9;
  CHECK(copied.get<2>() == 9);
  polyglot::traits::field<1>(frame).value = std::span<const std::uint8_t>{};
  REQUIRE(copied.get<1>().has_value());
  CHECK(copied.get<1>()->empty());
  polyglot::traits::field<2>(frame).value.reset();
  CHECK_FALSE(copied.get<2>().has_value());

  const polyglot::Frame<> empty{};
  const polyglot::FrameData empty_data{empty};
  static_assert(!HasGet<decltype(empty_data), 1>);
}

TEST_CASE("frame data traverses lists of tuples without copying or flattening IDs")
{
  using Record = polyglot::Tuple<size::ToRegionEnd, Split, polyglot::Field<1, Number>, polyglot::Field<2, State>>;
  using Records = polyglot::List<Record, 0, 3, size::ToRegionEnd, Split>;
  using Frame = polyglot::Frame<polyglot::Field<1, Records>>;
  Frame frame{{}};
  const polyglot::FrameData data{frame};
  auto records = data.get<1>();
  auto& storage = polyglot::traits::field<1>(frame);

  static_assert(!HasGet<decltype(data), 2>);
  static_assert(HasGet<decltype(records), 2>);
  static_assert(!HasGet<decltype(records), 3>);
  static_assert(HasIndex<decltype(records)>);
  static_assert(HasSize<decltype(records)>);
  CHECK(records.empty());

  storage.count = 3;
  polyglot::traits::field<1>(storage.elements[0]).value = 12;
  polyglot::traits::field<1>(storage.elements[2]).value = 34;
  polyglot::traits::field<2>(storage.elements[2]).value = 1;

  CHECK(records.size() == 3);
  CHECK_FALSE(records.empty());
  // A runtime index selects the same repetition as the compile-time one.
  CHECK(records[0].get<1>() == 12);
  CHECK(records[2].get<2>() == 1);
  CHECK(records.get<0>().get<1>() == 12);
  CHECK_FALSE(records.get<1>().get<1>().has_value());
  CHECK_FALSE(records.get<1>().get<2>().has_value());
  CHECK(data.get<1>().get<2>().get<1>() == 34);
  CHECK(data.get<1>().get<2>().get<2>() == 1);

  auto record = data.get<1>().get<2>();
  static_assert(!HasIndex<decltype(record)>);
  static_assert(!HasSize<decltype(record)>);
  const auto& value = record.get<1>();
  CHECK(&value == &polyglot::traits::field<1>(storage.elements[2]).value);
  polyglot::traits::field<1>(storage.elements[2]).value = 99;
  CHECK(value == 99);
}

TEST_CASE("frame data reads the header and the message through one scope")
{
  using Record = polyglot::Tuple<size::ToRegionEnd, Split, polyglot::Field<10, Number>>;
  using Reading = polyglot::Content<polyglot::match::Equals<10, 1>, polyglot::Field<1, Number>, polyglot::Field<2, polyglot::List<Record, 0, 2, size::ToRegionEnd, Split>>>;
  using Report = polyglot::Content<polyglot::match::Always, polyglot::Field<1, State>, polyglot::Field<3, Bytes>>;
  using Frame = polyglot::Frame<polyglot::Field<10, Number>, polyglot::Contents<Reading, Report>, polyglot::Stop<'!'>>;

  Frame frame{{}, {}, {}};
  auto& reading = std::get<Reading>(std::get<1>(frame.fields).active);
  const polyglot::FrameData<Frame, Reading> data{frame, reading};
  const auto copied = data;

  static_assert(HasGet<decltype(data), 10> && HasGet<decltype(data), 1> && HasGet<decltype(data), 2>);
  static_assert(!HasGet<decltype(data), 99>);
  static_assert(!HasIndex<decltype(data)>);
  static_assert(!HasSize<decltype(data)>);
  static_assert(std::is_same_v<decltype(data.get<10>()), const std::optional<std::uint8_t>&>);
  static_assert(std::is_same_v<decltype(data.get<1>()), const std::optional<std::uint8_t>&>);

  // Each message offers only its own fields, and an ID may have another type there.
  using Other = polyglot::FrameData<Frame, Report>;
  static_assert(!HasGet<decltype(data), 3>);
  static_assert(HasGet<Other, 10> && HasGet<Other, 3> && !HasGet<Other, 2>);
  static_assert(std::is_same_v<decltype(std::declval<const Other&>().get<1>()), const std::optional<int>&>);

  CHECK_FALSE(data.get<10>().has_value());
  CHECK_FALSE(data.get<1>().has_value());
  CHECK(data.get<2>().empty());

  std::get<0>(frame.fields).value = 1;
  std::get<0>(reading.fields).value = 7;
  auto& records = std::get<1>(reading.fields);
  records.count = 1;
  polyglot::traits::field<10>(records.elements[0]).value = 9;

  CHECK(&data.get<10>() == &std::get<0>(frame.fields).value);
  CHECK(&data.get<1>() == &std::get<0>(reading.fields).value);
  CHECK(copied.get<10>() == 1);
  CHECK(copied.get<1>() == 7);

  // A nested scope may reuse the ID of a header field.
  REQUIRE(data.get<2>().size() == 1);
  CHECK(data.get<2>()[0].get<10>() == 9);
}

TEST_CASE("frame data supports tuple and list nesting in either order")
{
  using ByteList = polyglot::List<Bytes, 0, 2, size::ToRegionEnd, Split>;
  using Matrix = polyglot::List<ByteList, 0, 2, size::ToRegionEnd, Split>;
  using Inner = polyglot::Tuple<size::ToRegionEnd, Split, polyglot::Field<1, Matrix>>;
  using Outer = polyglot::Tuple<size::ToRegionEnd, Split, polyglot::Field<1, Inner>>;
  using Frame = polyglot::Frame<polyglot::Field<1, Outer>>;
  Frame frame{{}};
  const polyglot::FrameData data{frame};
  auto& outer = static_cast<Outer&>(polyglot::traits::field<1>(frame));
  auto& inner = static_cast<Inner&>(polyglot::traits::field<1>(outer));
  auto& matrix = polyglot::traits::field<1>(inner);
  matrix.count = 2;
  matrix.elements[0].count = 2;
  matrix.elements[0].elements[0].value = std::span<const std::uint8_t>{};

  auto view = data.get<1>().get<1>().get<1>();
  CHECK(view.size() == 2);
  CHECK(view.get<0>().size() == 2);
  CHECK(view.get<1>().empty());
  REQUIRE(view.get<0>().get<0>().has_value());
  CHECK(view.get<0>().get<0>()->empty());
  CHECK_FALSE(view.get<0>().get<1>().has_value());
  static_assert(std::is_same_v<decltype(view.get<0>().get<0>()), const std::optional<std::span<const std::uint8_t>>&>);
  CHECK(&view.get<0>().get<0>() == &matrix.elements[0].elements[0].value);
}
