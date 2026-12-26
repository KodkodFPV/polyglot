#include <cstdint>
#include <type_traits>

#include <polyglot/schema/check/structure.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>

using namespace polyglot;
using u8 = codec::bin::integer_le<std::uint8_t>;
using byte = bytes<size::fixed<1>>;
using rest = bytes<size::to_region_end>;
using dynamic = bytes<size::dynamic<1, u8>>;
using line = bytes<size::terminated<'\n'>>;
using quote = split::quote<split::sequence<0xAA, 0x00>, split::sequence<0xAA, 0x00>>;

// Nested to_region_end boundaries
#if defined(POLYGLOT_CASE_NESTED_VARIABLE_SUFFIX)
using element = tuple<size::fixed<8>, split::implicit, field<1, rest>, field<2, dynamic>>;
#elif defined(POLYGLOT_CASE_NESTED_REMAINDER_SUFFIX)
using suffix = tuple<size::to_region_end, split::implicit, field<1, byte>>;
using element = tuple<size::fixed<8>, split::implicit, field<1, rest>, field<2, suffix>>;
#elif defined(POLYGLOT_CASE_QUOTED_SUFFIX)
using element = tuple<size::fixed<8>, split::implicit, field<1, rest>, field<2, bytes<size::quoted<quote>>>>;
#elif defined(POLYGLOT_CASE_QUOTABLE_VARIABLE_SUFFIX)
using element = tuple<size::fixed<8>, split::implicit, field<1, bytes<size::quotable<quote>>>, field<2, dynamic>>;
#elif defined(POLYGLOT_CASE_QUOTABLE_LIST_REMAINDER)
using element = list<bytes<size::quotable<quote>>, 1, 2, size::fixed<8>, split::implicit>;
#elif defined(POLYGLOT_CASE_QUOTED_VARIABLE_SUFFIX)
using element = tuple<size::fixed<8>, split::quoted<split::implicit, quote>, field<1, rest>, field<2, byte>>;
#elif defined(POLYGLOT_CASE_QUOTED_UNBOUNDED_BASE)
using element = tuple<size::to_region_end, split::quoted<split::implicit, quote>, field<1, rest>>;
#elif defined(POLYGLOT_CASE_UNBOUNDED_TUPLE)
using element = tuple<size::to_region_end, split::implicit, field<1, byte>>;
#elif defined(POLYGLOT_CASE_UNBOUNDED_LIST)
using element = list<byte, 1, 4, size::to_region_end, split::implicit>;

// Implicit repetition
#elif defined(POLYGLOT_CASE_IMPLICIT_LIST_REMAINDER)
using element = list<rest, 1, 2, size::fixed<8>, split::implicit>;
#elif defined(POLYGLOT_CASE_QUOTED_LIST_REMAINDER)
using element = list<rest, 2, 2, size::fixed<8>, split::quoted<split::implicit, quote>>;

// Opening markers
#elif defined(POLYGLOT_CASE_MARKER_SEPARATOR)
using element = tuple<size::fixed<8>, split::delimited<0xAA, 0x00>, field<1, rest>, field<2, bytes<size::quoted<quote>>>>;
#elif defined(POLYGLOT_CASE_MARKER_SEPARATOR_PREFIX)
using element = list<bytes<size::quotable<quote>>, 1, 2, size::fixed<8>, split::delimited<0xAA, 0x00, 0x01>>;
#elif defined(POLYGLOT_CASE_MARKER_LIST_TERMINATOR)
using element = list<bytes<size::quoted<quote>>, 1, 2, size::terminated<0xAA, 0x00>, split::implicit>;
#elif defined(POLYGLOT_CASE_MARKER_TUPLE_TERMINATOR)
using element = tuple<size::terminated<0xAA, 0x00>, split::delimited<','>, field<1, bytes<size::quoted<quote>>>, field<2, rest>>;

// Exact slot consumption
#elif defined(POLYGLOT_CASE_FIXED_SLOT_CHILD)
using element = tuple<size::fixed<8>, split::fixed<8>, field<1, bytes<size::fixed<3>>>>;
#elif defined(POLYGLOT_CASE_QUOTED_FIXED_SLOT_CHILD)
using element = list<bytes<size::fixed<2>>, 1, 1, size::fixed<5>, split::quoted<split::fixed<5>, quote>>;
#elif defined(POLYGLOT_CASE_QUOTED_SLOT_TOO_SMALL)
using element = tuple<size::fixed<2>, split::quoted<split::fixed<2>, quote>, field<1, byte>>;
#elif defined(POLYGLOT_CASE_QUOTED_SLOT_PARTIAL_LIST)
using inner = list<bytes<size::fixed<2>>, 1, 4, size::to_region_end, split::fixed<2>>;
using element = tuple<size::fixed<5>, split::quoted<split::fixed<5>, quote>, field<1, inner>>;
#elif defined(POLYGLOT_CASE_QUOTED_SLOT_MARKERS)
using element = tuple<size::fixed<3>, split::fixed<3>, field<1, bytes<size::quoted<quote>>>>;
#elif defined(POLYGLOT_CASE_QUOTED_SLOT_CODEC)
using element = tuple<size::fixed<1>, split::fixed<1>, field<1, value<std::uint8_t, size::quoted<quote>, u8>>>;
#elif defined(POLYGLOT_CASE_QUOTABLE_SLOT_CODEC)
using element = tuple<size::fixed<6>, split::fixed<6>, field<1, value<std::uint8_t, size::quotable<quote>, u8>>>;
#elif defined(POLYGLOT_CASE_SLOT_PREFIX_TOO_LARGE)
using element = list<bytes<size::dynamic<2, codec::bin::integer_le<std::uint16_t>>>, 1, 1, size::fixed<1>, split::fixed<1>>;
#elif defined(POLYGLOT_CASE_SLOT_TERMINATOR_TOO_LARGE)
using element = list<bytes<size::terminated<0xAA, 0x00>>, 1, 1, size::fixed<1>, split::fixed<1>>;

// Known container size contradictions
#elif defined(POLYGLOT_CASE_FIXED_PARTIAL_SLOT)
using element = list<rest, 0, 3, size::fixed<10>, split::fixed<4>>;
#elif defined(POLYGLOT_CASE_FIXED_TUPLE_SLOTS)
using element = tuple<size::fixed<2>, split::fixed<1>, field<1, rest>>;
#elif defined(POLYGLOT_CASE_FIXED_LIST_SLOTS)
using element = list<rest, 1, 1, size::fixed<2>, split::fixed<1>>;
#elif defined(POLYGLOT_CASE_IMPLICIT_TUPLE_SIZE)
using element = tuple<size::fixed<3>, split::implicit, field<1, byte>, field<2, byte>>;
#elif defined(POLYGLOT_CASE_IMPLICIT_TUPLE_MINIMUM)
using element = tuple<size::fixed<1>, split::implicit, field<1, dynamic>, field<2, dynamic>>;
#elif defined(POLYGLOT_CASE_IMPLICIT_LIST_SIZE)
using element = list<bytes<size::fixed<2>>, 1, 2, size::fixed<3>, split::implicit>;
#elif defined(POLYGLOT_CASE_IMPLICIT_LIST_COUNT)
using element = list<byte, 1, 2, size::fixed<3>, split::implicit>;
#elif defined(POLYGLOT_CASE_IMPLICIT_LIST_MINIMUM)
using element = list<dynamic, 2, 2, size::fixed<1>, split::implicit>;
#elif defined(POLYGLOT_CASE_TUPLE_SEPARATOR_SIZE)
using element = tuple<size::fixed<1>, split::delimited<0xAA, 0x00>, field<1, rest>, field<2, rest>>;
#elif defined(POLYGLOT_CASE_LIST_SEPARATOR_SIZE)
using element = list<rest, 2, 2, size::fixed<1>, split::delimited<0xAA, 0x00>>;

// Content that cannot fill a width known through its parents
#elif defined(POLYGLOT_CASE_NESTED_CONTENT_SIZE)
using inner = tuple<size::to_region_end, split::implicit, field<1, bytes<size::fixed<4>>>>;
using element = tuple<size::fixed<2>, split::implicit, field<1, inner>>;
#elif defined(POLYGLOT_CASE_NESTED_TERMINATED_CONTENT_SIZE)
using inner = tuple<size::terminated<'\n'>, split::implicit, field<1, bytes<size::fixed<4>>>>;
using element = tuple<size::fixed<2>, split::implicit, field<1, inner>>;
#elif defined(POLYGLOT_CASE_SLOT_CONTENT_SIZE)
using inner = tuple<size::to_region_end, split::implicit, field<1, bytes<size::fixed<4>>>>;
using element = tuple<size::fixed<2>, split::fixed<2>, field<1, inner>>;
#elif defined(POLYGLOT_CASE_SLOT_NESTED_SLOTS)
using inner = list<bytes<size::fixed<2>>, 1, 4, size::to_region_end, split::fixed<2>>;
using element = tuple<size::fixed<5>, split::fixed<5>, field<1, inner>>;
#elif defined(POLYGLOT_CASE_SLOT_CODEC_WIDTH)
using element = tuple<size::fixed<2>, split::fixed<2>, field<1, value<std::uint8_t, size::to_region_end, u8>>>;
#elif defined(POLYGLOT_CASE_SLOT_ENUM_WIDTH)
using element = tuple<size::fixed<2>, split::fixed<2>, field<1, enumeration<int, size::to_region_end, case_byte<0, 'A'>, case_byte<1, 'A', 'B', 'C'>>>>;
#elif defined(POLYGLOT_CASE_SINGLE_ELEMENT_WIDTH)
using element = list<value<std::uint8_t, size::to_region_end, u8>, 1, 1, size::fixed<2>, split::implicit>;
#elif defined(POLYGLOT_CASE_RESERVED_CODEC_WIDTH)
using element = tuple<size::fixed<4>, split::implicit, field<1, byte>, field<2, value<std::uint8_t, size::to_region_end, u8>>, field<3, byte>>;
#elif defined(POLYGLOT_CASE_DELIMITED_TUPLE_MAXIMUM)
using element = tuple<size::fixed<5>, split::delimited<','>, field<1, byte>, field<2, byte>>;
#elif defined(POLYGLOT_CASE_DELIMITED_LIST_MAXIMUM)
using element = list<byte, 1, 2, size::fixed<5>, split::delimited<','>>;
#elif defined(POLYGLOT_CASE_DYNAMIC_PREFIX_LIMIT)
using element = tuple<size::dynamic<1, u8>, split::implicit, field<1, bytes<size::fixed<256>>>>;
#elif defined(POLYGLOT_CASE_DYNAMIC_TEXT_PREFIX_LIMIT)
using element = tuple<size::dynamic<2, codec::ascii::decimal<std::uint16_t>>, split::implicit, field<1, bytes<size::fixed<100>>>>;

// Nested separators
#elif defined(POLYGLOT_CASE_SEPARATOR_SAME)
using inner = list<rest, 0, 4, size::to_region_end, split::delimited<','>>;
using element = tuple<size::terminated<'\n'>, split::delimited<','>, field<1, inner>>;
#elif defined(POLYGLOT_CASE_SEPARATOR_THROUGH_QUOTED)
using inner = list<rest, 0, 4, size::to_region_end, split::delimited<','>>;
using middle = tuple<size::to_region_end, split::quoted<split::delimited<';'>, quote>, field<1, inner>>;
using element = list<middle, 0, 4, size::terminated<'\n'>, split::delimited<','>>;
#elif defined(POLYGLOT_CASE_SEPARATOR_TERMINATOR)
using element = tuple<size::terminated<'\n'>, split::delimited<'\r', '\n'>, field<1, rest>, field<2, rest>>;
#elif defined(POLYGLOT_CASE_SEPARATOR_SCANNED)
using element = list<rest, 0, 4, size::to_region_end, split::delimited<0xAA, 0x00>>;
#elif defined(POLYGLOT_CASE_TERMINATOR_OUTER_SEPARATOR)
using element = list<line, 0, 4, size::dynamic<1, u8>, split::delimited<'\n'>>;

// Nested terminators
#elif defined(POLYGLOT_CASE_TERMINATOR_SAME)
using element = tuple<size::terminated<0xAA, 0x00>, split::implicit, field<1, bytes<size::terminated<0xAAu, '\0'>>>>;
#elif defined(POLYGLOT_CASE_TERMINATOR_CONTAINS)
using element = list<bytes<size::terminated<0xBB, 0xAA, 0x00, 0xCC>>, 1, 1, size::terminated<0xAA, 0x00>, split::implicit>;
#elif defined(POLYGLOT_CASE_TERMINATOR_THROUGH_QUOTED)
using inner = tuple<size::to_region_end, split::quoted<split::delimited<','>, quote>, field<1, bytes<size::terminated<0xAA, 0x00>>>>;
using element = tuple<size::terminated<0xAA, 0x00>, split::implicit, field<1, inner>>;
#elif defined(POLYGLOT_CASE_TERMINATOR_ALL_ANCESTORS)
using inner = list<bytes<size::terminated<0xAA>>, 1, 1, size::terminated<0xBB>, split::implicit>;
using element = tuple<size::terminated<0xAA>, split::implicit, field<1, inner>>;
#elif defined(POLYGLOT_CASE_TERMINATOR_SEPARATOR)
using element = list<rest, 0, 2, size::terminated<0xAA, 0x00>, split::delimited<0xAAu, '\0'>>;
#elif defined(POLYGLOT_CASE_TERMINATOR_QUOTED_SEPARATOR)
using element = tuple<size::terminated<','>, split::quoted<split::delimited<','>, quote>, field<1, rest>, field<2, rest>>;

// Terminators inside a marker-scanned region
#elif defined(POLYGLOT_CASE_SCANNED_STOP)
using element = tuple<size::to_region_end, split::implicit, field<1, bytes<size::terminated<0xBB, 0xAA, 0x00>>>>;
#elif defined(POLYGLOT_CASE_SCANNED_DELIMITER)
using element = list<bytes<size::terminated<0xAA, 0x00>>, 1, 1, size::to_region_end, split::implicit>;
#elif defined(POLYGLOT_CASE_SCANNED_FIXED_SUFFIX)
using element = tuple<size::fixed<2>, split::implicit, field<1, bytes<size::terminated<0xAA, 0x00>>>>;

// Enum cases that contain a sequence scanned around them
#elif defined(POLYGLOT_CASE_CASE_TERMINATOR)
using element = tuple<size::terminated<'\r', '\n'>, split::implicit, field<1, enumeration<int, size::matched, case_str<1, "A">, case_str<2, "OK\r\n">>>>;
#elif defined(POLYGLOT_CASE_CASE_TERMINATOR_FIXED)
using element = tuple<size::terminated<'\r', '\n'>, split::implicit, field<1, enumeration<int, size::fixed<4>, case_str<1, "A">, case_str<2, "OK\r\n">>>>;
#elif defined(POLYGLOT_CASE_CASE_SEPARATOR)
using element = tuple<size::terminated<'\n'>, split::delimited<','>, field<1, enumeration<int, size::to_region_end, case_str<1, "A,B">>>, field<2, rest>>;
#elif defined(POLYGLOT_CASE_CASE_SCANNED_STOP)
using element = enumeration<int, size::to_region_end, case_byte<1, 'O', 0xAA, 0x00>>;

// Nested field IDs
#elif defined(POLYGLOT_CASE_NESTED_FIELD_IDS)
using element = tuple<size::fixed<2>, split::implicit, field<1, byte>, field<1, rest>>;
#else
#error Unknown recursive schema test
#endif

#if defined(POLYGLOT_CASE_SCANNED_STOP) || defined(POLYGLOT_CASE_SEPARATOR_SCANNED) || defined(POLYGLOT_CASE_CASE_SCANNED_STOP)
using invalid = frame<field<1, element>, stop<0xAA, 0x00>>;
#elif defined(POLYGLOT_CASE_SCANNED_DELIMITER)
using invalid = frame<field<1, element>, delimiter<0xAA, 0x00>>;
#elif defined(POLYGLOT_CASE_SCANNED_FIXED_SUFFIX)
using invalid = frame<field<1, rest>, field<2, element>, stop<0xAA, 0x00>>;
#else
using invalid = frame<field<1, element>>;
#endif

static_assert((check::validate_structure(std::type_identity<invalid>{}), true));
