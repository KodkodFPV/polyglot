#include <catch2/catch_test_macros.hpp>

#include <polyglot/schema/frame_data.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <array>
#include <span>
#include <expected>
#include <tuple>

namespace field = polyglot::schema::field;
namespace size = polyglot::schema::size;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

template<typename Data, auto ID>
concept HasBytes = requires(const Data& data) { data.template get_bytes<ID>(); };

template<typename Data, auto ID>
concept HasValue = requires(const Data& data) { data.template get_value<ID>(); };

template<typename Data, auto ID>
concept HasEnum = requires(const Data& data) { data.template get_enum<ID>(); };

TEST_CASE("frame data exposes fields by runtime position")
{
  using Payload = field::Bytes<7, size::Fixed<2>>;
  using Mode = field::Value<std::uint8_t, 7, size::Fixed<1>, U8>;
  using Frame = polyglot::schema::Frame<field::Start<2>, Mode, Payload, field::Stop<3>>;

  Frame frame{{}, {}, {}, {}};
  const polyglot::schema::FrameData<Frame> data{frame};
  const auto copied = data;

  static_assert(HasBytes<decltype(data), 7>);
  static_assert(HasValue<decltype(data), 7>);
  static_assert(!HasBytes<decltype(data), 99>);
  static_assert(!HasValue<decltype(data), 99>);

  CHECK(data.get_bytes(2) == std::unexpected(polyglot::err::ID::FieldNotReady));
  CHECK(data.get_value<std::uint8_t>(1) == std::unexpected(polyglot::err::ID::FieldNotReady));
  CHECK(data.get_bytes(0) == std::unexpected(polyglot::err::ID::FieldInvalidIndex));
  CHECK(data.get_bytes(1) == std::unexpected(polyglot::err::ID::FieldInvalidIndex));
  CHECK(data.get_bytes(4) == std::unexpected(polyglot::err::ID::FieldInvalidIndex));
  CHECK(data.get_bytes(static_cast<std::size_t>(-1)) == std::unexpected(polyglot::err::ID::FieldInvalidIndex));
  CHECK(data.get_value<std::uint8_t>(2) == std::unexpected(polyglot::err::ID::FieldInvalidIndex));
  CHECK(data.get_value<std::uint16_t>(1) == std::unexpected(polyglot::err::ID::FieldInvalidIndex));
  CHECK(data.get_value<std::uint8_t>(4) == std::unexpected(polyglot::err::ID::FieldInvalidIndex));

  const std::array<std::uint8_t, 2> payload{0x41, 0x42};
  std::get<2>(frame.fields).bytes = payload;
  std::get<1>(frame.fields).value = 7;

  auto bytes = data.get_bytes(2);
  auto value = data.get_value<std::uint8_t>(1);
  REQUIRE(bytes.has_value());
  REQUIRE(value.has_value());
  CHECK(bytes->data() == payload.data());
  CHECK(bytes->size() == payload.size());
  CHECK(&value->get() == &*std::get<1>(frame.fields).value);

  std::get<1>(frame.fields).value = 9;
  CHECK(value->get() == 9);
  CHECK(data.get_value<7>() == 9);
  CHECK(copied.get_value<7>() == 9);
  std::get<2>(frame.fields).bytes = std::span<const std::uint8_t>{};
  REQUIRE(data.get_bytes(2).has_value());
  CHECK(data.get_bytes(2)->empty());
  CHECK(copied.get_bytes<7>().empty());

  using Empty = polyglot::schema::Frame<>;
  Empty empty_frame{};
  const polyglot::schema::FrameData<Empty> empty{empty_frame};
  CHECK(empty.get_bytes(0) == std::unexpected(polyglot::err::ID::FieldInvalidIndex));
  CHECK(empty.get_value<std::uint8_t>(0) == std::unexpected(polyglot::err::ID::FieldInvalidIndex));
}

TEST_CASE("frame data exposes fields by ID without copying")
{
  enum class ID { Payload, Mode, Missing };
  using Payload = field::Bytes<ID::Payload, size::Fixed<2>>;
  using Mode = field::Value<std::uint8_t, ID::Payload, size::Fixed<1>, U8>;
  using Other = field::Value<std::uint8_t, ID::Mode, size::Fixed<1>, U8>;
  using Frame = polyglot::schema::Frame<field::Start<2>, Other, Payload, Mode, field::Stop<3>>;

  Frame frame{{}, {}, {}, {}, {}};
  const polyglot::schema::FrameData<Frame> data{frame};
  const std::array<std::uint8_t, 2> payload{0x41, 0x42};
  std::get<2>(frame.fields).bytes = payload;
  std::get<3>(frame.fields).value = 7;
  std::get<1>(frame.fields).value = 9;

  static_assert(std::is_same_v<decltype(data.get_bytes<ID::Payload>()), std::span<const std::uint8_t>>);
  static_assert(std::is_same_v<decltype(data.get_value<ID::Payload>()), const std::uint8_t&>);
  static_assert(!HasBytes<decltype(data), ID::Mode>);
  static_assert(!HasBytes<decltype(data), ID::Missing>);
  static_assert(!HasValue<decltype(data), ID::Missing>);

  CHECK(data.get_bytes<ID::Payload>().data() == payload.data());
  CHECK(data.get_bytes<ID::Payload>().size() == payload.size());
  CHECK(&data.get_value<ID::Payload>() == &*std::get<3>(frame.fields).value);
  CHECK(data.get_value<ID::Mode>() == 9);

  std::get<3>(frame.fields).value = 17;
  std::get<2>(frame.fields).bytes = std::span<const std::uint8_t>{};
  CHECK(data.get_value<ID::Payload>() == 17);
  CHECK(data.get_bytes<ID::Payload>().empty());

  using EmptyFrame = polyglot::schema::Frame<field::Start<2>>;
  EmptyFrame empty_frame{{}};
  [[maybe_unused]] polyglot::schema::FrameData<EmptyFrame> empty{empty_frame};
}

TEST_CASE("frame data exposes enum fields by ID and runtime position")
{
  enum class ID { Shared, Numeric, Missing };
  enum class State { Ok, Error };
  using StateField = field::Enum<State, ID::Shared, size::LongestMatch, field::Case<State::Ok, 'O', 'K'>, field::Case<State::Error, 'E', 'R', 'R'>>;
  using NumericField = field::Enum<int, ID::Numeric, size::Terminated<';'>, field::Case<0, 'O', 'K'>>;
  using Frame = polyglot::schema::Frame<field::Start<2>, field::Bytes<ID::Shared, size::Fixed<1>>, field::Value<std::uint8_t, ID::Shared, size::Fixed<1>, U8>, StateField, NumericField, field::Stop<3>>;

  Frame frame{{}, {}, {}, {}, {}, {}};
  const polyglot::schema::FrameData<Frame> data{frame};
  const auto copied = data;

  static_assert(HasEnum<decltype(data), ID::Shared>);
  static_assert(HasEnum<decltype(data), ID::Numeric>);
  static_assert(!HasEnum<decltype(data), ID::Missing>);
  static_assert(std::is_same_v<decltype(data.get_enum<ID::Shared>()), const State&>);
  static_assert(std::is_same_v<decltype(data.get_enum<ID::Numeric>()), const int&>);
  static_assert(polyglot::schema::traits::position_enum<ID::Shared, Frame> == 3);
  static_assert(polyglot::schema::traits::position_enum<ID::Numeric, Frame> == 4);

  CHECK(data.get_enum<State>(3) == std::unexpected(polyglot::err::ID::FieldNotReady));
  CHECK(data.get_enum<int>(4) == std::unexpected(polyglot::err::ID::FieldNotReady));
  CHECK(data.get_enum<State>(0) == std::unexpected(polyglot::err::ID::FieldInvalidIndex));
  CHECK(data.get_enum<State>(1) == std::unexpected(polyglot::err::ID::FieldInvalidIndex));
  CHECK(data.get_enum<std::uint8_t>(2) == std::unexpected(polyglot::err::ID::FieldInvalidIndex));
  CHECK(data.get_enum<int>(3) == std::unexpected(polyglot::err::ID::FieldInvalidIndex));
  CHECK(data.get_enum<State>(6) == std::unexpected(polyglot::err::ID::FieldInvalidIndex));
  CHECK(data.get_enum<State>(static_cast<std::size_t>(-1)) == std::unexpected(polyglot::err::ID::FieldInvalidIndex));
  CHECK(data.get_value<State>(3) == std::unexpected(polyglot::err::ID::FieldInvalidIndex));

  std::get<3>(frame.fields).value = State::Ok;
  std::get<4>(frame.fields).value = 0;
  const auto state = data.get_enum<State>(3);
  const auto numeric = data.get_enum<int>(4);
  REQUIRE(state.has_value());
  REQUIRE(numeric.has_value());
  CHECK(&state->get() == &*std::get<3>(frame.fields).value);
  CHECK(&data.get_enum<ID::Shared>() == &state->get());
  CHECK(&data.get_enum<ID::Numeric>() == &numeric->get());
  CHECK(numeric->get() == 0);

  std::get<3>(frame.fields).value = State::Error;
  CHECK(state->get() == State::Error);
  CHECK(copied.get_enum<ID::Shared>() == State::Error);

  polyglot::schema::Frame<> empty_frame{};
  const polyglot::schema::FrameData empty{empty_frame};
  static_assert(!HasEnum<decltype(empty), ID::Shared>);
  CHECK(empty.get_enum<State>(0) == std::unexpected(polyglot::err::ID::FieldInvalidIndex));
}
