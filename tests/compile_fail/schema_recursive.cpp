#include <cstdint>
#include <type_traits>

#include <polyglot/schema/check/structure.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>

using namespace polyglot;
using U8 = codec::bin::IntegerLE<std::uint8_t>;
using Byte = Bytes<size::Fixed<1>>;
using Rest = Bytes<size::ToRegionEnd>;
using Dynamic = Bytes<size::Dynamic<1, U8>>;
using Line = Bytes<size::Terminated<'\n'>>;
using Quote = split::Quote<split::Sequence<0xAA, 0x00>>;

// Nested ToRegionEnd boundaries
#if defined(POLYGLOT_CASE_nested_variable_suffix)
using Element = Tuple<size::Fixed<8>, split::Implicit, Field<1, Rest>, Field<2, Dynamic>>;
#elif defined(POLYGLOT_CASE_nested_terminated_suffix)
using Element = Tuple<size::Fixed<8>, split::Implicit, Field<1, Rest>, Field<2, Line>>;
#elif defined(POLYGLOT_CASE_nested_remainder_suffix)
using Suffix = Tuple<size::ToRegionEnd, split::Implicit, Field<1, Byte>>;
using Element = Tuple<size::Fixed<8>, split::Implicit, Field<1, Rest>, Field<2, Suffix>>;
#elif defined(POLYGLOT_CASE_nested_multiple_remainders)
using Element = Tuple<size::Fixed<8>, split::Implicit, Field<1, Rest>, Field<2, Rest>>;
#elif defined(POLYGLOT_CASE_quoted_variable_suffix)
using Element = Tuple<size::Fixed<8>, split::Quoted<split::Implicit, Quote>, Field<1, Rest>, Field<2, Byte>>;
#elif defined(POLYGLOT_CASE_quoted_unbounded_base)
using Element = Tuple<size::ToRegionEnd, split::Quoted<split::Implicit, Quote>, Field<1, Rest>>;
#elif defined(POLYGLOT_CASE_unbounded_tuple)
using Element = Tuple<size::ToRegionEnd, split::Implicit, Field<1, Byte>>;
#elif defined(POLYGLOT_CASE_unbounded_list)
using Element = List<Byte, 1, 4, size::ToRegionEnd, split::Implicit>;

// Implicit repetition
#elif defined(POLYGLOT_CASE_implicit_list_remainder)
using Element = List<Rest, 1, 2, size::Fixed<8>, split::Implicit>;
#elif defined(POLYGLOT_CASE_quoted_list_remainder)
using Element = List<Rest, 2, 2, size::Fixed<8>, split::Quoted<split::Implicit, Quote>>;

// Exact slot consumption
#elif defined(POLYGLOT_CASE_fixed_slot_child)
using Element = Tuple<size::Fixed<8>, split::Fixed<8>, Field<1, Bytes<size::Fixed<3>>>>;
#elif defined(POLYGLOT_CASE_quoted_fixed_slot_child)
using Element = List<Bytes<size::Fixed<2>>, 1, 1, size::Fixed<5>, split::Quoted<split::Fixed<5>, Quote>>;
#elif defined(POLYGLOT_CASE_quoted_slot_too_small)
using Element = Tuple<size::Fixed<2>, split::Quoted<split::Fixed<2>, Quote>, Field<1, Byte>>;
#elif defined(POLYGLOT_CASE_quoted_slot_partial_list)
using Inner = List<Bytes<size::Fixed<2>>, 1, 4, size::ToRegionEnd, split::Fixed<2>>;
using Element = Tuple<size::Fixed<5>, split::Quoted<split::Fixed<5>, Quote>, Field<1, Inner>>;
#elif defined(POLYGLOT_CASE_slot_prefix_too_large)
using Element = List<Bytes<size::Dynamic<2, codec::bin::IntegerLE<std::uint16_t>>>, 1, 1, size::Fixed<1>, split::Fixed<1>>;
#elif defined(POLYGLOT_CASE_slot_terminator_too_large)
using Element = List<Bytes<size::Terminated<0xAA, 0x00>>, 1, 1, size::Fixed<1>, split::Fixed<1>>;

// Known container size contradictions
#elif defined(POLYGLOT_CASE_fixed_partial_slot)
using Element = List<Rest, 0, 3, size::Fixed<10>, split::Fixed<4>>;
#elif defined(POLYGLOT_CASE_fixed_tuple_slots)
using Element = Tuple<size::Fixed<2>, split::Fixed<1>, Field<1, Rest>>;
#elif defined(POLYGLOT_CASE_fixed_list_slots)
using Element = List<Rest, 1, 1, size::Fixed<2>, split::Fixed<1>>;
#elif defined(POLYGLOT_CASE_implicit_tuple_size)
using Element = Tuple<size::Fixed<3>, split::Implicit, Field<1, Byte>, Field<2, Byte>>;
#elif defined(POLYGLOT_CASE_implicit_tuple_minimum)
using Element = Tuple<size::Fixed<1>, split::Implicit, Field<1, Dynamic>, Field<2, Dynamic>>;
#elif defined(POLYGLOT_CASE_implicit_list_size)
using Element = List<Bytes<size::Fixed<2>>, 1, 2, size::Fixed<3>, split::Implicit>;
#elif defined(POLYGLOT_CASE_implicit_list_count)
using Element = List<Byte, 1, 2, size::Fixed<3>, split::Implicit>;
#elif defined(POLYGLOT_CASE_implicit_list_minimum)
using Element = List<Dynamic, 2, 2, size::Fixed<1>, split::Implicit>;
#elif defined(POLYGLOT_CASE_tuple_separator_size)
using Element = Tuple<size::Fixed<1>, split::Delimited<0xAA, 0x00>, Field<1, Rest>, Field<2, Rest>>;
#elif defined(POLYGLOT_CASE_tuple_separator_count)
using Element = Tuple<size::Fixed<2>, split::Delimited<','>, Field<1, Rest>, Field<2, Rest>, Field<3, Rest>, Field<4, Rest>>;
#elif defined(POLYGLOT_CASE_list_separator_size)
using Element = List<Rest, 2, 2, size::Fixed<1>, split::Delimited<0xAA, 0x00>>;

// Content that cannot fill a width known through its parents
#elif defined(POLYGLOT_CASE_nested_content_size)
using Inner = Tuple<size::ToRegionEnd, split::Implicit, Field<1, Bytes<size::Fixed<4>>>>;
using Element = Tuple<size::Fixed<2>, split::Implicit, Field<1, Inner>>;
#elif defined(POLYGLOT_CASE_nested_terminated_content_size)
using Inner = Tuple<size::Terminated<'\n'>, split::Implicit, Field<1, Bytes<size::Fixed<4>>>>;
using Element = Tuple<size::Fixed<2>, split::Implicit, Field<1, Inner>>;
#elif defined(POLYGLOT_CASE_slot_content_size)
using Inner = Tuple<size::ToRegionEnd, split::Implicit, Field<1, Bytes<size::Fixed<4>>>>;
using Element = Tuple<size::Fixed<2>, split::Fixed<2>, Field<1, Inner>>;
#elif defined(POLYGLOT_CASE_slot_nested_slots)
using Inner = List<Bytes<size::Fixed<2>>, 1, 4, size::ToRegionEnd, split::Fixed<2>>;
using Element = Tuple<size::Fixed<5>, split::Fixed<5>, Field<1, Inner>>;
#elif defined(POLYGLOT_CASE_slot_codec_width)
using Element = Tuple<size::Fixed<2>, split::Fixed<2>, Field<1, Value<std::uint8_t, size::ToRegionEnd, U8>>>;
#elif defined(POLYGLOT_CASE_slot_enum_width)
using Element = Tuple<size::Fixed<2>, split::Fixed<2>, Field<1, Enum<int, size::ToRegionEnd, CaseByte<0, 'A'>, CaseByte<1, 'A', 'B', 'C'>>>>;
#elif defined(POLYGLOT_CASE_reserved_codec_width)
using Element = Tuple<size::Fixed<4>, split::Implicit, Field<1, Byte>, Field<2, Value<std::uint8_t, size::ToRegionEnd, U8>>, Field<3, Byte>>;
#elif defined(POLYGLOT_CASE_delimited_tuple_maximum)
using Element = Tuple<size::Fixed<5>, split::Delimited<','>, Field<1, Byte>, Field<2, Byte>>;
#elif defined(POLYGLOT_CASE_delimited_list_maximum)
using Element = List<Byte, 1, 2, size::Fixed<5>, split::Delimited<','>>;
#elif defined(POLYGLOT_CASE_dynamic_prefix_limit)
using Element = Tuple<size::Dynamic<1, U8>, split::Implicit, Field<1, Bytes<size::Fixed<256>>>>;
#elif defined(POLYGLOT_CASE_dynamic_text_prefix_limit)
using Element = Tuple<size::Dynamic<2, codec::ascii::Decimal<std::uint16_t>>, split::Implicit, Field<1, Bytes<size::Fixed<100>>>>;

// Nested separators
#elif defined(POLYGLOT_CASE_separator_same)
using Inner = List<Rest, 0, 4, size::ToRegionEnd, split::Delimited<','>>;
using Element = Tuple<size::Terminated<'\n'>, split::Delimited<','>, Field<1, Inner>>;
#elif defined(POLYGLOT_CASE_separator_through_quoted)
using Inner = List<Rest, 0, 4, size::ToRegionEnd, split::Delimited<','>>;
using Middle = Tuple<size::ToRegionEnd, split::Quoted<split::Delimited<';'>, Quote>, Field<1, Inner>>;
using Element = List<Middle, 0, 4, size::Terminated<'\n'>, split::Delimited<','>>;
#elif defined(POLYGLOT_CASE_separator_terminator)
using Element = Tuple<size::Terminated<'\n'>, split::Delimited<'\r', '\n'>, Field<1, Rest>, Field<2, Rest>>;
#elif defined(POLYGLOT_CASE_separator_scanned)
using Element = List<Rest, 0, 4, size::ToRegionEnd, split::Delimited<0xAA, 0x00>>;
#elif defined(POLYGLOT_CASE_terminator_outer_separator)
using Element = List<Line, 0, 4, size::Dynamic<1, U8>, split::Delimited<'\n'>>;

// Nested terminators
#elif defined(POLYGLOT_CASE_terminator_same)
using Element = Tuple<size::Terminated<0xAA, 0x00>, split::Implicit, Field<1, Bytes<size::Terminated<0xAAu, '\0'>>>>;
#elif defined(POLYGLOT_CASE_terminator_contains)
using Element = List<Bytes<size::Terminated<0xBB, 0xAA, 0x00, 0xCC>>, 1, 1, size::Terminated<0xAA, 0x00>, split::Implicit>;
#elif defined(POLYGLOT_CASE_terminator_through_fixed)
using Inner = Tuple<size::Fixed<2>, split::Implicit, Field<1, Bytes<size::Terminated<0xAA, 0x00>>>>;
using Element = Tuple<size::Terminated<0xAA, 0x00>, split::Implicit, Field<1, Inner>>;
#elif defined(POLYGLOT_CASE_terminator_through_dynamic)
using Inner = List<Bytes<size::Terminated<0xAA, 0x00>>, 1, 1, size::Dynamic<1, U8>, split::Fixed<2>>;
using Element = Tuple<size::Terminated<0xAA, 0x00>, split::Implicit, Field<1, Inner>>;
#elif defined(POLYGLOT_CASE_terminator_through_quoted)
using Inner = Tuple<size::ToRegionEnd, split::Quoted<split::Delimited<','>, Quote>, Field<1, Bytes<size::Terminated<0xAA, 0x00>>>>;
using Element = Tuple<size::Terminated<0xAA, 0x00>, split::Implicit, Field<1, Inner>>;
#elif defined(POLYGLOT_CASE_terminator_all_ancestors)
using Inner = List<Bytes<size::Terminated<0xAA>>, 1, 1, size::Terminated<0xBB>, split::Implicit>;
using Element = Tuple<size::Terminated<0xAA>, split::Implicit, Field<1, Inner>>;
#elif defined(POLYGLOT_CASE_terminator_separator)
using Element = List<Rest, 0, 2, size::Terminated<0xAA, 0x00>, split::Delimited<0xAAu, '\0'>>;
#elif defined(POLYGLOT_CASE_terminator_quoted_separator)
using Element = Tuple<size::Terminated<','>, split::Quoted<split::Delimited<','>, Quote>, Field<1, Rest>, Field<2, Rest>>;

// Terminators inside a marker-scanned region
#elif defined(POLYGLOT_CASE_scanned_stop)
using Element = Tuple<size::ToRegionEnd, split::Implicit, Field<1, Bytes<size::Terminated<0xBB, 0xAA, 0x00>>>>;
#elif defined(POLYGLOT_CASE_scanned_delimiter)
using Element = List<Bytes<size::Terminated<0xAA, 0x00>>, 1, 1, size::ToRegionEnd, split::Implicit>;
#elif defined(POLYGLOT_CASE_scanned_fixed_suffix)
using Element = Tuple<size::Fixed<2>, split::Implicit, Field<1, Bytes<size::Terminated<0xAA, 0x00>>>>;
#elif defined(POLYGLOT_CASE_scanned_delimiter_suffix)
using Element = Tuple<size::Fixed<2>, split::Implicit, Field<1, Bytes<size::Terminated<0xAA, 0x00>>>>;
#elif defined(POLYGLOT_CASE_scanned_nested_dynamic)
using Inner = List<Bytes<size::Terminated<0xAA, 0x00>>, 1, 1, size::Dynamic<1, U8>, split::Quoted<split::Fixed<2>, Quote>>;
using Element = Tuple<size::ToRegionEnd, split::Implicit, Field<1, Inner>>;

// Nested field IDs
#elif defined(POLYGLOT_CASE_nested_field_ids)
using Element = Tuple<size::Fixed<2>, split::Implicit, Field<1, Byte>, Field<1, Rest>>;
#else
#error Unknown recursive schema test
#endif

#if defined(POLYGLOT_CASE_scanned_stop) || defined(POLYGLOT_CASE_separator_scanned) || defined(POLYGLOT_CASE_scanned_nested_dynamic)
using Invalid = Frame<Field<1, Element>, Stop<0xAA, 0x00>>;
#elif defined(POLYGLOT_CASE_scanned_delimiter)
using Invalid = Frame<Field<1, Element>, Delimiter<0xAA, 0x00>>;
#elif defined(POLYGLOT_CASE_scanned_fixed_suffix)
using Invalid = Frame<Field<1, Rest>, Field<2, Element>, Stop<0xAA, 0x00>>;
#elif defined(POLYGLOT_CASE_scanned_delimiter_suffix)
using Invalid = Frame<Field<1, Rest>, Field<2, Element>, Delimiter<0xAA, 0x00>>;
#else
using Invalid = Frame<Field<1, Element>>;
#endif

static_assert((check::validate_structure(std::type_identity<Invalid>{}), true));
