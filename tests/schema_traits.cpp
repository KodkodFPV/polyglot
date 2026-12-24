
#include <polyglot/schema/traits/identity.hpp>
#include <polyglot/schema/fields/framing.hpp>
#include <polyglot/schema/fields/elements.hpp>
#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/schema/traits/size_policy.hpp>
#include <polyglot/schema/traits/position.hpp>
#include <polyglot/schema/traits/field.hpp>
#include <polyglot/schema/traits/range.hpp>
#include <polyglot/schema/traits/boundary.hpp>
#include <polyglot/schema/traits/wire_size.hpp>

#include "checksum.hpp"

#include <cstdint>
#include <type_traits>
#include <tuple>

namespace size = polyglot::size;
namespace traits = polyglot::traits;

using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;

using Frame = polyglot::Frame<polyglot::Start<'A'>, polyglot::Length<3, 4, 1, U8>, polyglot::Field<10, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>, polyglot::Field<12, polyglot::Bytes<size::Fixed<1>>>, polyglot::Field<11, polyglot::Bytes<size::ToRegionEnd>>, polyglot::Checksum<std::uint8_t, 1, 3, 4, U8, checksum8>, polyglot::Stop<'\r'>, polyglot::Delimiter<'\n'>>;

static_assert(traits::is_start<polyglot::Start<'A'>>);
static_assert(traits::is_stop<polyglot::Stop<'\r'>>);
static_assert(traits::is_delimiter<polyglot::Delimiter<'\n'>>);
static_assert(traits::is_length<polyglot::Length<3, 4, 1, U8>>);
static_assert(traits::is_checksum<polyglot::Checksum<std::uint8_t, 1, 3, 4, U8, checksum8>>);
static_assert(traits::is_bytes<polyglot::Bytes<size::ToRegionEnd>>);
static_assert(traits::is_size_policy_fixed<typename polyglot::Field<10, polyglot::Bytes<size::Fixed<1>>>::SizePolicyT>);
static_assert(traits::is_size_policy_dynamic<typename polyglot::Field<12, polyglot::Bytes<size::Dynamic<1, U8>>>::SizePolicyT>);
static_assert(traits::is_size_policy_terminated<typename polyglot::Field<13, polyglot::Bytes<size::Terminated<','>>>::SizePolicyT>);
static_assert(traits::is_size_policy_to_region_end<typename polyglot::Field<11, polyglot::Bytes<size::ToRegionEnd>>::SizePolicyT>);
static_assert(!traits::is_size_policy_to_region_end<typename polyglot::Field<10, polyglot::Bytes<size::Fixed<1>>>::SizePolicyT>);
static_assert(traits::is_field<polyglot::Field<10, polyglot::Bytes<size::Fixed<1>>>>);
static_assert(traits::is_value<polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>);
static_assert(traits::is_size_policy_to_region_end<typename polyglot::Field<10, polyglot::Value<std::uint8_t, size::ToRegionEnd, U8>>::SizePolicyT>);

static_assert(traits::position_start<Frame> == 0);
static_assert(traits::position_stop<Frame> == 6);
static_assert(traits::position_delimiter<Frame> == 7);
static_assert(traits::position_length<Frame> == 1);
static_assert(traits::position_checksum<Frame> == 5);
static_assert(traits::position_contents<Frame> == traits::npos);
static_assert(traits::position_contents<polyglot::Frame<polyglot::Start<'A'>, polyglot::Contents<polyglot::Content<polyglot::match::Always>>>> == 1);
static_assert(traits::position_id<12, Frame> == 3);
static_assert(traits::position_id<11, Frame> == 4);
static_assert(traits::position_id<43, Frame> == traits::npos);
static_assert(traits::position_id<10, Frame> == 2);
static_assert(traits::range<traits::position_length<Frame>, polyglot::Start<'A'>, polyglot::Length<3, 4, 1, U8>, polyglot::Field<10, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>, polyglot::Field<12, polyglot::Bytes<size::Fixed<1>>>, polyglot::Field<11, polyglot::Bytes<size::ToRegionEnd>>, polyglot::Checksum<std::uint8_t, 1, 3, 4, U8, checksum8>, polyglot::Stop<'\r'>, polyglot::Delimiter<'\n'>>().first == 3);

// A Length ends every field it covers; fields outside its range end themselves.
static_assert(traits::boundary<2, Frame>.end_field == traits::npos);
static_assert(traits::boundary<3, Frame>.end_field == 1 && traits::boundary<3, Frame>.reserved == 0);
static_assert(traits::boundary<4, Frame>.end_field == 1 && traits::boundary<4, Frame>.reserved == 0);
static_assert(traits::boundary<5, Frame>.end_field == traits::npos);

// A ToRegionEnd field reserves the fixed fields that precede its end; a fixed field reserves nothing.
using Rest = polyglot::Field<1, polyglot::Bytes<size::ToRegionEnd>>;
using Pair = polyglot::Field<2, polyglot::Bytes<size::Fixed<2>>>;
using LengthBounded = polyglot::Frame<polyglot::Length<1, 2, 1, U8>, Rest, Pair, polyglot::Stop<'!'>>;
using MarkerBounded = polyglot::Frame<Rest, Pair, polyglot::Stop<'!'>>;
static_assert(traits::boundary<1, LengthBounded>.end_field == 0 && traits::boundary<1, LengthBounded>.reserved == 2);
static_assert(traits::boundary<2, LengthBounded>.end_field == 0 && traits::boundary<2, LengthBounded>.reserved == 0);
static_assert(traits::boundary<0, MarkerBounded>.end_field == 2 && traits::boundary<0, MarkerBounded>.reserved == 2);
static_assert(traits::boundary<1, MarkerBounded>.end_field == traits::npos);

// A message field reserves the rest of its message and the frame fields before the same end.
using Message = polyglot::Content<polyglot::match::Always, Rest, Pair>;
using Triple = polyglot::Field<3, polyglot::Bytes<size::Fixed<3>>>;
using LengthMessage = polyglot::Frame<polyglot::Length<1, 2, 1, U8>, polyglot::Contents<Message>, Triple, polyglot::Stop<'!'>>;
using LengthMessageOnly = polyglot::Frame<polyglot::Length<1, 1, 1, U8>, polyglot::Contents<Message>, Triple, polyglot::Stop<'!'>>;
using MarkerMessage = polyglot::Frame<polyglot::Contents<Message>, Triple, polyglot::Stop<'!'>>;
using EndlessMessage = polyglot::Frame<polyglot::Contents<Message>, Triple>;
static_assert(traits::message_boundary<0, Message, LengthMessage>.end_field == 0 && traits::message_boundary<0, Message, LengthMessage>.reserved == 5);
static_assert(traits::message_boundary<1, Message, LengthMessage>.end_field == 0 && traits::message_boundary<1, Message, LengthMessage>.reserved == 0);
static_assert(traits::message_boundary<0, Message, LengthMessageOnly>.end_field == 0 && traits::message_boundary<0, Message, LengthMessageOnly>.reserved == 2);
static_assert(traits::message_boundary<0, Message, MarkerMessage>.end_field == 2 && traits::message_boundary<0, Message, MarkerMessage>.reserved == 5);
static_assert(traits::message_boundary<1, Message, MarkerMessage>.end_field == traits::npos);
static_assert(traits::message_boundary<0, Message, EndlessMessage>.end_field == traits::npos);

// A prefix limits the region it can fill, and leaves the rest of a known width to the content.
static_assert(traits::fits<polyglot::Bytes<size::Dynamic<1, U8>>>(256) && !traits::fits<polyglot::Bytes<size::Dynamic<1, U8>>>(257));
static_assert(traits::content_width<size::Dynamic<1, U8>>(4) == 3 && traits::content_width<size::Terminated<'\r', '\n'>>(4) == 2);

TEST_CASE("schema traits")
{
  Frame frame{{}, {}, {}, {}, {}, {}, {}, {}};
  CHECK(&traits::field_start(frame) == &std::get<0>(frame.fields));
  CHECK(&traits::field_stop(frame) == &std::get<6>(frame.fields));
  CHECK(&traits::field_delimiter(frame) == &std::get<7>(frame.fields));
  CHECK(&traits::field_length(frame) == &std::get<1>(frame.fields));
  CHECK(&traits::field_checksum(frame) == &std::get<5>(frame.fields));
  CHECK(&traits::field<12>(frame) == &std::get<3>(frame.fields));
  CHECK(&traits::field<11>(frame) == &std::get<4>(frame.fields));
  CHECK(&traits::field<10>(frame) == &std::get<2>(frame.fields));
}

TEST_CASE("schema Enum traits distinguish field kinds and preserve const references")
{
  using Status = polyglot::Field<10, polyglot::Enum<int, size::Terminated<';'>, polyglot::CaseByte<0>, polyglot::CaseByte<1, 'A'>>>;
  using Frame = polyglot::Frame<polyglot::Field<8, polyglot::Bytes<size::Fixed<1>>>, polyglot::Field<9, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>, Status>;
  STATIC_REQUIRE(traits::is_enum<typename Status::ElementT>);
  STATIC_REQUIRE_FALSE(traits::is_bytes<typename Status::ElementT>);
  STATIC_REQUIRE_FALSE(traits::is_value<typename Status::ElementT>);
  STATIC_REQUIRE(traits::position_id<10, Frame> == 2);
  STATIC_REQUIRE(traits::position_id<11, Frame> == traits::npos);
  Frame frame{{}, {}, {}};
  STATIC_REQUIRE(std::is_same_v<decltype(traits::field<10>(frame)), Status&>);
  CHECK(&traits::field<10>(frame) == &std::get<2>(frame.fields));
}
