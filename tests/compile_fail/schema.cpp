#include <polyglot/schema/check/structure.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include <cstdint>
#include <type_traits>
#include <span>

namespace field = polyglot::schema::field;
namespace size = polyglot::schema::size;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;
using Byte = field::Bytes<1, size::Fixed<1>>;
using Remaining = field::Bytes<1, size::Remaining>;
using Value = field::Value<std::uint8_t, 1, size::Fixed<1>, U8>;
using Enum = field::Enum<int, 1, size::Fixed<1>, field::Case<0, 'A'>>;

std::uint8_t checksum(std::span<const std::uint8_t>) { return 0; }

template<typename... Fields>
using Frame = polyglot::schema::Frame<Fields...>;

#if defined(POLYGLOT_CASE_empty_frame)
using Invalid = Frame<>;
#elif defined(POLYGLOT_CASE_unsupported_field)
using Invalid = Frame<int>;
#elif defined(POLYGLOT_CASE_zero_fixed)
using Invalid = Frame<field::Bytes<1, size::Fixed<0>>>;
#elif defined(POLYGLOT_CASE_zero_fixed_multiple)
using Invalid = Frame<field::Bytes<1, size::Fixed<0>>, field::Enum<int, 1, size::Fixed<0>, field::Case<0>>>;
#elif defined(POLYGLOT_CASE_duplicate_start)
using Invalid = Frame<field::Start<'A'>, field::Start<'B'>>;
#elif defined(POLYGLOT_CASE_duplicate_stop)
using Invalid = Frame<field::Stop<'A'>, field::Stop<'B'>>;
#elif defined(POLYGLOT_CASE_duplicate_delimiter)
using Invalid = Frame<field::Delimiter<'A'>, field::Delimiter<'B'>>;
#elif defined(POLYGLOT_CASE_duplicate_length)
using Invalid = Frame<field::Length<0, 0, 1, U8>, field::Length<0, 0, 1, U8>>;
#elif defined(POLYGLOT_CASE_duplicate_checksum)
using Invalid = Frame<Byte, field::Checksum<0, 0, 1, std::uint8_t, U8, checksum>, field::Checksum<0, 0, 1, std::uint8_t, U8, checksum>>;
#elif defined(POLYGLOT_CASE_start_order)
using Invalid = Frame<Byte, field::Start<'A'>>;
#elif defined(POLYGLOT_CASE_stop_order)
using Invalid = Frame<field::Stop<'A'>, Byte>;
#elif defined(POLYGLOT_CASE_delimiter_order)
using Invalid = Frame<field::Delimiter<'A'>, Byte>;
#elif defined(POLYGLOT_CASE_duplicate_bytes_id)
using Invalid = Frame<Byte, field::Bytes<1, size::Fixed<2>>>;
#elif defined(POLYGLOT_CASE_duplicate_value_id)
using Invalid = Frame<Value, Value>;
#elif defined(POLYGLOT_CASE_duplicate_enum_id)
using Invalid = Frame<Enum, Enum>;
#elif defined(POLYGLOT_CASE_length_from)
using Invalid = Frame<field::Length<2, 2, 1, U8>, Byte>;
#elif defined(POLYGLOT_CASE_length_to)
using Invalid = Frame<field::Length<0, 2, 1, U8>, Byte>;
#elif defined(POLYGLOT_CASE_length_order)
using Invalid = Frame<field::Length<1, 0, 1, U8>, Byte>;
#elif defined(POLYGLOT_CASE_checksum_from)
using Invalid = Frame<field::Checksum<2, 2, 1, std::uint8_t, U8, checksum>, Byte>;
#elif defined(POLYGLOT_CASE_checksum_to)
using Invalid = Frame<field::Checksum<1, 2, 1, std::uint8_t, U8, checksum>, Byte>;
#elif defined(POLYGLOT_CASE_checksum_order)
using Invalid = Frame<field::Checksum<2, 1, 1, std::uint8_t, U8, checksum>, Byte, Value>;
#elif defined(POLYGLOT_CASE_checksum_self)
using Invalid = Frame<field::Checksum<0, 1, 1, std::uint8_t, U8, checksum>, Byte>;
#elif defined(POLYGLOT_CASE_remaining_unbounded)
using Invalid = Frame<Remaining>;
#elif defined(POLYGLOT_CASE_remaining_multiple)
using Invalid = Frame<Remaining, field::Value<std::uint8_t, 1, size::Remaining, U8>, field::Stop<'!'>>;
#elif defined(POLYGLOT_CASE_remaining_variable_suffix)
using Invalid = Frame<Remaining, field::Bytes<2, size::Dynamic<1, U8>>, field::Stop<'!'>>;
#elif defined(POLYGLOT_CASE_remaining_length_after)
using Invalid = Frame<Remaining, field::Length<0, 0, 1, U8>>;
#elif defined(POLYGLOT_CASE_remaining_length_outside)
using Invalid = Frame<field::Length<0, 0, 1, U8>, Remaining>;
#elif defined(POLYGLOT_CASE_enum_duplicate_value)
using Invalid = Frame<field::Enum<int, 1, size::LongestMatch, field::Case<0, 'A'>, field::Case<0, 'B'>>>;
#elif defined(POLYGLOT_CASE_enum_duplicate_sequence)
using Invalid = Frame<field::Enum<int, 1, size::LongestMatch, field::Case<0, 'A'>, field::Case<1, 'A'>>>;
#elif defined(POLYGLOT_CASE_enum_duplicate_empty)
using Invalid = Frame<field::Enum<int, 1, size::ShortestMatch, field::Case<0>, field::Case<1>>>;
#elif defined(POLYGLOT_CASE_enum_padded_collision)
using Invalid = Frame<field::Enum<int, 1, size::Fixed<4>, field::Case<0, 'A'>, field::Case<1, 'A', 0, 0>>>;
#elif defined(POLYGLOT_CASE_enum_padded_empty_collision)
using Invalid = Frame<field::Enum<int, 1, size::Fixed<2>, field::Case<0>, field::Case<1, 0, 0>>>;
#elif defined(POLYGLOT_CASE_enum_oversized)
using Invalid = Frame<field::Enum<int, 1, size::Fixed<2>, field::Case<0, 'A', 'B', 'C'>>>;
#elif defined(POLYGLOT_CASE_enum_zero_width_sequence)
using Invalid = Frame<field::Enum<int, 1, size::Fixed<0>, field::Case<0, 0>>, field::Stop<'!'>>;
#elif defined(POLYGLOT_CASE_enum_no_cases)
using Invalid = Frame<field::Enum<int, 1, size::Fixed<1>>>;
#elif defined(POLYGLOT_CASE_enum_wrong_type)
using Invalid = Frame<field::Enum<int, 1, size::Fixed<1>, field::Case<0u, 'A'>>>;
#elif defined(POLYGLOT_CASE_bytes_shortest)
using Invalid = Frame<field::Bytes<1, size::ShortestMatch>>;
#elif defined(POLYGLOT_CASE_bytes_longest)
using Invalid = Frame<field::Bytes<1, size::LongestMatch>>;
#elif defined(POLYGLOT_CASE_value_shortest)
using Invalid = Frame<field::Value<std::uint8_t, 1, size::ShortestMatch, U8>>;
#elif defined(POLYGLOT_CASE_value_longest)
using Invalid = Frame<field::Value<std::uint8_t, 1, size::LongestMatch, U8>>;
#elif defined(POLYGLOT_CASE_unknown_size_policy)
using Invalid = Frame<field::Bytes<1, int>>;
#elif defined(POLYGLOT_CASE_empty_start)
using Invalid = Frame<field::Start<>, Byte>;
#elif defined(POLYGLOT_CASE_empty_stop)
using Invalid = Frame<Byte, field::Stop<>>;
#elif defined(POLYGLOT_CASE_empty_delimiter)
using Invalid = Frame<Byte, field::Delimiter<>>;
#elif defined(POLYGLOT_CASE_empty_terminator)
using Invalid = Frame<field::Bytes<1, size::Terminated<>>>;
#elif defined(POLYGLOT_CASE_zero_dynamic_prefix)
using Invalid = Frame<field::Bytes<1, size::Dynamic<0, U8>>>;
#elif defined(POLYGLOT_CASE_zero_length_width)
using Invalid = Frame<field::Length<1, 1, 0, U8>, Byte>;
#elif defined(POLYGLOT_CASE_zero_checksum_width)
using Invalid = Frame<Byte, field::Checksum<0, 0, 0, std::uint8_t, U8, checksum>>;
#elif defined(POLYGLOT_CASE_value_codec_type)
using Invalid = Frame<field::Value<int, 1, size::Fixed<1>, U8>>;
#elif defined(POLYGLOT_CASE_checksum_codec_type)
using Invalid = Frame<Byte, field::Checksum<0, 0, 1, std::uint8_t, polyglot::codec::bin::IntegerLE<std::uint16_t>, checksum>>;
#elif defined(POLYGLOT_CASE_checksum_calculation_type)
int wrong_checksum(std::span<const std::uint8_t>) { return 0; }
using Invalid = Frame<Byte, field::Checksum<0, 0, 1, std::uint8_t, U8, wrong_checksum>>;
#else
#error Unknown negative schema test
#endif

static_assert((polyglot::schema::check::validate_structure(std::type_identity<Invalid>{}), true));
