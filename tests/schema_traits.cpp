
#include <polyglot/schema/traits/identity.hpp>
#include <polyglot/schema/fields/framing.hpp>
#include <polyglot/schema/fields/elements.hpp>
#include <polyglot/schema/fields/containers.hpp>
#include <catch2/catch_test_macros.hpp>

#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/schema/traits/size_policy.hpp>
#include <polyglot/schema/traits/position.hpp>
#include <polyglot/schema/traits/range.hpp>
#include <polyglot/schema/traits/suffix_width.hpp>
#include <polyglot/schema/check/wire_size.hpp>

#include "checksum.hpp"

#include <cstdint>

namespace check = polyglot::check;
namespace size = polyglot::size;
namespace traits = polyglot::traits;

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;

using frame_type = polyglot::frame<polyglot::start<'A'>, polyglot::length<3, 4, 1, u8>, polyglot::field<10, polyglot::value<std::uint8_t, size::fixed<1>, u8>>, polyglot::field<12, polyglot::bytes<size::fixed<1>>>, polyglot::field<11, polyglot::bytes<size::implicit>>, polyglot::checksum<std::uint8_t, 1, 3, 4, u8, checksum8>, polyglot::stop<'\r'>, polyglot::delimiter<'\n'>>;

static_assert(traits::is_start<polyglot::start<'A'>>);
static_assert(traits::is_stop<polyglot::stop<'\r'>>);
static_assert(traits::is_delimiter<polyglot::delimiter<'\n'>>);
static_assert(traits::is_length<polyglot::length<3, 4, 1, u8>>);
static_assert(traits::is_checksum<polyglot::checksum<std::uint8_t, 1, 3, 4, u8, checksum8>>);
static_assert(traits::is_bytes<polyglot::bytes<size::implicit>>);
static_assert(traits::is_size_policy_fixed<typename polyglot::field<10, polyglot::bytes<size::fixed<1>>>::size_policy_type>);
static_assert(traits::is_size_policy_dynamic<typename polyglot::field<12, polyglot::bytes<size::dynamic<1, u8>>>::size_policy_type>);
static_assert(traits::is_size_policy_terminated<typename polyglot::field<13, polyglot::bytes<size::terminated<','>>>::size_policy_type>);
static_assert(traits::is_size_policy_implicit<typename polyglot::field<11, polyglot::bytes<size::implicit>>::size_policy_type>);
static_assert(!traits::is_size_policy_implicit<typename polyglot::field<10, polyglot::bytes<size::fixed<1>>>::size_policy_type>);
static_assert(traits::is_field<polyglot::field<10, polyglot::bytes<size::fixed<1>>>>);
static_assert(traits::is_value<polyglot::value<std::uint8_t, size::fixed<1>, u8>>);
static_assert(traits::is_size_policy_implicit<typename polyglot::field<10, polyglot::value<std::uint8_t, size::implicit, u8>>::size_policy_type>);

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
static_assert(traits::range<traits::position_length<frame_type>, polyglot::start<'A'>, polyglot::length<3, 4, 1, u8>, polyglot::field<10, polyglot::value<std::uint8_t, size::fixed<1>, u8>>, polyglot::field<12, polyglot::bytes<size::fixed<1>>>, polyglot::field<11, polyglot::bytes<size::implicit>>, polyglot::checksum<std::uint8_t, 1, 3, 4, u8, checksum8>, polyglot::stop<'\r'>, polyglot::delimiter<'\n'>>().first == 3);

// A length ends every field it covers; fields outside its range end themselves.
static_assert(!traits::is_covered<2, frame_type> && traits::suffix_width<2, frame_type> == 0u);
static_assert(traits::is_covered<3, frame_type> && traits::suffix_width<3, frame_type> == 0u);
static_assert(traits::is_covered<4, frame_type> && traits::suffix_width<4, frame_type> == 0u);
static_assert(!traits::is_covered<5, frame_type> && traits::suffix_width<5, frame_type> == 0u);

// A size::implicit field reserves the fixed fields that precede its end; a fixed field reserves nothing.
using rest = polyglot::field<1, polyglot::bytes<size::implicit>>;
using pair = polyglot::field<2, polyglot::bytes<size::fixed<2>>>;
using length_bounded = polyglot::frame<polyglot::length<1, 2, 1, u8>, rest, pair, polyglot::stop<'!'>>;
using marker_bounded = polyglot::frame<rest, pair, polyglot::stop<'!'>>;
static_assert(traits::is_covered<1, length_bounded> && traits::suffix_width<1, length_bounded> == 2u);
static_assert(traits::is_covered<2, length_bounded> && traits::suffix_width<2, length_bounded> == 0u);
static_assert(traits::position_marker<marker_bounded> == 2 && !traits::is_covered<0, marker_bounded> && traits::suffix_width<0, marker_bounded> == 2u);
static_assert(!traits::is_covered<1, marker_bounded> && traits::suffix_width<1, marker_bounded> == 0u);

// A delimiter is the marker only without a stop. Without a marker, or with a field of unknown size before it, there is no end.
using prefixed = polyglot::field<4, polyglot::bytes<size::dynamic<1, u8>>>;
static_assert(traits::suffix_width<0, polyglot::frame<rest, pair, polyglot::delimiter<'!'>>> == 2u && traits::suffix_width<0, polyglot::frame<rest, polyglot::stop<'!'>, polyglot::delimiter<'!'>>> == 0u);
static_assert(!traits::suffix_width<0, polyglot::frame<rest, pair>>.has_value() && !traits::suffix_width<0, polyglot::frame<rest, prefixed, polyglot::stop<'!'>>>.has_value());

// A member of an implicit tuple leaves the fixed members behind it. A separator ends it otherwise.
static_assert(traits::member_suffix_width<polyglot::split::implicit, 0, rest, pair, pair>() == 4u && traits::member_suffix_width<polyglot::split::implicit, 0, pair, prefixed>() == 0u);
static_assert(!traits::member_suffix_width<polyglot::split::implicit, 0, rest, prefixed>().has_value());
static_assert(traits::member_suffix_width<polyglot::split::delimited<','>, 0, rest, prefixed>() == 0u);

// Contents takes its end like a size::implicit field if a message holds one, and otherwise only from a length.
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
static_assert(traits::is_open<open_contents> && !traits::is_open<fixed_contents>);
static_assert(traits::is_covered<1, length_message> && traits::suffix_width<1, length_message> == 3u);
static_assert(traits::is_covered<1, length_message_only> && traits::suffix_width<1, length_message_only> == 0u);
static_assert(traits::is_covered<1, length_message_fixed> && traits::suffix_width<1, length_message_fixed> == 0u);
static_assert(!traits::is_covered<0, marker_message> && traits::suffix_width<0, marker_message> == 3u);
static_assert(!traits::is_covered<0, marker_message_fixed> && traits::suffix_width<0, marker_message_fixed> == 0u);
static_assert(!traits::is_covered<0, endless_message> && !traits::suffix_width<0, endless_message>.has_value());

// A prefix limits the size of its element.
static_assert(check::measure_element<polyglot::bytes<size::dynamic<1, u8>>>().minimum == 1 && check::measure_element<polyglot::bytes<size::dynamic<1, u8>>>().maximum == 256);

// Markers are a part of the size. It is unknown whether a quotable element has them.
using quote = size::quote<size::sequence<'<', '<'>, size::sequence<'>'>>;
using number = polyglot::value<std::uint8_t, size::quoted<quote>, u8>;
using optional_number = polyglot::value<std::uint8_t, size::quotable<quote>, u8>;
static_assert(check::measure_element<number>().minimum == 4);
static_assert(check::measure_element<optional_number>().minimum == 1);

// A quotable field takes its end like size::implicit; a quoted one finds it itself.
using quotable_field = polyglot::field<1, polyglot::bytes<size::quotable<quote>>>;
using quoted_field = polyglot::field<1, polyglot::bytes<size::quoted<quote>>>;
static_assert(traits::is_open<quotable_field> && traits::suffix_width<0, polyglot::frame<quotable_field, pair, polyglot::stop<'!'>>> == 2u);
static_assert(!traits::is_open<quoted_field> && traits::suffix_width<0, polyglot::frame<quoted_field, pair, polyglot::stop<'!'>>> == 0u);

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
