
#include <polyglot/schema/traits/identity.hpp>
#include <polyglot/schema/fields/framing.hpp>
#include <polyglot/schema/fields/elements.hpp>
#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/schema/traits/size_policy.hpp>
#include <polyglot/schema/traits/openings.hpp>
#include <polyglot/schema/traits/position.hpp>
#include <polyglot/schema/traits/range.hpp>
#include <polyglot/schema/traits/boundary.hpp>
#include <polyglot/schema/traits/wire_size.hpp>

#include "checksum.hpp"

#include <cstdint>

namespace size = polyglot::size;
namespace traits = polyglot::traits;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;

using frame_type = polyglot::frame<polyglot::start<'A'>, polyglot::length<3, 4, 1, u8>, polyglot::field<10, polyglot::value<std::uint8_t, size::fixed<1>, u8>>, polyglot::field<12, polyglot::bytes<size::fixed<1>>>, polyglot::field<11, polyglot::bytes<size::to_region_end>>, polyglot::checksum<std::uint8_t, 1, 3, 4, u8, checksum8>, polyglot::stop<'\r'>, polyglot::delimiter<'\n'>>;

static_assert(traits::is_start<polyglot::start<'A'>>);
static_assert(traits::is_stop<polyglot::stop<'\r'>>);
static_assert(traits::is_delimiter<polyglot::delimiter<'\n'>>);
static_assert(traits::is_length<polyglot::length<3, 4, 1, u8>>);
static_assert(traits::is_checksum<polyglot::checksum<std::uint8_t, 1, 3, 4, u8, checksum8>>);
static_assert(traits::is_bytes<polyglot::bytes<size::to_region_end>>);
static_assert(traits::is_size_policy_fixed<typename polyglot::field<10, polyglot::bytes<size::fixed<1>>>::size_policy_type>);
static_assert(traits::is_size_policy_dynamic<typename polyglot::field<12, polyglot::bytes<size::dynamic<1, u8>>>::size_policy_type>);
static_assert(traits::is_size_policy_terminated<typename polyglot::field<13, polyglot::bytes<size::terminated<','>>>::size_policy_type>);
static_assert(traits::is_size_policy_to_region_end<typename polyglot::field<11, polyglot::bytes<size::to_region_end>>::size_policy_type>);
static_assert(!traits::is_size_policy_to_region_end<typename polyglot::field<10, polyglot::bytes<size::fixed<1>>>::size_policy_type>);
static_assert(traits::is_field<polyglot::field<10, polyglot::bytes<size::fixed<1>>>>);
static_assert(traits::is_value<polyglot::value<std::uint8_t, size::fixed<1>, u8>>);
static_assert(traits::is_size_policy_to_region_end<typename polyglot::field<10, polyglot::value<std::uint8_t, size::to_region_end, u8>>::size_policy_type>);

static_assert(traits::position_start<frame_type> == 0);
static_assert(traits::position_stop<frame_type> == 6);
static_assert(traits::position_delimiter<frame_type> == 7);
static_assert(traits::position_length<frame_type> == 1);
static_assert(traits::position_checksum<frame_type> == 5);
static_assert(traits::position_contents<frame_type> == traits::npos);
static_assert(traits::position_contents<polyglot::frame<polyglot::start<'A'>, polyglot::contents<polyglot::content<polyglot::match::always>>>> == 1);
static_assert(traits::position_id<12, frame_type> == 3);
static_assert(traits::position_id<11, frame_type> == 4);
static_assert(traits::position_id<43, frame_type> == traits::npos);
static_assert(traits::position_id<10, frame_type> == 2);
static_assert(traits::range<traits::position_length<frame_type>, polyglot::start<'A'>, polyglot::length<3, 4, 1, u8>, polyglot::field<10, polyglot::value<std::uint8_t, size::fixed<1>, u8>>, polyglot::field<12, polyglot::bytes<size::fixed<1>>>, polyglot::field<11, polyglot::bytes<size::to_region_end>>, polyglot::checksum<std::uint8_t, 1, 3, 4, u8, checksum8>, polyglot::stop<'\r'>, polyglot::delimiter<'\n'>>().first == 3);

// A length ends every field it covers; fields outside its range end themselves.
static_assert(traits::field_boundary<2, frame_type>.end_field == traits::npos);
static_assert(traits::field_boundary<3, frame_type>.end_field == 1 && traits::field_boundary<3, frame_type>.reserved == 0);
static_assert(traits::field_boundary<4, frame_type>.end_field == 1 && traits::field_boundary<4, frame_type>.reserved == 0);
static_assert(traits::field_boundary<5, frame_type>.end_field == traits::npos);

// A to_region_end field reserves the fixed fields that precede its end; a fixed field reserves nothing.
using rest = polyglot::field<1, polyglot::bytes<size::to_region_end>>;
using pair = polyglot::field<2, polyglot::bytes<size::fixed<2>>>;
using length_bounded = polyglot::frame<polyglot::length<1, 2, 1, u8>, rest, pair, polyglot::stop<'!'>>;
using marker_bounded = polyglot::frame<rest, pair, polyglot::stop<'!'>>;
static_assert(traits::field_boundary<1, length_bounded>.end_field == 0 && traits::field_boundary<1, length_bounded>.reserved == 2);
static_assert(traits::field_boundary<2, length_bounded>.end_field == 0 && traits::field_boundary<2, length_bounded>.reserved == 0);
static_assert(traits::field_boundary<0, marker_bounded>.end_field == 2 && traits::field_boundary<0, marker_bounded>.reserved == 2);
static_assert(traits::field_boundary<1, marker_bounded>.end_field == traits::npos);

// Contents takes its end like a to_region_end field if a message holds one, and otherwise only from a length.
using message = polyglot::content<polyglot::match::always, rest, pair>;
using fixed_message = polyglot::content<polyglot::match::equals<9, 1>, pair>;
using triple = polyglot::field<3, polyglot::bytes<size::fixed<3>>>;
using open_contents = polyglot::contents<fixed_message, message>;
using fixed_contents = polyglot::contents<fixed_message>;
using length_message = polyglot::frame<polyglot::length<1, 2, 1, u8>, open_contents, triple, polyglot::stop<'!'>>;
using length_message_only = polyglot::frame<polyglot::length<1, 1, 1, u8>, open_contents, triple, polyglot::stop<'!'>>;
using length_message_fixed = polyglot::frame<polyglot::length<1, 2, 1, u8>, fixed_contents, triple, polyglot::stop<'!'>>;
using marker_message = polyglot::frame<open_contents, triple, polyglot::stop<'!'>>;
using marker_message_fixed = polyglot::frame<fixed_contents, triple, polyglot::stop<'!'>>;
using endless_message = polyglot::frame<open_contents, triple>;
static_assert(traits::field_boundary<1, length_message>.end_field == 0 && traits::field_boundary<1, length_message>.reserved == 3);
static_assert(traits::field_boundary<1, length_message_only>.end_field == 0 && traits::field_boundary<1, length_message_only>.reserved == 0);
static_assert(traits::field_boundary<1, length_message_fixed>.end_field == 0 && traits::field_boundary<1, length_message_fixed>.reserved == 0);
static_assert(traits::field_boundary<0, marker_message>.end_field == 2 && traits::field_boundary<0, marker_message>.reserved == 3);
static_assert(traits::field_boundary<0, marker_message_fixed>.end_field == traits::npos);
static_assert(traits::field_boundary<0, endless_message>.end_field == traits::npos);

// A prefix limits the region it can fill, and leaves the rest of a known width to the content.
static_assert(traits::fits<polyglot::bytes<size::dynamic<1, u8>>>(256) && !traits::fits<polyglot::bytes<size::dynamic<1, u8>>>(257));
static_assert(traits::content_width<size::dynamic<1, u8>>(4) == 3 && traits::content_width<size::terminated<'\r', '\n'>>(4) == 2);

// Markers take a part of a known width. It is unknown whether a quotable element has them.
using quote = size::quote<size::sequence<'<', '<'>, size::sequence<'>'>>;
using number = polyglot::value<std::uint8_t, size::quoted<quote>, u8>;
using optional_number = polyglot::value<std::uint8_t, size::quotable<quote>, u8>;
static_assert(traits::fits<number>(4) && !traits::fits<number>(1) && !traits::fits<number>(3));
static_assert(traits::fits<optional_number>(4) && traits::fits<optional_number>(1) && !traits::fits<optional_number>(3));
static_assert(traits::content_width<size::quoted<quote>>(5) == 2 && traits::content_width<size::quotable<quote>>(5) == traits::unbounded);
static_assert(traits::measure_element<number>().minimum == 4 && !traits::measure_element<number>().exact);
static_assert(traits::measure_element<optional_number>().minimum == 1);

// A quotable field takes its end like to_region_end; a quoted one finds it itself.
using quotable_field = polyglot::field<1, polyglot::bytes<size::quotable<quote>>>;
using quoted_field = polyglot::field<1, polyglot::bytes<size::quoted<quote>>>;
static_assert(traits::field_boundary<0, polyglot::frame<quotable_field, pair, polyglot::stop<'!'>>>.end_field == 2 && traits::field_boundary<0, polyglot::frame<quotable_field, pair, polyglot::stop<'!'>>>.reserved == 2);
static_assert(traits::field_boundary<0, polyglot::frame<quoted_field, pair, polyglot::stop<'!'>>>.end_field == traits::npos);

// An element starts with its own opening markers and those of its first members, unless a prefix or a mandatory marker stands before them.
using brackets = size::quote<size::sequence<'['>, size::sequence<']'>>;
template<typename Policy>
using group = polyglot::list<number, 0, 2, Policy, polyglot::split::implicit>;
using entry = polyglot::tuple<size::to_region_end, polyglot::split::implicit, polyglot::field<1, group<size::quotable<brackets>>>, pair>;
static_assert(traits::openings<entry>.size() == 2 && traits::openings<entry>[0][0] == '[' && traits::openings<entry>[1][0] == '<');
static_assert(traits::openings<group<size::terminated<0>>>.size() == 1 && traits::openings<group<size::dynamic<1, u8>>>.empty());
static_assert(traits::openings<group<size::quoted<brackets>>>.size() == 1 && traits::openings<group<size::quoted<brackets>>>[0][0] == '[');
static_assert(traits::openings<polyglot::bytes<size::to_region_end>>.empty());

// An empty case lets the next member start in its place, but only up to the first member that occupies bytes, and never before a separator.
using key = polyglot::field<3, polyglot::enumeration<int, size::matched, polyglot::case_str<1, "A">, polyglot::case_str<0, "">>>;
using letter = polyglot::field<4, polyglot::enumeration<int, size::matched, polyglot::case_str<1, "A">>>;
template<typename Split, typename... Fields>
using record = polyglot::tuple<size::to_region_end, Split, Fields...>;
static_assert(traits::openings<record<polyglot::split::implicit, key, polyglot::field<1, number>, polyglot::field<2, group<size::quoted<brackets>>>>>.size() == 1);
static_assert(traits::openings<record<polyglot::split::implicit, key, polyglot::field<1, number>>>[0][0] == '<');
using second_key = polyglot::field<5, polyglot::enumeration<int, size::matched, polyglot::case_str<1, "B">, polyglot::case_str<0, "">>>;
static_assert(traits::openings<record<polyglot::split::implicit, key, second_key, polyglot::field<1, number>>>.size() == 1);
static_assert(traits::openings<record<polyglot::split::implicit, letter, polyglot::field<1, number>>>.empty());
static_assert(traits::openings<record<polyglot::split::delimited<','>, key, polyglot::field<1, number>>>.empty());

TEST_CASE("schema enumeration traits distinguish field kinds")
{
  using status = polyglot::field<10, polyglot::enumeration<int, size::terminated<';'>, polyglot::case_byte<0>, polyglot::case_byte<1, 'A'>>>;
  using frame_type = polyglot::frame<polyglot::field<8, polyglot::bytes<size::fixed<1>>>, polyglot::field<9, polyglot::value<std::uint8_t, size::fixed<1>, u8>>, status>;
  STATIC_REQUIRE(traits::is_enum<typename status::element_type>);
  STATIC_REQUIRE_FALSE(traits::is_bytes<typename status::element_type>);
  STATIC_REQUIRE_FALSE(traits::is_value<typename status::element_type>);
  STATIC_REQUIRE(traits::position_id<10, frame_type> == 2);
  STATIC_REQUIRE(traits::position_id<11, frame_type> == traits::npos);
}
