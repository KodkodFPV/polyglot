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
#include <optional>
#include <expected>

namespace size = polyglot::size;
using U8 = polyglot::codec::bin::IntegerLE<std::uint8_t>;
using Byte = polyglot::Field<1, polyglot::Bytes<size::Fixed<1>>>;
using Pair = polyglot::Field<2, polyglot::Bytes<size::Fixed<2>>>;
using Rest = polyglot::Field<1, polyglot::Bytes<size::ToRegionEnd>>;
using Prefixed = polyglot::Field<2, polyglot::Bytes<size::Dynamic<1, U8>>>;

namespace match = polyglot::match;
namespace split = polyglot::split;
using Command = polyglot::Field<10, polyglot::Value<std::uint8_t, size::Fixed<1>, U8>>;
using OptionalKey = polyglot::Field<11, polyglot::Enum<int, size::Matched, polyglot::CaseByte<1, 'A'>, polyglot::CaseByte<0>>>;

template<typename Policy, typename... Fields>
using Message = polyglot::Contents<polyglot::Content<Policy, Fields...>>;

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
#elif defined(POLYGLOT_CASE_message_outside_contents)
using Invalid = Frame<polyglot::Content<polyglot::match::Always, Byte>>;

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
#elif defined(POLYGLOT_CASE_to_region_end_matched_suffix)
using Invalid = Frame<Rest, polyglot::Field<2, polyglot::Enum<int, size::Matched, polyglot::CaseByte<1, 'A'>, polyglot::CaseByte<2, 'B'>>>, polyglot::Stop<'!'>>;
#elif defined(POLYGLOT_CASE_to_region_end_length_after)
using Invalid = Frame<Rest, polyglot::Length<0, 0, 1, U8>>;
#elif defined(POLYGLOT_CASE_to_region_end_length_outside)
using Invalid = Frame<polyglot::Length<0, 0, 1, U8>, Rest>;
#elif defined(POLYGLOT_CASE_to_region_end_length_variable_suffix)
using Invalid = Frame<polyglot::Length<1, 3, 1, U8>, Rest, Prefixed, polyglot::Field<3, polyglot::Bytes<size::Fixed<1>>>, polyglot::Stop<'!'>>;
// Frames that could occupy no bytes
#elif defined(POLYGLOT_CASE_matched_empty_frame)
using Invalid = Frame<OptionalKey>;
#elif defined(POLYGLOT_CASE_matched_empty_message)
using Invalid = Frame<OptionalKey, polyglot::Contents<polyglot::Content<match::Equals<11, 1>, Byte>, polyglot::Content<match::Always>>>;
#elif defined(POLYGLOT_CASE_matched_empty_message_field)
using Invalid = Frame<Message<match::Always, OptionalKey>>;
// Contents
#elif defined(POLYGLOT_CASE_duplicate_contents)
using Invalid = Frame<Message<match::Always, Byte>, Message<match::Always, Byte>>;
#elif defined(POLYGLOT_CASE_contents_empty_frame)
using Invalid = Frame<polyglot::Contents<polyglot::Content<match::Always>>>;
#elif defined(POLYGLOT_CASE_contents_shared_id)
using Invalid = Frame<Command, Message<match::Always, polyglot::Field<10, polyglot::Bytes<size::Fixed<2>>>>>;

// Match keys
#elif defined(POLYGLOT_CASE_match_unknown_field)
using Invalid = Frame<Command, Message<match::Equals<11, 1>, Byte>>;
#elif defined(POLYGLOT_CASE_match_message_field)
using Invalid = Frame<Command, Message<match::Equals<1, 1>, Byte>>;
#elif defined(POLYGLOT_CASE_match_field_after)
using Invalid = Frame<Message<match::Equals<10, 1>, Byte>, Command>;
#elif defined(POLYGLOT_CASE_match_bytes_field)
using Invalid = Frame<Pair, Message<match::Equals<2, 1>, Byte>>;
#elif defined(POLYGLOT_CASE_match_tuple_field)
using Invalid = Frame<polyglot::Field<2, polyglot::Tuple<size::Fixed<1>, split::Implicit, Byte>>, Message<match::Equals<2, 1>, Byte>>;
#elif defined(POLYGLOT_CASE_match_list_field)
using Invalid = Frame<polyglot::Field<2, polyglot::List<polyglot::Bytes<size::Fixed<1>>, 1, 1, size::Fixed<1>, split::Implicit>>, Message<match::Equals<2, 1>, Byte>>;
#elif defined(POLYGLOT_CASE_match_floating_field)
using Invalid = Frame<polyglot::Field<2, polyglot::Value<float, size::Fixed<4>, polyglot::codec::bin::FloatLE<float>>>, Message<match::Equals<2, 1.0f>, Byte>>;
#elif defined(POLYGLOT_CASE_match_class_field)
struct Version { std::uint8_t major; };
struct VersionCodec
{
  using ValueT = Version;
  static constexpr bool accepts_size(std::size_t) { return true; }
  static std::expected<Version, polyglot::err::ID> decode(std::span<const std::uint8_t>);
  static std::optional<polyglot::err::ID> encode(Version, std::span<std::uint8_t>);
};
using Invalid = Frame<polyglot::Field<2, polyglot::Value<Version, size::Fixed<1>, VersionCodec>>, Message<match::Equals<2, Version{1}>, Byte>>;
#elif defined(POLYGLOT_CASE_match_value_range)
using Invalid = Frame<Command, Message<match::All<match::Equals<10, 300>>, Byte>>;
#elif defined(POLYGLOT_CASE_match_enum_case)
using Invalid = Frame<polyglot::Field<2, polyglot::Enum<int, size::Fixed<1>, polyglot::CaseByte<1, 1>>>, Message<match::Equals<2, 2>, Byte>>;

// Message boundaries
#elif defined(POLYGLOT_CASE_message_unbounded)
using Invalid = Frame<Command, polyglot::Contents<polyglot::Content<match::Equals<10, 1>, Byte>, polyglot::Content<match::Always, Rest>>>;
#elif defined(POLYGLOT_CASE_header_unbounded)
using Invalid = Frame<Rest, Message<match::Always, Pair>, polyglot::Stop<'!'>>;
#elif defined(POLYGLOT_CASE_message_length_limit)
using Invalid = Frame<polyglot::Length<2, 2, 1, U8>, Command, polyglot::Contents<polyglot::Content<match::Equals<10, 1>, Byte>, polyglot::Content<match::Always, polyglot::Field<1, polyglot::Bytes<size::Fixed<256>>>>>>;
#elif defined(POLYGLOT_CASE_message_length_sum)
using Invalid = Frame<polyglot::Length<1, 2, 1, U8>, Command, Message<match::Always, polyglot::Field<1, polyglot::Bytes<size::Fixed<255>>>>>;
#elif defined(POLYGLOT_CASE_message_scanned_later)
using Line = polyglot::Field<1, polyglot::Bytes<size::Terminated<0xBB, 0xAA, 0x00>>>;
using Invalid = Frame<Message<match::Always, Byte, polyglot::Field<2, polyglot::Tuple<size::ToRegionEnd, split::Implicit, Line>>>, polyglot::Stop<0xAA, 0x00>>;
#elif defined(POLYGLOT_CASE_message_scanned_stop)
using Line = polyglot::Field<1, polyglot::Bytes<size::Terminated<0xBB, 0xAA, 0x00>>>;
using Invalid = Frame<Message<match::Always, polyglot::Field<1, polyglot::Tuple<size::ToRegionEnd, split::Implicit, Line>>>, polyglot::Stop<0xAA, 0x00>>;
#elif defined(POLYGLOT_CASE_message_scanned_suffix)
using Line = polyglot::Field<1, polyglot::Bytes<size::Terminated<0xBB, 0xAA, 0x00>>>;
using Invalid = Frame<Message<match::Always, Rest>, polyglot::Field<2, polyglot::Tuple<size::Fixed<4>, split::Implicit, Line>>, polyglot::Stop<0xAA, 0x00>>;

#elif defined(POLYGLOT_CASE_length_limit)
using Invalid = Frame<polyglot::Length<1, 2, 1, U8>, polyglot::Field<1, polyglot::Bytes<size::Fixed<255>>>, Prefixed>;
#else
#error Unknown negative schema test
#endif

static_assert((polyglot::check::validate_structure(std::type_identity<Invalid>{}), true));
