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

using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
using byte = polyglot::bytes<size::fixed<1>>;
using quote = split::quote<split::sequence<0xAA, 0x00>, split::sequence<0xAA, 0x00>>;

std::uint8_t checksum(std::span<const std::uint8_t>);

// Enum cases
#if defined(POLYGLOT_CASE_ENUM_DUPLICATE_VALUE)
using invalid = polyglot::enumeration<int, size::fixed<1>, polyglot::case_byte<0, 'A'>, polyglot::case_byte<0, 'B'>>;
#elif defined(POLYGLOT_CASE_ENUM_DUPLICATE_SEQUENCE)
using invalid = polyglot::enumeration<int, size::terminated<';'>, polyglot::case_byte<0, 'A'>, polyglot::case_byte<1, 'A'>>;
#elif defined(POLYGLOT_CASE_ENUM_PADDED_COLLISION)
using invalid = polyglot::enumeration<int, size::fixed<4>, polyglot::case_byte<0, 'A'>, polyglot::case_byte<1, 'A', 0, 0>>;
#elif defined(POLYGLOT_CASE_ENUM_OVERSIZED)
using invalid = polyglot::enumeration<int, size::fixed<2>, polyglot::case_byte<0, 'A', 'B', 'C'>>;
#elif defined(POLYGLOT_CASE_ENUM_CONTAINS_TERMINATOR)
using invalid = polyglot::enumeration<int, size::terminated<';'>, polyglot::case_byte<0, 'A', ';', 'B'>>;
#elif defined(POLYGLOT_CASE_ENUM_JOINS_TERMINATOR)
using invalid = polyglot::enumeration<int, size::terminated<'A', 'B', 'A'>, polyglot::case_byte<0, 'A', 'B'>>;

// Framing field declarations
#elif defined(POLYGLOT_CASE_LENGTH_ORDER)
using invalid = polyglot::length<1, 0, 1, u8>;
#elif defined(POLYGLOT_CASE_CHECKSUM_ORDER)
using invalid = polyglot::checksum<std::uint8_t, 1, 1, 0, u8, checksum>;

// Container composition
#elif defined(POLYGLOT_CASE_LIST_ZERO_CAPACITY)
using invalid = polyglot::list<byte, 0, 0, size::to_region_end, split::implicit>;
#elif defined(POLYGLOT_CASE_LIST_COUNT_ORDER)
using invalid = polyglot::list<byte, 2, 1, size::fixed<1>, split::implicit>;
#elif defined(POLYGLOT_CASE_TUPLE_NO_MEMBERS)
using invalid = polyglot::tuple<size::to_region_end, split::implicit>;

// Messages and match policies
#elif defined(POLYGLOT_CASE_CONTENT_FIELD_IDS)
using invalid = polyglot::content<match::always, polyglot::field<1, byte>, polyglot::field<1, byte>>;
#elif defined(POLYGLOT_CASE_MATCH_REPEATED_FIELD)
using invalid = match::all<match::equals<1, 1>, match::equals<1, 2>>;
#elif defined(POLYGLOT_CASE_CONTENTS_REPEATED_KEY)
using invalid = polyglot::contents<polyglot::content<match::equals<1, 1>>, polyglot::content<match::equals<1, 1u>, polyglot::field<2, byte>>>;
#elif defined(POLYGLOT_CASE_CONTENTS_GENERAL_FIRST)
using invalid = polyglot::contents<polyglot::content<match::equals<1, 1>>, polyglot::content<match::all<match::equals<2, 7>, match::equals<1, 1>>>>;
#elif defined(POLYGLOT_CASE_CONTENTS_ALWAYS_FIRST)
using invalid = polyglot::contents<polyglot::content<match::always>, polyglot::content<match::equals<1, 1>>>;

// Split policies
#elif defined(POLYGLOT_CASE_QUOTE_DUPLICATE_MARKER)
using invalid = split::quoted<split::implicit, quote, quote>;
#elif defined(POLYGLOT_CASE_QUOTE_DUPLICATE_MARKER_ESCAPE)
using other_escape = split::quote<split::sequence<0xAAu, '\0'>, split::sequence<0xAAu, '\0'>, split::sequence<0x7D>>;
using invalid = split::quoted<split::fixed<8>, quote, other_escape>;
#elif defined(POLYGLOT_CASE_QUOTE_SEPARATOR_MARKER)
using other = split::quote<split::sequence<0xAA>, split::sequence<0xAA>>;
using invalid = split::quoted<split::delimited<0xAAu, '\0'>, other, quote>;
#elif defined(POLYGLOT_CASE_QUOTE_DUPLICATE_MARKER_CLOSE)
using other_close = split::quote<split::sequence<0xAA, 0x00>, split::sequence<0xBB>>;
using invalid = split::quoted<split::implicit, quote, other_close>;
#elif defined(POLYGLOT_CASE_QUOTE_EMPTY_OPEN)
using invalid = split::quote<split::sequence<>, split::sequence<']'>>;
#elif defined(POLYGLOT_CASE_QUOTE_EMPTY_CLOSE)
using invalid = split::quote<split::sequence<'['>, split::sequence<>>;
#elif defined(POLYGLOT_CASE_QUOTE_DOUBLED_ESCAPE_MARKER)
using invalid = split::quote<split::sequence<'#', '#'>, split::sequence<'#', '#'>, split::sequence<'#'>>;
#elif defined(POLYGLOT_CASE_QUOTE_DOUBLED_ESCAPE_PREFIX)
using invalid = split::quote<split::sequence<0x7D, 0x7E, 0x7D, 0x7E, 0xAA>, split::sequence<0x7D, 0x7E, 0x7D, 0x7E, 0xAA>, split::sequence<0x7D, 0x7E>>;
#else
#error Unknown local schema test
#endif

static_assert(sizeof(invalid) > 0);
