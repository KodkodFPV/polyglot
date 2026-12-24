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
  using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
  using number = polyglot::value<std::uint8_t, size::fixed<1>, u8>;
  using bytes = polyglot::bytes<size::to_region_end>;
  using state = polyglot::enumeration<int, size::fixed<1>, polyglot::case_byte<1, 'A'>>;
  using split = polyglot::split::implicit;

  template<typename Data, auto Id>
  concept has_get = requires(const Data& data) { data.template get<Id>(); };

  template<typename Data>
  concept has_index = requires(const Data& data) { data[0]; };

  template<typename Data>
  concept has_size = requires(const Data& data) { data.size(); data.empty(); };
}

TEST_CASE("frame data returns optional leaf references by local ID")
{
  using frame_type = polyglot::frame<polyglot::field<1, bytes>, polyglot::field<2, number>, polyglot::field<3, state>>;
  frame_type frame{{}, {}, {}};
  const polyglot::frame_data data{frame};
  const auto copied = data;

  static_assert(has_get<decltype(data), 1>);
  static_assert(!has_get<decltype(data), 99>);
  static_assert(!has_index<decltype(data)>);
  static_assert(!has_size<decltype(data)>);
  static_assert(std::is_same_v<decltype(data.get<1>()), const std::optional<std::span<const std::uint8_t>>&>);
  static_assert(std::is_same_v<decltype(data.get<2>()), const std::optional<std::uint8_t>&>);
  static_assert(std::is_same_v<decltype(data.get<3>()), const std::optional<int>&>);

  CHECK_FALSE(data.get<1>().has_value());
  CHECK_FALSE(data.get<2>().has_value());
  CHECK_FALSE(data.get<3>().has_value());

  const std::array<std::uint8_t, 2> payload{0x41, 0x42};
  polyglot::traits::get_field<1>(frame).value = payload;
  polyglot::traits::get_field<2>(frame).value = 7;
  polyglot::traits::get_field<3>(frame).value = 1;
  CHECK(data.get<1>()->data() == payload.data());
  CHECK(data.get<1>()->size() == payload.size());
  CHECK(&data.get<2>() == &polyglot::traits::get_field<2>(frame).value);
  CHECK(&data.get<3>() == &polyglot::traits::get_field<3>(frame).value);

  polyglot::traits::get_field<2>(frame).value = 9;
  CHECK(copied.get<2>() == 9);
  polyglot::traits::get_field<1>(frame).value = std::span<const std::uint8_t>{};
  REQUIRE(copied.get<1>().has_value());
  CHECK(copied.get<1>()->empty());
  polyglot::traits::get_field<2>(frame).value.reset();
  CHECK_FALSE(copied.get<2>().has_value());

  const polyglot::frame<> empty{};
  const polyglot::frame_data empty_data{empty};
  static_assert(!has_get<decltype(empty_data), 1>);
}

TEST_CASE("frame data traverses lists of tuples without copying or flattening IDs")
{
  using record_type = polyglot::tuple<size::to_region_end, split, polyglot::field<1, number>, polyglot::field<2, state>>;
  using records_type = polyglot::list<record_type, 0, 3, size::to_region_end, split>;
  using frame_type = polyglot::frame<polyglot::field<1, records_type>>;
  frame_type frame{{}};
  const polyglot::frame_data data{frame};
  auto records = data.get<1>();
  auto& storage = polyglot::traits::get_field<1>(frame);

  static_assert(!has_get<decltype(data), 2>);
  static_assert(has_get<decltype(records), 2>);
  static_assert(!has_get<decltype(records), 3>);
  static_assert(has_index<decltype(records)>);
  static_assert(has_size<decltype(records)>);
  CHECK(records.empty());

  storage.count = 3;
  polyglot::traits::get_field<1>(storage.elements[0]).value = 12;
  polyglot::traits::get_field<1>(storage.elements[2]).value = 34;
  polyglot::traits::get_field<2>(storage.elements[2]).value = 1;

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
  static_assert(!has_index<decltype(record)>);
  static_assert(!has_size<decltype(record)>);
  const auto& value = record.get<1>();
  CHECK(&value == &polyglot::traits::get_field<1>(storage.elements[2]).value);
  polyglot::traits::get_field<1>(storage.elements[2]).value = 99;
  CHECK(value == 99);
}

TEST_CASE("frame data reads the header and the message through one scope")
{
  using record_type = polyglot::tuple<size::to_region_end, split, polyglot::field<10, number>>;
  using reading_type = polyglot::content<polyglot::match::equals<10, 1>, polyglot::field<1, number>, polyglot::field<2, polyglot::list<record_type, 0, 2, size::to_region_end, split>>>;
  using report = polyglot::content<polyglot::match::always, polyglot::field<1, state>, polyglot::field<3, bytes>>;
  using frame_type = polyglot::frame<polyglot::field<10, number>, polyglot::contents<reading_type, report>, polyglot::stop<'!'>>;

  frame_type frame{{}, {}, {}};
  auto& reading = std::get<reading_type>(std::get<1>(frame.fields).active);
  const polyglot::frame_data<frame_type, reading_type> data{frame, reading};
  const auto copied = data;

  static_assert(has_get<decltype(data), 10> && has_get<decltype(data), 1> && has_get<decltype(data), 2>);
  static_assert(!has_get<decltype(data), 99>);
  static_assert(!has_index<decltype(data)>);
  static_assert(!has_size<decltype(data)>);
  static_assert(std::is_same_v<decltype(data.get<10>()), const std::optional<std::uint8_t>&>);
  static_assert(std::is_same_v<decltype(data.get<1>()), const std::optional<std::uint8_t>&>);

  // Each message offers only its own fields, and an ID may have another type there.
  using other = polyglot::frame_data<frame_type, report>;
  static_assert(!has_get<decltype(data), 3>);
  static_assert(has_get<other, 10> && has_get<other, 3> && !has_get<other, 2>);
  static_assert(std::is_same_v<decltype(std::declval<const other&>().get<1>()), const std::optional<int>&>);

  CHECK_FALSE(data.get<10>().has_value());
  CHECK_FALSE(data.get<1>().has_value());
  CHECK(data.get<2>().empty());

  std::get<0>(frame.fields).value = 1;
  std::get<0>(reading.fields).value = 7;
  auto& records = std::get<1>(reading.fields);
  records.count = 1;
  polyglot::traits::get_field<10>(records.elements[0]).value = 9;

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
  using byte_list = polyglot::list<bytes, 0, 2, size::to_region_end, split>;
  using matrix_type = polyglot::list<byte_list, 0, 2, size::to_region_end, split>;
  using inner_type = polyglot::tuple<size::to_region_end, split, polyglot::field<1, matrix_type>>;
  using outer_type = polyglot::tuple<size::to_region_end, split, polyglot::field<1, inner_type>>;
  using frame_type = polyglot::frame<polyglot::field<1, outer_type>>;
  frame_type frame{{}};
  const polyglot::frame_data data{frame};
  auto& outer = static_cast<outer_type&>(polyglot::traits::get_field<1>(frame));
  auto& inner = static_cast<inner_type&>(polyglot::traits::get_field<1>(outer));
  auto& matrix = polyglot::traits::get_field<1>(inner);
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
