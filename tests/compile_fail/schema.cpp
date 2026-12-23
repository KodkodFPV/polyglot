#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/check/structure.hpp>
#include <polyglot/codec/binary_integer_le.hpp>

#include <cstdint>
#include <type_traits>
#include <span>

namespace size = polyglot::size;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;
using Byte = polyglot::Field<1, polyglot::Bytes<size::Fixed<1>>>;
using Pair = polyglot::Field<2, polyglot::Bytes<size::Fixed<2>>>;
using Rest = polyglot::Field<1, polyglot::Bytes<size::ToRegionEnd>>;
using Prefixed = polyglot::Field<2, polyglot::Bytes<size::Dynamic<1, U8>>>;
using Line = polyglot::Field<2, polyglot::Bytes<size::Terminated<'\n'>>>;
using Value = polyglot::Field<1, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>;
using Enum = polyglot::Field<1, polyglot::Enum<int, size::Fixed<1>, polyglot::CaseByte<0, 'A'>>>;

std::uint8_t checksum(std::span<const std::uint8_t>) { return 0; }

template<typename... Fields>
using Frame = polyglot::Frame<Fields...>;

// Frame shape
#if defined(POLYGLOT_CASE_empty_frame)
using Invalid = Frame<>;
#elif defined(POLYGLOT_CASE_unsupported_field)
using Invalid = Frame<int>;
#elif defined(POLYGLOT_CASE_unwrapped_element)
using Invalid = Frame<polyglot::Bytes<size::Fixed<1>>>;

// Framing field counts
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

// Framing field order
#elif defined(POLYGLOT_CASE_start_order)
using Invalid = Frame<Byte, polyglot::Start<'A'>>;
#elif defined(POLYGLOT_CASE_stop_order)
using Invalid = Frame<polyglot::Stop<'A'>, Byte>;
#elif defined(POLYGLOT_CASE_delimiter_order)
using Invalid = Frame<polyglot::Delimiter<'A'>, Byte>;
#elif defined(POLYGLOT_CASE_stop_before_delimiter)
using Invalid = Frame<Byte, polyglot::Stop<'A'>, Pair, polyglot::Delimiter<'\n'>>;

// Field IDs
#elif defined(POLYGLOT_CASE_duplicate_bytes_id)
using Invalid = Frame<Byte, polyglot::Field<1, polyglot::Bytes<size::Fixed<2>>>>;
#elif defined(POLYGLOT_CASE_duplicate_value_id)
using Invalid = Frame<Value, Value>;
#elif defined(POLYGLOT_CASE_duplicate_enum_id)
using Invalid = Frame<Enum, Enum>;
#elif defined(POLYGLOT_CASE_mixed_field_ids)
using Invalid = Frame<Byte, Value>;

// Framing ranges
#elif defined(POLYGLOT_CASE_length_from)
using Invalid = Frame<polyglot::Length<2, 2, 1, U8>, Byte>;
#elif defined(POLYGLOT_CASE_length_to)
using Invalid = Frame<polyglot::Length<0, 2, 1, U8>, Byte>;
#elif defined(POLYGLOT_CASE_checksum_from)
using Invalid = Frame<polyglot::Checksum<std::uint8_t, 1, 2, 2, U8, checksum>, Byte>;
#elif defined(POLYGLOT_CASE_checksum_to)
using Invalid = Frame<polyglot::Checksum<std::uint8_t, 1, 1, 2, U8, checksum>, Byte>;
#elif defined(POLYGLOT_CASE_checksum_self)
using Invalid = Frame<polyglot::Checksum<std::uint8_t, 1, 0, 1, U8, checksum>, Byte>;

// Root ToRegionEnd boundaries
#elif defined(POLYGLOT_CASE_to_region_end_unbounded)
using Invalid = Frame<Rest>;
#elif defined(POLYGLOT_CASE_to_region_end_multiple)
using Invalid = Frame<Rest, polyglot::Field<2, polyglot::Value<std::uint8_t, size::ToRegionEnd, U8>>, polyglot::Stop<'!'>>;
#elif defined(POLYGLOT_CASE_to_region_end_variable_suffix)
using Invalid = Frame<Rest, Prefixed, polyglot::Stop<'!'>>;
#elif defined(POLYGLOT_CASE_to_region_end_terminated_suffix)
using Invalid = Frame<Rest, Line, polyglot::Stop<'!'>>;
#elif defined(POLYGLOT_CASE_to_region_end_length_after)
using Invalid = Frame<Rest, polyglot::Length<0, 0, 1, U8>>;
#elif defined(POLYGLOT_CASE_to_region_end_length_outside)
using Invalid = Frame<polyglot::Length<0, 0, 1, U8>, Rest>;
#elif defined(POLYGLOT_CASE_to_region_end_length_variable_suffix)
using Invalid = Frame<polyglot::Length<1, 3, 1, U8>, Rest, Prefixed, polyglot::Field<3, polyglot::Bytes<size::Fixed<1>>>, polyglot::Stop<'!'>>;
#elif defined(POLYGLOT_CASE_to_region_end_length_terminated_suffix)
using Invalid = Frame<polyglot::Length<1, 2, 1, U8>, Rest, Line, polyglot::Stop<'!'>>;
#elif defined(POLYGLOT_CASE_length_limit)
using Invalid = Frame<polyglot::Length<1, 2, 1, U8>, polyglot::Field<1, polyglot::Bytes<size::Fixed<255>>>, Prefixed>;
#else
#error Unknown negative schema test
#endif

static_assert((polyglot::check::validate_structure(std::type_identity<Invalid>{}), true));
