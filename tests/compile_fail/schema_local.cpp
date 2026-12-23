#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/framing.hpp>
#include <polyglot/schema/policy/split.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include <cstdint>
#include <span>

namespace size = polyglot::size;
namespace split = polyglot::split;

using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;
using U16 = polyglot::codec::bin::IntegerLE<std::uint16_t>;
using Byte = polyglot::Bytes<size::Fixed<1>>;
using Quote = split::Quote<split::Sequence<0xAA, 0x00>>;

std::uint8_t checksum(std::span<const std::uint8_t>);

// Element size policies
#if defined(POLYGLOT_CASE_unknown_size_policy)
using Invalid = polyglot::Bytes<int>;
#elif defined(POLYGLOT_CASE_empty_terminator)
using Invalid = polyglot::Bytes<size::Terminated<>>;
#elif defined(POLYGLOT_CASE_zero_dynamic_prefix)
using Invalid = polyglot::Bytes<size::Dynamic<0, U8>>;
#elif defined(POLYGLOT_CASE_value_codec_type)
using Invalid = polyglot::Value<int, size::Fixed<1>, U8>;

// Enum cases
#elif defined(POLYGLOT_CASE_enum_no_cases)
using Invalid = polyglot::Enum<int, size::Fixed<1>>;
#elif defined(POLYGLOT_CASE_enum_wrong_type)
using Invalid = polyglot::Enum<int, size::Fixed<1>, polyglot::CaseByte<0u, 'A'>>;
#elif defined(POLYGLOT_CASE_enum_duplicate_value)
using Invalid = polyglot::Enum<int, size::Fixed<1>, polyglot::CaseByte<0, 'A'>, polyglot::CaseByte<0, 'B'>>;
#elif defined(POLYGLOT_CASE_enum_duplicate_sequence)
using Invalid = polyglot::Enum<int, size::Terminated<';'>, polyglot::CaseByte<0, 'A'>, polyglot::CaseByte<1, 'A'>>;
#elif defined(POLYGLOT_CASE_enum_duplicate_empty)
using Invalid = polyglot::Enum<int, size::Dynamic<1, U8>, polyglot::CaseByte<0>, polyglot::CaseByte<1>>;
#elif defined(POLYGLOT_CASE_enum_padded_collision)
using Invalid = polyglot::Enum<int, size::Fixed<4>, polyglot::CaseByte<0, 'A'>, polyglot::CaseByte<1, 'A', 0, 0>>;
#elif defined(POLYGLOT_CASE_enum_padded_empty_collision)
using Invalid = polyglot::Enum<int, size::Fixed<2>, polyglot::CaseByte<0>, polyglot::CaseByte<1, 0, 0>>;
#elif defined(POLYGLOT_CASE_enum_oversized)
using Invalid = polyglot::Enum<int, size::Fixed<2>, polyglot::CaseByte<0, 'A', 'B', 'C'>>;
#elif defined(POLYGLOT_CASE_enum_contains_terminator)
using Invalid = polyglot::Enum<int, size::Terminated<';'>, polyglot::CaseByte<0, 'A', ';', 'B'>>;
#elif defined(POLYGLOT_CASE_enum_joins_terminator)
using Invalid = polyglot::Enum<int, size::Terminated<'A', 'B', 'A'>, polyglot::CaseByte<0, 'A', 'B'>>;

// Framing field declarations
#elif defined(POLYGLOT_CASE_empty_start)
using Invalid = polyglot::Start<>;
#elif defined(POLYGLOT_CASE_empty_stop)
using Invalid = polyglot::Stop<>;
#elif defined(POLYGLOT_CASE_empty_delimiter)
using Invalid = polyglot::Delimiter<>;
#elif defined(POLYGLOT_CASE_zero_length_width)
using Invalid = polyglot::Length<1, 1, 0, U8>;
#elif defined(POLYGLOT_CASE_length_order)
using Invalid = polyglot::Length<1, 0, 1, U8>;
#elif defined(POLYGLOT_CASE_zero_checksum_width)
using Invalid = polyglot::Checksum<std::uint8_t, 0, 0, 0, U8, checksum>;
#elif defined(POLYGLOT_CASE_checksum_order)
using Invalid = polyglot::Checksum<std::uint8_t, 1, 1, 0, U8, checksum>;
#elif defined(POLYGLOT_CASE_checksum_codec_type)
using Invalid = polyglot::Checksum<std::uint8_t, 1, 0, 0, U16, checksum>;
#elif defined(POLYGLOT_CASE_checksum_calculation_type)
int wrong_checksum(std::span<const std::uint8_t>);
using Invalid = polyglot::Checksum<std::uint8_t, 1, 0, 0, U8, wrong_checksum>;

// Container composition
#elif defined(POLYGLOT_CASE_list_zero_capacity)
using Invalid = polyglot::List<Byte, 0, 0, size::ToRegionEnd, split::Implicit>;
#elif defined(POLYGLOT_CASE_list_count_order)
using Invalid = polyglot::List<Byte, 2, 1, size::Fixed<1>, split::Implicit>;
#elif defined(POLYGLOT_CASE_tuple_no_members)
using Invalid = polyglot::Tuple<size::ToRegionEnd, split::Implicit>;
#elif defined(POLYGLOT_CASE_field_as_tuple_element)
using Invalid = polyglot::Tuple<size::Fixed<1>, split::Implicit, Byte>;
#elif defined(POLYGLOT_CASE_field_as_list_element)
using Invalid = polyglot::List<polyglot::Field<1, Byte>, 1, 1, size::Fixed<1>, split::Implicit>;
#elif defined(POLYGLOT_CASE_framing_in_field)
using Invalid = polyglot::Field<1, polyglot::Stop<'!'>>;
#elif defined(POLYGLOT_CASE_framing_in_tuple)
using Invalid = polyglot::Tuple<size::Fixed<2>, split::Implicit, polyglot::Field<1, Byte>, polyglot::Stop<'!'>>;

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
#elif defined(POLYGLOT_CASE_empty_separator)
using Invalid = split::Delimited<>;
#else
#error Unknown local schema test
#endif

static_assert(sizeof(Invalid) > 0);
