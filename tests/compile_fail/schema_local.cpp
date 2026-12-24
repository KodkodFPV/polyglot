#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/fields/framing.hpp>
#include <polyglot/schema/policy/match.hpp>
#include <polyglot/schema/policy/split.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include <cstdint>
#include <span>

namespace match = polyglot::match;
namespace size = polyglot::size;
namespace split = polyglot::split;

using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;
using Byte = polyglot::Bytes<size::Fixed<1>>;
using Quote = split::Quote<split::Sequence<0xAA, 0x00>>;

std::uint8_t checksum(std::span<const std::uint8_t>);

// Enum cases
#if defined(POLYGLOT_CASE_enum_duplicate_value)
using Invalid = polyglot::Enum<int, size::Fixed<1>, polyglot::CaseByte<0, 'A'>, polyglot::CaseByte<0, 'B'>>;
#elif defined(POLYGLOT_CASE_enum_duplicate_sequence)
using Invalid = polyglot::Enum<int, size::Terminated<';'>, polyglot::CaseByte<0, 'A'>, polyglot::CaseByte<1, 'A'>>;
#elif defined(POLYGLOT_CASE_enum_padded_collision)
using Invalid = polyglot::Enum<int, size::Fixed<4>, polyglot::CaseByte<0, 'A'>, polyglot::CaseByte<1, 'A', 0, 0>>;
#elif defined(POLYGLOT_CASE_enum_oversized)
using Invalid = polyglot::Enum<int, size::Fixed<2>, polyglot::CaseByte<0, 'A', 'B', 'C'>>;
#elif defined(POLYGLOT_CASE_enum_contains_terminator)
using Invalid = polyglot::Enum<int, size::Terminated<';'>, polyglot::CaseByte<0, 'A', ';', 'B'>>;
#elif defined(POLYGLOT_CASE_enum_joins_terminator)
using Invalid = polyglot::Enum<int, size::Terminated<'A', 'B', 'A'>, polyglot::CaseByte<0, 'A', 'B'>>;

// Framing field declarations
#elif defined(POLYGLOT_CASE_length_order)
using Invalid = polyglot::Length<1, 0, 1, U8>;
#elif defined(POLYGLOT_CASE_checksum_order)
using Invalid = polyglot::Checksum<std::uint8_t, 1, 1, 0, U8, checksum>;

// Container composition
#elif defined(POLYGLOT_CASE_list_zero_capacity)
using Invalid = polyglot::List<Byte, 0, 0, size::ToRegionEnd, split::Implicit>;
#elif defined(POLYGLOT_CASE_list_count_order)
using Invalid = polyglot::List<Byte, 2, 1, size::Fixed<1>, split::Implicit>;
#elif defined(POLYGLOT_CASE_tuple_no_members)
using Invalid = polyglot::Tuple<size::ToRegionEnd, split::Implicit>;

// Messages and match policies
#elif defined(POLYGLOT_CASE_content_field_ids)
using Invalid = polyglot::Content<match::Always, polyglot::Field<1, Byte>, polyglot::Field<1, Byte>>;
#elif defined(POLYGLOT_CASE_match_repeated_field)
using Invalid = match::All<match::Equals<1, 1>, match::Equals<1, 2>>;
#elif defined(POLYGLOT_CASE_contents_repeated_key)
using Invalid = polyglot::Contents<polyglot::Content<match::Equals<1, 1>>, polyglot::Content<match::Equals<1, 1u>, polyglot::Field<2, Byte>>>;
#elif defined(POLYGLOT_CASE_contents_general_first)
using Invalid = polyglot::Contents<polyglot::Content<match::Equals<1, 1>>, polyglot::Content<match::All<match::Equals<2, 7>, match::Equals<1, 1>>>>;
#elif defined(POLYGLOT_CASE_contents_always_first)
using Invalid = polyglot::Contents<polyglot::Content<match::Always>, polyglot::Content<match::Equals<1, 1>>>;

// Split policies
#elif defined(POLYGLOT_CASE_quote_duplicate_marker)
using Invalid = split::Quoted<split::Implicit, Quote, Quote>;
#elif defined(POLYGLOT_CASE_quote_duplicate_marker_escape)
using OtherEscape = split::Quote<split::Sequence<0xAAu, '\0'>, split::Sequence<0x7D>>;
using Invalid = split::Quoted<split::Fixed<8>, Quote, OtherEscape>;
#elif defined(POLYGLOT_CASE_quote_separator_marker)
using Other = split::Quote<split::Sequence<0xAA>>;
using Invalid = split::Quoted<split::Delimited<0xAAu, '\0'>, Other, Quote>;
#elif defined(POLYGLOT_CASE_quote_empty_marker)
using Invalid = split::Quote<split::Sequence<>>;
#else
#error Unknown local schema test
#endif

static_assert(sizeof(Invalid) > 0);
