#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/check/structure.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include <cstdint>
#include <type_traits>
#include <span>

namespace size = polyglot::size;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;
using Byte = polyglot::Field<1, polyglot::Bytes<size::Fixed<1>>>;
using ToRegionEnd = polyglot::Field<1, polyglot::Bytes<size::ToRegionEnd>>;
using Value = polyglot::Field<1, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>;
using Enum = polyglot::Field<1, polyglot::Enum<int, size::Fixed<1>, polyglot::CaseByte<0, 'A'>>>;

std::uint8_t checksum(std::span<const std::uint8_t>) { return 0; }

template<typename... Fields>
using Frame = polyglot::Frame<Fields...>;

#if defined(POLYGLOT_CASE_empty_frame)
using Invalid = Frame<>;
#elif defined(POLYGLOT_CASE_unsupported_field)
using Invalid = Frame<int>;
#elif defined(POLYGLOT_CASE_unwrapped_element)
using Invalid = Frame<polyglot::Bytes<size::Fixed<1>>>;
#elif defined(POLYGLOT_CASE_list_parsing_not_implemented)
struct SplitPolicy {};
using Invalid = Frame<polyglot::Field<1, polyglot::List<polyglot::Bytes<size::Fixed<1>>, 2, size::Fixed<2>, SplitPolicy>>>;
#elif defined(POLYGLOT_CASE_duplicate_start)
using Invalid = Frame<polyglot::Start<'A'>, polyglot::Start<'B'>>;
#elif defined(POLYGLOT_CASE_duplicate_stop)
using Invalid = Frame<polyglot::Stop<'A'>, polyglot::Stop<'B'>>;
#elif defined(POLYGLOT_CASE_duplicate_delimiter)
using Invalid = Frame<polyglot::Delimiter<'A'>, polyglot::Delimiter<'B'>>;
#elif defined(POLYGLOT_CASE_duplicate_length)
using Invalid = Frame<polyglot::Length<0, 0, 1, U8>, polyglot::Length<0, 0, 1, U8>>;
#elif defined(POLYGLOT_CASE_duplicate_checksum)
using Invalid = Frame<Byte, polyglot::Checksum<std::uint8_t, 1, 0, 0, U8, checksum>, polyglot::Checksum<std::uint8_t, 1, 0, 0, U8, checksum>>;
#elif defined(POLYGLOT_CASE_start_order)
using Invalid = Frame<Byte, polyglot::Start<'A'>>;
#elif defined(POLYGLOT_CASE_stop_order)
using Invalid = Frame<polyglot::Stop<'A'>, Byte>;
#elif defined(POLYGLOT_CASE_delimiter_order)
using Invalid = Frame<polyglot::Delimiter<'A'>, Byte>;
#elif defined(POLYGLOT_CASE_duplicate_bytes_id)
using Invalid = Frame<Byte, polyglot::Field<1, polyglot::Bytes<size::Fixed<2>>>>;
#elif defined(POLYGLOT_CASE_duplicate_value_id)
using Invalid = Frame<Value, Value>;
#elif defined(POLYGLOT_CASE_duplicate_enum_id)
using Invalid = Frame<Enum, Enum>;
#elif defined(POLYGLOT_CASE_length_from)
using Invalid = Frame<polyglot::Length<2, 2, 1, U8>, Byte>;
#elif defined(POLYGLOT_CASE_length_to)
using Invalid = Frame<polyglot::Length<0, 2, 1, U8>, Byte>;
#elif defined(POLYGLOT_CASE_length_order)
using Invalid = Frame<polyglot::Length<1, 0, 1, U8>, Byte>;
#elif defined(POLYGLOT_CASE_checksum_from)
using Invalid = Frame<polyglot::Checksum<std::uint8_t, 1, 2, 2, U8, checksum>, Byte>;
#elif defined(POLYGLOT_CASE_checksum_to)
using Invalid = Frame<polyglot::Checksum<std::uint8_t, 1, 1, 2, U8, checksum>, Byte>;
#elif defined(POLYGLOT_CASE_checksum_order)
using Invalid = Frame<polyglot::Checksum<std::uint8_t, 1, 2, 1, U8, checksum>, Byte, Value>;
#elif defined(POLYGLOT_CASE_checksum_self)
using Invalid = Frame<polyglot::Checksum<std::uint8_t, 1, 0, 1, U8, checksum>, Byte>;
#elif defined(POLYGLOT_CASE_to_region_end_unbounded)
using Invalid = Frame<ToRegionEnd>;
#elif defined(POLYGLOT_CASE_to_region_end_multiple)
using Invalid = Frame<ToRegionEnd, polyglot::Field<1, polyglot::Value<std::uint8_t, size::ToRegionEnd, U8>>, polyglot::Stop<'!'>>;
#elif defined(POLYGLOT_CASE_to_region_end_variable_suffix)
using Invalid = Frame<ToRegionEnd, polyglot::Field<2, polyglot::Bytes<size::Dynamic<1, U8>>>, polyglot::Stop<'!'>>;
#elif defined(POLYGLOT_CASE_to_region_end_length_after)
using Invalid = Frame<ToRegionEnd, polyglot::Length<0, 0, 1, U8>>;
#elif defined(POLYGLOT_CASE_to_region_end_length_outside)
using Invalid = Frame<polyglot::Length<0, 0, 1, U8>, ToRegionEnd>;
#elif defined(POLYGLOT_CASE_enum_duplicate_value)
using Invalid = Frame<polyglot::Field<1, polyglot::Enum<int, size::LongestMatch, polyglot::CaseByte<0, 'A'>, polyglot::CaseByte<0, 'B'>>>>;
#elif defined(POLYGLOT_CASE_enum_duplicate_sequence)
using Invalid = Frame<polyglot::Field<1, polyglot::Enum<int, size::LongestMatch, polyglot::CaseByte<0, 'A'>, polyglot::CaseByte<1, 'A'>>>>;
#elif defined(POLYGLOT_CASE_enum_duplicate_empty)
using Invalid = Frame<polyglot::Field<1, polyglot::Enum<int, size::ShortestMatch, polyglot::CaseByte<0>, polyglot::CaseByte<1>>>>;
#elif defined(POLYGLOT_CASE_enum_padded_collision)
using Invalid = Frame<polyglot::Field<1, polyglot::Enum<int, size::Fixed<4>, polyglot::CaseByte<0, 'A'>, polyglot::CaseByte<1, 'A', 0, 0>>>>;
#elif defined(POLYGLOT_CASE_enum_padded_empty_collision)
using Invalid = Frame<polyglot::Field<1, polyglot::Enum<int, size::Fixed<2>, polyglot::CaseByte<0>, polyglot::CaseByte<1, 0, 0>>>>;
#elif defined(POLYGLOT_CASE_enum_oversized)
using Invalid = Frame<polyglot::Field<1, polyglot::Enum<int, size::Fixed<2>, polyglot::CaseByte<0, 'A', 'B', 'C'>>>>;
#elif defined(POLYGLOT_CASE_enum_no_cases)
using Invalid = Frame<polyglot::Field<1, polyglot::Enum<int, size::Fixed<1>>>>;
#elif defined(POLYGLOT_CASE_enum_wrong_type)
using Invalid = Frame<polyglot::Field<1, polyglot::Enum<int, size::Fixed<1>, polyglot::CaseByte<0u, 'A'>>>>;
#elif defined(POLYGLOT_CASE_bytes_shortest)
using Invalid = Frame<polyglot::Field<1, polyglot::Bytes<size::ShortestMatch>>>;
#elif defined(POLYGLOT_CASE_bytes_longest)
using Invalid = Frame<polyglot::Field<1, polyglot::Bytes<size::LongestMatch>>>;
#elif defined(POLYGLOT_CASE_value_shortest)
using Invalid = Frame<polyglot::Field<1, polyglot::Value<std::uint8_t, size::ShortestMatch, U8>>>;
#elif defined(POLYGLOT_CASE_value_longest)
using Invalid = Frame<polyglot::Field<1, polyglot::Value<std::uint8_t, size::LongestMatch, U8>>>;
#elif defined(POLYGLOT_CASE_unknown_size_policy)
using Invalid = Frame<polyglot::Field<1, polyglot::Bytes<int>>>;
#elif defined(POLYGLOT_CASE_empty_start)
using Invalid = Frame<polyglot::Start<>, Byte>;
#elif defined(POLYGLOT_CASE_empty_stop)
using Invalid = Frame<Byte, polyglot::Stop<>>;
#elif defined(POLYGLOT_CASE_empty_delimiter)
using Invalid = Frame<Byte, polyglot::Delimiter<>>;
#elif defined(POLYGLOT_CASE_empty_terminator)
using Invalid = Frame<polyglot::Field<1, polyglot::Bytes<size::Terminated<>>>>;
#elif defined(POLYGLOT_CASE_zero_dynamic_prefix)
using Invalid = Frame<polyglot::Field<1, polyglot::Bytes<size::Dynamic<0, U8>>>>;
#elif defined(POLYGLOT_CASE_zero_length_width)
using Invalid = Frame<polyglot::Length<1, 1, 0, U8>, Byte>;
#elif defined(POLYGLOT_CASE_zero_checksum_width)
using Invalid = Frame<Byte, polyglot::Checksum<std::uint8_t, 0, 0, 0, U8, checksum>>;
#elif defined(POLYGLOT_CASE_value_codec_type)
using Invalid = Frame<polyglot::Field<1, polyglot::Value<int, size::Fixed<1>, U8>>>;
#elif defined(POLYGLOT_CASE_checksum_codec_type)
using Invalid = Frame<Byte, polyglot::Checksum<std::uint8_t, 1, 0, 0, polyglot::codec::bin::IntegerLE<std::uint16_t>, checksum>>;
#elif defined(POLYGLOT_CASE_checksum_calculation_type)
int wrong_checksum(std::span<const std::uint8_t>) { return 0; }
using Invalid = Frame<Byte, polyglot::Checksum<std::uint8_t, 1, 0, 0, U8, wrong_checksum>>;
#else
#error Unknown negative schema test
#endif

static_assert((polyglot::check::validate_structure(std::type_identity<Invalid>{}), true));
