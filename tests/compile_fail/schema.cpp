#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/policy/match.hpp>
#include <polyglot/schema/check/structure.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/binary_float_le.hpp>

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <span>
#include <expected>

namespace size = polyglot::size;
using u8 = polyglot::codec::bin::integer_le<std::uint8_t>;
using byte = polyglot::field<1, polyglot::bytes<size::fixed<1>>>;
using pair = polyglot::field<2, polyglot::bytes<size::fixed<2>>>;
using rest = polyglot::field<1, polyglot::bytes<size::implicit>>;
using quote = size::quote<size::sequence<'"'>, size::sequence<'"'>>;
using quotable = polyglot::field<1, polyglot::bytes<size::quotable<quote>>>;
using prefixed = polyglot::field<2, polyglot::bytes<size::dynamic<1, u8>>>;

namespace match = polyglot::match;
namespace split = polyglot::split;
using command = polyglot::field<10, polyglot::value<std::uint8_t, size::fixed<1>, u8>>;
using optional_key = polyglot::field<11, polyglot::enumeration<int, size::matched, polyglot::case_byte<1, 'A'>, polyglot::case_byte<0>>>;

template<typename Policy, typename... Fields>
using message = polyglot::contents<polyglot::content<Policy, Fields...>>;

std::uint8_t checksum(std::span<const std::uint8_t>) { return 0; }

template<typename... Fields>
using frame = polyglot::frame<Fields...>;

// Frame shape
#if defined(POLYGLOT_CASE_EMPTY_FRAME)
using invalid = frame<>;
#elif defined(POLYGLOT_CASE_UNSUPPORTED_FIELD)
using invalid = frame<int>;
#elif defined(POLYGLOT_CASE_UNWRAPPED_ELEMENT)
using invalid = frame<polyglot::bytes<size::fixed<1>>>;
#elif defined(POLYGLOT_CASE_MESSAGE_OUTSIDE_CONTENTS)
using invalid = frame<polyglot::content<polyglot::match::always, byte>>;

// Framing field counts
#elif defined(POLYGLOT_CASE_DUPLICATE_START)
using invalid = frame<polyglot::start<'A'>, polyglot::start<'B'>>;
#elif defined(POLYGLOT_CASE_DUPLICATE_STOP)
using invalid = frame<polyglot::stop<'A'>, polyglot::stop<'B'>>;
#elif defined(POLYGLOT_CASE_DUPLICATE_DELIMITER)
using invalid = frame<polyglot::delimiter<'A'>, polyglot::delimiter<'B'>>;
#elif defined(POLYGLOT_CASE_DUPLICATE_LENGTH)
using invalid = frame<polyglot::length<0, 0, 1, u8>, polyglot::length<0, 0, 1, u8>>;
#elif defined(POLYGLOT_CASE_DUPLICATE_CHECKSUM)
using invalid = frame<byte, polyglot::checksum<std::uint8_t, 1, 0, 0, u8, checksum>, polyglot::checksum<std::uint8_t, 1, 0, 0, u8, checksum>>;

// Framing field order
#elif defined(POLYGLOT_CASE_START_ORDER)
using invalid = frame<byte, polyglot::start<'A'>>;
#elif defined(POLYGLOT_CASE_STOP_ORDER)
using invalid = frame<polyglot::stop<'A'>, byte>;
#elif defined(POLYGLOT_CASE_DELIMITER_ORDER)
using invalid = frame<polyglot::delimiter<'A'>, byte>;
#elif defined(POLYGLOT_CASE_STOP_BEFORE_DELIMITER)
using invalid = frame<byte, polyglot::stop<'A'>, pair, polyglot::delimiter<'\n'>>;

// Field IDs
#elif defined(POLYGLOT_CASE_DUPLICATE_BYTES_ID)
using invalid = frame<byte, polyglot::field<1, polyglot::bytes<size::fixed<2>>>>;

// Framing ranges
#elif defined(POLYGLOT_CASE_LENGTH_FROM)
using invalid = frame<polyglot::length<2, 2, 1, u8>, byte>;
#elif defined(POLYGLOT_CASE_LENGTH_TO)
using invalid = frame<polyglot::length<0, 2, 1, u8>, byte>;
#elif defined(POLYGLOT_CASE_CHECKSUM_FROM)
using invalid = frame<polyglot::checksum<std::uint8_t, 1, 2, 2, u8, checksum>, byte>;
#elif defined(POLYGLOT_CASE_CHECKSUM_TO)
using invalid = frame<polyglot::checksum<std::uint8_t, 1, 1, 2, u8, checksum>, byte>;
#elif defined(POLYGLOT_CASE_CHECKSUM_SELF)
using invalid = frame<polyglot::checksum<std::uint8_t, 1, 0, 1, u8, checksum>, byte>;

// Root size::implicit boundaries
#elif defined(POLYGLOT_CASE_SIZE_IMPLICIT_UNBOUNDED)
using invalid = frame<rest>;
#elif defined(POLYGLOT_CASE_QUOTABLE_UNBOUNDED)
using invalid = frame<quotable>;
#elif defined(POLYGLOT_CASE_QUOTABLE_QUOTED_SUFFIX)
using invalid = frame<quotable, polyglot::field<2, polyglot::bytes<size::quoted<quote>>>, polyglot::stop<'!'>>;
#elif defined(POLYGLOT_CASE_SIZE_IMPLICIT_MULTIPLE)
using invalid = frame<rest, polyglot::field<2, polyglot::value<std::uint8_t, size::implicit, u8>>, polyglot::stop<'!'>>;
#elif defined(POLYGLOT_CASE_SIZE_IMPLICIT_VARIABLE_SUFFIX)
using invalid = frame<rest, prefixed, polyglot::stop<'!'>>;
#elif defined(POLYGLOT_CASE_SIZE_IMPLICIT_MATCHED_SUFFIX)
using invalid = frame<rest, polyglot::field<2, polyglot::enumeration<int, size::matched, polyglot::case_byte<1, 'A'>, polyglot::case_byte<2, 'B'>>>, polyglot::stop<'!'>>;
#elif defined(POLYGLOT_CASE_SIZE_IMPLICIT_LENGTH_AFTER)
using invalid = frame<rest, polyglot::length<0, 0, 1, u8>>;
#elif defined(POLYGLOT_CASE_SIZE_IMPLICIT_LENGTH_OUTSIDE)
using invalid = frame<polyglot::length<0, 0, 1, u8>, rest>;
#elif defined(POLYGLOT_CASE_SIZE_IMPLICIT_LENGTH_VARIABLE_SUFFIX)
using invalid = frame<polyglot::length<1, 3, 1, u8>, rest, prefixed, polyglot::field<3, polyglot::bytes<size::fixed<1>>>, polyglot::stop<'!'>>;
// Frames that could occupy no bytes
#elif defined(POLYGLOT_CASE_MATCHED_EMPTY_FRAME)
using invalid = frame<optional_key>;
#elif defined(POLYGLOT_CASE_MATCHED_EMPTY_MESSAGE)
using invalid = frame<optional_key, polyglot::contents<polyglot::content<match::equals<11, 1>, byte>, polyglot::content<match::always>>>;
#elif defined(POLYGLOT_CASE_MATCHED_EMPTY_MESSAGE_FIELD)
using invalid = frame<message<match::always, optional_key>>;
// Contents
#elif defined(POLYGLOT_CASE_DUPLICATE_CONTENTS)
using invalid = frame<message<match::always, byte>, message<match::always, byte>>;
#elif defined(POLYGLOT_CASE_CONTENTS_EMPTY_FRAME)
using invalid = frame<polyglot::contents<polyglot::content<match::always>>>;
#elif defined(POLYGLOT_CASE_CONTENTS_SHARED_ID)
using invalid = frame<command, message<match::always, polyglot::field<10, polyglot::bytes<size::fixed<2>>>>>;

// Match keys
#elif defined(POLYGLOT_CASE_MATCH_UNKNOWN_FIELD)
using invalid = frame<command, message<match::equals<11, 1>, byte>>;
#elif defined(POLYGLOT_CASE_MATCH_MESSAGE_FIELD)
using invalid = frame<command, message<match::equals<1, 1>, byte>>;
#elif defined(POLYGLOT_CASE_MATCH_FIELD_AFTER)
using invalid = frame<message<match::equals<10, 1>, byte>, command>;
#elif defined(POLYGLOT_CASE_MATCH_BYTES_FIELD)
using invalid = frame<pair, message<match::equals<2, 1>, byte>>;
#elif defined(POLYGLOT_CASE_MATCH_TUPLE_FIELD)
using invalid = frame<polyglot::field<2, polyglot::tuple<size::fixed<1>, split::implicit, byte>>, message<match::equals<2, 1>, byte>>;
#elif defined(POLYGLOT_CASE_MATCH_LIST_FIELD)
using invalid = frame<polyglot::field<2, polyglot::list<polyglot::bytes<size::fixed<1>>, 1, 1, size::fixed<1>, split::implicit>>, message<match::equals<2, 1>, byte>>;
#elif defined(POLYGLOT_CASE_MATCH_FLOATING_FIELD)
using invalid = frame<polyglot::field<2, polyglot::value<float, size::fixed<4>, polyglot::codec::bin::float_le<float>>>, message<match::equals<2, 1.0f>, byte>>;
#elif defined(POLYGLOT_CASE_MATCH_CLASS_FIELD)
struct version { std::uint8_t major; };
struct version_codec
{
  using value_type = version;
  static constexpr bool accepts_size(std::size_t) { return true; }
  static std::expected<version, polyglot::err::id> decode(std::span<const std::uint8_t>);
  static std::expected<std::size_t, polyglot::err::id> encode(version, std::span<std::uint8_t>);
};
using invalid = frame<polyglot::field<2, polyglot::value<version, size::fixed<1>, version_codec>>, message<match::equals<2, version{1}>, byte>>;
#elif defined(POLYGLOT_CASE_MATCH_VALUE_RANGE)
using invalid = frame<command, message<match::all<match::equals<10, 300>>, byte>>;
#elif defined(POLYGLOT_CASE_MATCH_ENUM_CASE)
using invalid = frame<polyglot::field<2, polyglot::enumeration<int, size::fixed<1>, polyglot::case_byte<1, 1>>>, message<match::equals<2, 2>, byte>>;

// Message boundaries
#elif defined(POLYGLOT_CASE_MESSAGE_UNBOUNDED)
using invalid = frame<command, polyglot::contents<polyglot::content<match::equals<10, 1>, byte>, polyglot::content<match::always, rest>>>;
#elif defined(POLYGLOT_CASE_MESSAGE_VARIABLE_SUFFIX)
using invalid = frame<message<match::always, rest, polyglot::field<2, polyglot::bytes<size::dynamic<1, u8>>>>, polyglot::stop<'!'>>;
#elif defined(POLYGLOT_CASE_MESSAGE_VARIABLE_TAIL)
using invalid = frame<polyglot::length<1, 2, 1, u8>, message<match::always, rest>, polyglot::field<2, polyglot::bytes<size::dynamic<1, u8>>>>;
#elif defined(POLYGLOT_CASE_HEADER_UNBOUNDED)
using invalid = frame<rest, message<match::always, pair>, polyglot::stop<'!'>>;
#elif defined(POLYGLOT_CASE_MESSAGE_LENGTH_LIMIT)
using invalid = frame<polyglot::length<2, 2, 1, u8>, command, polyglot::contents<polyglot::content<match::equals<10, 1>, byte>, polyglot::content<match::always, polyglot::field<1, polyglot::bytes<size::fixed<256>>>>>>;
#elif defined(POLYGLOT_CASE_MESSAGE_LENGTH_SUM)
using invalid = frame<polyglot::length<1, 2, 1, u8>, command, message<match::always, polyglot::field<1, polyglot::bytes<size::fixed<255>>>>>;
#elif defined(POLYGLOT_CASE_MESSAGE_SEPARATOR_MARKER)
using items = polyglot::list<polyglot::bytes<size::implicit>, 0, 4, size::implicit, split::delimited<0xAA, 0x00>>;
using invalid = frame<message<match::always, byte, polyglot::field<2, items>>, polyglot::stop<0xAA, 0x00>>;

#elif defined(POLYGLOT_CASE_LENGTH_LIMIT)
using invalid = frame<polyglot::length<1, 2, 1, u8>, polyglot::field<1, polyglot::bytes<size::fixed<255>>>, prefixed>;

// Optional fields
#elif defined(POLYGLOT_CASE_OPTIONAL_IN_FRAME)
using invalid = frame<byte, polyglot::optional<pair>>;
#elif defined(POLYGLOT_CASE_OPTIONAL_BEFORE_REQUIRED_IN_MESSAGE)
using row = polyglot::tuple<size::terminated<'\n'>, split::delimited<','>, polyglot::optional<byte>, pair>;
using invalid = frame<message<match::always, polyglot::field<3, row>>>;
#else
#error Unknown negative schema test
#endif

static_assert((polyglot::check::validate_structure(std::type_identity<invalid>{}), true));
