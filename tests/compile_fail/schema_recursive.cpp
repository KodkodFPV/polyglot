#include <cstdint>
#include <type_traits>

#include <polyglot/schema/check/structure.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>

using namespace polyglot;
using u8 = codec::bin::integer_le<std::uint8_t>;
using byte = bytes<size::fixed<1>>;
using rest = bytes<size::implicit>;
using dynamic = bytes<size::dynamic<1, u8>>;
using quote = size::quote<size::sequence<0xAA, 0x00>, size::sequence<0xAA, 0x00>>;

// Nested size::implicit boundaries
#if defined(POLYGLOT_CASE_NESTED_VARIABLE_SUFFIX)
using element = tuple<size::fixed<8>, split::implicit, field<1, rest>, field<2, dynamic>>;
#elif defined(POLYGLOT_CASE_NESTED_REMAINDER_SUFFIX)
using suffix = tuple<size::implicit, split::implicit, field<1, dynamic>>;
using element = tuple<size::fixed<8>, split::implicit, field<1, rest>, field<2, suffix>>;
#elif defined(POLYGLOT_CASE_QUOTED_SUFFIX)
using element = tuple<size::fixed<8>, split::implicit, field<1, rest>, field<2, bytes<size::quoted<quote>>>>;
#elif defined(POLYGLOT_CASE_QUOTABLE_VARIABLE_SUFFIX)
using element = tuple<size::fixed<8>, split::implicit, field<1, bytes<size::quotable<quote>>>, field<2, dynamic>>;
#elif defined(POLYGLOT_CASE_QUOTABLE_LIST_REMAINDER)
using element = list<bytes<size::quotable<quote>>, 1, 2, size::fixed<8>, split::implicit>;
#elif defined(POLYGLOT_CASE_UNBOUNDED_LIST)
using element = list<byte, 1, 4, size::implicit, split::implicit>;

// Implicit repetition
#elif defined(POLYGLOT_CASE_OPEN_MEMBER)
using element = tuple<size::implicit, split::implicit, field<1, byte>, field<2, rest>>;
#elif defined(POLYGLOT_CASE_DELIMITED_WITHOUT_END)
using element = tuple<size::implicit, split::delimited<','>, field<1, bytes<size::quoted<quote>>>, field<2, bytes<size::quoted<quote>>>>;
#elif defined(POLYGLOT_CASE_OPEN_ELEMENT)
using element = list<rest, 0, 1, size::dynamic<1, u8>, split::implicit>;
#elif defined(POLYGLOT_CASE_IMPLICIT_LIST_REMAINDER)
using element = list<rest, 1, 2, size::fixed<8>, split::implicit>;

// Opening markers
#elif defined(POLYGLOT_CASE_MARKER_SEPARATOR)
using element = tuple<size::fixed<8>, split::delimited<0xAA, 0x00>, field<1, rest>, field<2, bytes<size::quoted<quote>>>>;
#elif defined(POLYGLOT_CASE_MARKER_SEPARATOR_PREFIX)
using element = list<bytes<size::quotable<quote>>, 1, 2, size::fixed<8>, split::delimited<0xAA, 0x00, 0x01>>;
#elif defined(POLYGLOT_CASE_MARKER_LIST_TERMINATOR)
using element = list<bytes<size::quoted<quote>>, 1, 2, size::terminated<0xAA, 0x00>, split::implicit>;
#elif defined(POLYGLOT_CASE_MARKER_STARTS_WITH_TERMINATOR)
using element = list<bytes<size::quoted<quote>>, 0, 4, size::terminated<0xAA>, split::implicit>;
#elif defined(POLYGLOT_CASE_MARKER_INHERITED_TERMINATOR)
using inner = list<bytes<size::quoted<quote>>, 1, 2, size::implicit, split::implicit>;
using element = tuple<size::terminated<0xAA, 0x00>, split::implicit, field<1, inner>>;
#elif defined(POLYGLOT_CASE_MARKER_TUPLE_TERMINATOR)
using element = tuple<size::terminated<0xAA, 0x00>, split::delimited<','>, field<1, bytes<size::quoted<quote>>>, field<2, rest>>;

// Elements that cannot fill a container of a fixed size
#elif defined(POLYGLOT_CASE_FIXED_CHILD)
using element = tuple<size::fixed<8>, split::implicit, field<1, bytes<size::fixed<3>>>>;
#elif defined(POLYGLOT_CASE_QUOTED_MARKERS)
using element = tuple<size::fixed<3>, split::implicit, field<1, bytes<size::quoted<quote>>>>;
#elif defined(POLYGLOT_CASE_QUOTED_CODEC)
using element = tuple<size::fixed<1>, split::implicit, field<1, value<std::uint8_t, size::quoted<quote>, u8>>>;
#elif defined(POLYGLOT_CASE_QUOTABLE_MEMBER)
using element = tuple<size::fixed<6>, split::implicit, field<1, value<std::uint8_t, size::quotable<quote>, u8>>>;
#elif defined(POLYGLOT_CASE_PREFIX_TOO_LARGE)
using element = tuple<size::fixed<1>, split::implicit, field<1, bytes<size::dynamic<2, codec::bin::integer_le<std::uint16_t>>>>>;
#elif defined(POLYGLOT_CASE_TERMINATOR_TOO_LARGE)
using element = tuple<size::fixed<1>, split::implicit, field<1, bytes<size::terminated<0xAA, 0x00>>>>;

// Known container size contradictions
#elif defined(POLYGLOT_CASE_OPEN_MEMBER_OF_ELEMENT)
using element = list<tuple<size::fixed<4>, split::implicit, field<1, rest>>, 0, 3, size::fixed<10>, split::implicit>;
#elif defined(POLYGLOT_CASE_OPEN_NESTED_MEMBER)
using element = tuple<size::fixed<2>, split::implicit, field<1, tuple<size::fixed<1>, split::implicit, field<1, rest>>>>;
#elif defined(POLYGLOT_CASE_OPEN_MEMBER_OF_SOLE_ELEMENT)
using element = list<tuple<size::fixed<1>, split::implicit, field<1, rest>>, 1, 1, size::fixed<2>, split::implicit>;
#elif defined(POLYGLOT_CASE_IMPLICIT_TUPLE_SIZE)
using element = tuple<size::fixed<3>, split::implicit, field<1, byte>, field<2, byte>>;
#elif defined(POLYGLOT_CASE_IMPLICIT_TUPLE_MINIMUM)
using element = tuple<size::fixed<1>, split::implicit, field<1, dynamic>, field<2, dynamic>>;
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
using inner = tuple<size::implicit, split::implicit, field<1, bytes<size::fixed<4>>>>;
using element = tuple<size::fixed<2>, split::implicit, field<1, inner>>;
#elif defined(POLYGLOT_CASE_NESTED_TERMINATED_CONTENT_SIZE)
using inner = tuple<size::terminated<'\n'>, split::implicit, field<1, bytes<size::fixed<4>>>>;
using element = tuple<size::fixed<2>, split::implicit, field<1, inner>>;
#elif defined(POLYGLOT_CASE_OPEN_LIST_MEMBER)
using inner = list<bytes<size::fixed<2>>, 1, 4, size::implicit, split::implicit>;
using element = tuple<size::fixed<5>, split::implicit, field<1, inner>>;
#elif defined(POLYGLOT_CASE_OPEN_VALUE_MEMBER)
using element = tuple<size::fixed<2>, split::implicit, field<1, value<std::uint8_t, size::implicit, u8>>>;
#elif defined(POLYGLOT_CASE_OPEN_ENUM_MEMBER)
using element = tuple<size::fixed<2>, split::implicit, field<1, enumeration<int, size::implicit, case_byte<0, 'A'>, case_byte<1, 'A', 'B', 'C'>>>>;
#elif defined(POLYGLOT_CASE_OPEN_VALUE_OF_SOLE_ELEMENT)
using element = list<value<std::uint8_t, size::implicit, u8>, 1, 1, size::fixed<2>, split::implicit>;
#elif defined(POLYGLOT_CASE_OPEN_VALUE_BETWEEN_FIXED)
using element = tuple<size::fixed<4>, split::implicit, field<1, byte>, field<2, value<std::uint8_t, size::implicit, u8>>, field<3, byte>>;

// An open member in a container of a fixed size
#elif defined(POLYGLOT_CASE_OPEN_SOLE_MEMBER)
using element = tuple<size::fixed<4>, split::implicit, field<1, rest>>;
#elif defined(POLYGLOT_CASE_QUOTABLE_BETWEEN_FIXED)
using element = tuple<size::fixed<6>, split::implicit, field<1, byte>, field<2, bytes<size::quotable<quote>>>, field<3, byte>>;
#elif defined(POLYGLOT_CASE_OPEN_END_BETWEEN_FIXED)
using element = tuple<size::fixed<6>, split::implicit, field<1, byte>, field<2, rest>, field<3, byte>>;
#elif defined(POLYGLOT_CASE_OPEN_END_OF_SOLE_ELEMENT)
using element = list<rest, 0, 1, size::fixed<4>, split::implicit>;

// Delimited content that cannot fill a known size
#elif defined(POLYGLOT_CASE_DELIMITED_TUPLE_MAXIMUM)
using element = tuple<size::fixed<5>, split::delimited<','>, field<1, byte>, field<2, byte>>;
#elif defined(POLYGLOT_CASE_DELIMITED_LIST_MAXIMUM)
using element = list<byte, 1, 2, size::fixed<5>, split::delimited<','>>;
#elif defined(POLYGLOT_CASE_DYNAMIC_PREFIX_LIMIT)
using element = tuple<size::dynamic<1, u8>, split::implicit, field<1, bytes<size::fixed<256>>>>;
#elif defined(POLYGLOT_CASE_DYNAMIC_TEXT_PREFIX_LIMIT)
using element = tuple<size::dynamic<2, codec::ascii::decimal<std::uint16_t>>, split::implicit, field<1, bytes<size::fixed<100>>>>;

// Nested separators
#elif defined(POLYGLOT_CASE_SEPARATOR_CLOSING_MARKER)
using element = list<rest, 0, 4, size::quoted<size::quote<size::sequence<'|'>, size::sequence<'|'>>>, split::delimited<'|'>>;
#elif defined(POLYGLOT_CASE_SEPARATOR_SAME)
using inner = list<rest, 0, 4, size::implicit, split::delimited<','>>;
using element = tuple<size::terminated<'\n'>, split::delimited<','>, field<1, inner>>;
#elif defined(POLYGLOT_CASE_SEPARATOR_THROUGH_CONTAINER)
using inner = list<rest, 0, 4, size::implicit, split::delimited<','>>;
using middle = tuple<size::implicit, split::delimited<';'>, field<1, inner>>;
using element = list<middle, 0, 4, size::terminated<'\n'>, split::delimited<','>>;
#elif defined(POLYGLOT_CASE_SEPARATOR_TERMINATOR)
using element = tuple<size::terminated<'\n'>, split::delimited<'\n'>, field<1, rest>, field<2, rest>>;
#elif defined(POLYGLOT_CASE_SEPARATOR_TERMINATOR_PREFIX)
using element = list<rest, 0, 2, size::terminated<0xAA>, split::delimited<0xAAu, '\0'>>;
#elif defined(POLYGLOT_CASE_SEPARATOR_MARKER)
using element = list<rest, 0, 4, size::implicit, split::delimited<0xAA, 0x00>>;

// Enum cases that contain a sequence that may end them
#elif defined(POLYGLOT_CASE_CASE_TERMINATOR)
using element = tuple<size::terminated<'\r', '\n'>, split::implicit, field<1, enumeration<int, size::implicit, case_str<1, "A">, case_str<2, "OK\r\n">>>>;
#elif defined(POLYGLOT_CASE_CASE_SEPARATOR)
using element = tuple<size::terminated<'\n'>, split::delimited<','>, field<1, enumeration<int, size::implicit, case_str<1, "A,B">>>, field<2, rest>>;
#elif defined(POLYGLOT_CASE_CASE_OUTER_SEPARATOR)
using inner = tuple<size::implicit, split::delimited<'='>, field<1, rest>, field<2, enumeration<int, size::implicit, case_str<1, "A;B">>>>;
using element = list<inner, 0, 4, size::terminated<'\n'>, split::delimited<';'>>;
#elif defined(POLYGLOT_CASE_CASE_STOP)
using element = enumeration<int, size::implicit, case_byte<1, 'O', 0xAA, 0x00>>;

// Enum cases that look like an omitted position or an end
#elif defined(POLYGLOT_CASE_CASE_STARTS_MATCHED)
using element = tuple<size::terminated<'\n'>, split::delimited<','>, field<1, enumeration<int, size::matched, case_str<1, ",A">>>, field<2, rest>>;
#elif defined(POLYGLOT_CASE_CASE_STARTS_FIXED)
using element = tuple<size::terminated<'\n'>, split::delimited<','>, field<1, enumeration<int, size::fixed<2>, case_str<1, ",A">>>, field<2, rest>>;
#elif defined(POLYGLOT_CASE_CASE_STARTS_TERMINATED)
using element = tuple<size::terminated<'\n'>, split::delimited<','>, field<1, enumeration<int, size::terminated<';'>, case_str<1, "\nA">>>, field<2, rest>>;
#elif defined(POLYGLOT_CASE_CASE_STARTS_LIST)
using element = list<enumeration<int, size::matched, case_str<1, "A">, case_str<2, "\nA">>, 0, 4, size::terminated<'\n'>, split::implicit>;
#elif defined(POLYGLOT_CASE_CASE_STARTS_MARKER)
using element = list<enumeration<int, size::matched, case_byte<1, 0xAA, 0x00, 'A'>>, 0, 4, size::implicit, split::implicit>;
#elif defined(POLYGLOT_CASE_CASE_STARTS_FIXED_LIST)
using element = list<enumeration<int, size::fixed<2>, case_str<1, "\nA">>, 0, 4, size::terminated<'\n'>, split::implicit>;

// Nested field IDs
#elif defined(POLYGLOT_CASE_NESTED_FIELD_IDS)
using element = tuple<size::fixed<2>, split::implicit, field<1, byte>, field<1, rest>>;
#elif defined(POLYGLOT_CASE_OPTIONAL_FIELD_IDS)
using element = tuple<size::terminated<'\n'>, split::delimited<','>, field<1, rest>, optional<field<1, rest>>>;

// Place of optional fields
#elif defined(POLYGLOT_CASE_OPTIONAL_BEFORE_REQUIRED)
using element = tuple<size::terminated<'\n'>, split::delimited<','>, field<1, rest>, optional<field<2, rest>>, field<3, rest>>;
#elif defined(POLYGLOT_CASE_OPTIONAL_BEFORE_REQUIRED_IN_LIST)
using inner = tuple<size::implicit, split::delimited<','>, optional<field<1, rest>>, field<2, rest>>;
using element = list<inner, 0, 4, size::terminated<'\n'>, split::delimited<';'>>;
#elif defined(POLYGLOT_CASE_OPTIONAL_WITHOUT_SEPARATORS)
using element = tuple<size::fixed<2>, split::implicit, field<1, byte>, optional<field<2, byte>>>;
#elif defined(POLYGLOT_CASE_OPTIONAL_MINIMUM)
using element = tuple<size::fixed<1>, split::delimited<'-', '>'>, field<1, bytes<size::fixed<2>>>, optional<field<2, rest>>>;
#else
#error Unknown recursive schema test
#endif

#if defined(POLYGLOT_CASE_SEPARATOR_MARKER) || defined(POLYGLOT_CASE_CASE_STOP) || defined(POLYGLOT_CASE_CASE_STARTS_MARKER)
using invalid = frame<field<1, element>, stop<0xAA, 0x00>>;
#else
using invalid = frame<field<1, element>>;
#endif

static_assert((check::validate_structure(std::type_identity<invalid>{}), true));
