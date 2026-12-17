#include <catch2/catch_test_macros.hpp>

#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/schema/traits.hpp>

#include "checksum.hpp"

#include <cstdint>
#include <type_traits>
#include <tuple>

namespace field = polyglot::schema::field;
namespace size = polyglot::schema::size;
namespace traits = polyglot::schema::traits;

using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

using Frame = polyglot::schema::Frame<field::Start<'A'>, field::Length<3, 4, 1, U8>, field::Value<std::uint8_t, 10, size::Fixed<1>, U8>, field::Bytes<10, size::Fixed<0>>, field::Bytes<11, size::Remaining>, field::Checksum<3, 4, 1, std::uint8_t, U8, checksum8>, field::Stop<'\r'>, field::Delimiter<'\n'>>;

static_assert(traits::is_start<field::Start<'A'>>);
static_assert(traits::is_stop<field::Stop<'\r'>>);
static_assert(traits::is_delimiter<field::Delimiter<'\n'>>);
static_assert(traits::is_length_field<field::Length<3, 4, 1, U8>>);
static_assert(traits::is_checksum<field::Checksum<3, 4, 1, std::uint8_t, U8, checksum8>>);
static_assert(traits::is_bytes<field::Bytes<10, size::Remaining>>);
static_assert(traits::is_size_policy_fixed<typename field::Bytes<10, size::Fixed<0>>::SizePolicy>);
static_assert(traits::is_size_policy_dynamic<typename field::Bytes<12, size::Dynamic<1, U8>>::SizePolicy>);
static_assert(traits::is_size_policy_terminated<typename field::Bytes<13, size::Terminated<','>>::SizePolicy>);
static_assert(traits::is_size_policy_remaining<typename field::Bytes<11, size::Remaining>::SizePolicy>);
static_assert(!traits::is_size_policy_remaining<typename field::Bytes<10, size::Fixed<0>>::SizePolicy>);
static_assert(traits::is_bytes_id<10, field::Bytes<10, size::Fixed<0>>>);
static_assert(!traits::is_bytes_id<43, field::Bytes<10, size::Fixed<0>>>);
static_assert(traits::is_value<field::Value<std::uint8_t, 10, size::Fixed<1>, U8>>);
static_assert(traits::is_size_policy_remaining<typename field::Value<std::uint8_t, 10, size::Remaining, U8>::SizePolicy>);
static_assert(traits::is_value_id<10, field::Value<std::uint8_t, 10, size::Fixed<1>, U8>>);
static_assert(!traits::is_value_id<43, field::Value<std::uint8_t, 10, size::Fixed<1>, U8>>);

static_assert(traits::position_start<Frame> == 0);
static_assert(traits::position_stop<Frame> == 6);
static_assert(traits::position_delimiter<Frame> == 7);
static_assert(traits::position_length<Frame> == 1);
static_assert(traits::position_checksum<Frame> == 5);
static_assert(traits::position_bytes<10, Frame> == 3);
static_assert(traits::position_bytes<11, Frame> == 4);
static_assert(traits::position_bytes<43, Frame> == traits::npos);
static_assert(traits::position_value<10, Frame> == 2);
static_assert(traits::position_value<43, Frame> == traits::npos);
static_assert(traits::range<traits::position_length<Frame>, field::Start<'A'>, field::Length<3, 4, 1, U8>, field::Value<std::uint8_t, 10, size::Fixed<1>, U8>, field::Bytes<10, size::Fixed<0>>, field::Bytes<11, size::Remaining>, field::Checksum<3, 4, 1, std::uint8_t, U8, checksum8>, field::Stop<'\r'>, field::Delimiter<'\n'>>().first == 3);
static_assert(traits::length_covers<Frame, 3>);
static_assert(traits::length_covers<Frame, 4>);
static_assert(!traits::length_covers<Frame, 5>);
static_assert(!traits::length_covers<polyglot::schema::Frame<field::Bytes<1, size::Fixed<1>>>, 0>);

TEST_CASE("schema traits")
{
  Frame frame{{}, {}, {}, {}, {}, {}, {}, {}};
  CHECK(&traits::field_start(frame) == &std::get<0>(frame.fields));
  CHECK(&traits::field_stop(frame) == &std::get<6>(frame.fields));
  CHECK(&traits::field_delimiter(frame) == &std::get<7>(frame.fields));
  CHECK(&traits::field_length(frame) == &std::get<1>(frame.fields));
  CHECK(&traits::field_checksum(frame) == &std::get<5>(frame.fields));
  CHECK(&traits::field_bytes<10>(frame) == &std::get<3>(frame.fields));
  CHECK(&traits::field_bytes<11>(frame) == &std::get<4>(frame.fields));
  CHECK(&traits::field_value<10>(frame) == &std::get<2>(frame.fields));
}

TEST_CASE("schema Enum traits distinguish field kinds and preserve const references")
{
  using Status = field::Enum<int, 10, size::LongestMatch, field::Case<0>, field::Case<1, 'A'>>;
  using Frame = polyglot::schema::Frame<field::Bytes<10, size::Fixed<1>>, field::Value<std::uint8_t, 10, size::Fixed<1>, U8>, Status>;
  STATIC_REQUIRE(traits::is_enum<Status>);
  STATIC_REQUIRE_FALSE(traits::is_bytes<Status>);
  STATIC_REQUIRE_FALSE(traits::is_value<Status>);
  STATIC_REQUIRE(traits::is_enum_id<10, Status>);
  STATIC_REQUIRE_FALSE(traits::is_enum_id<11, Status>);
  STATIC_REQUIRE(traits::is_size_policy_shortest_match<size::ShortestMatch>);
  STATIC_REQUIRE(traits::is_size_policy_longest_match<size::LongestMatch>);
  STATIC_REQUIRE(traits::position_enum<10, Frame> == 2);
  STATIC_REQUIRE(traits::position_enum<11, Frame> == traits::npos);
  Frame frame{{}, {}, {}};
  STATIC_REQUIRE(std::is_same_v<decltype(traits::field_enum<10>(frame)), const Status&>);
  CHECK(&traits::field_enum<10>(frame) == &std::get<2>(frame.fields));
}
