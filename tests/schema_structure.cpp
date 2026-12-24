#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/check/structure.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>

#include "checksum.hpp"

#include <cstdint>
#include <type_traits>

using namespace polyglot;

using U8 = codec::bin::IntegerLE<std::uint8_t>;
using U16 = codec::bin::IntegerLE<std::uint16_t>;

using Byte = Bytes<size::Fixed<1>>;
using Pair = Bytes<size::Fixed<2>>;
using Rest = Bytes<size::ToRegionEnd>;
using Prefixed = Bytes<size::Dynamic<1, U8>>;
using Line = Bytes<size::Terminated<'\n'>>;

template<typename... Fields>
consteval bool valid_structure()
{
  check::validate_structure(std::type_identity<Frame<Fields...>>{});
  return true;
}

template<typename Element>
consteval bool valid_element()
{
  return valid_structure<Field<1, Element>>();
}

namespace frame_shape
{
  static_assert(valid_structure<Field<1, Byte>>());
  static_assert(valid_structure<Start<'$'>, Field<1, Byte>>());
  static_assert(valid_structure<Field<1, Byte>, Stop<'\r', '\n'>>());
  static_assert(valid_structure<Field<1, Byte>, Delimiter<'\n'>>());
  static_assert(valid_structure<Field<1, Byte>, Stop<'\r'>, Delimiter<'\n'>>());
  // Framing fields alone form a frame.
  static_assert(valid_structure<Start<'$'>>() && valid_structure<Stop<'\r'>>() && valid_structure<Delimiter<'\n'>>());
  // Every framing kind in its required order.
  static_assert(valid_structure<Start<'$'>, Length<1, 3, 1, U8>, Field<1, Byte>, Field<2, Byte>, Checksum<std::uint8_t, 1, 1, 2, U8, checksum8>, Stop<'\r'>, Delimiter<'\n'>>());
  // A length range may include the Length field itself.
  static_assert(valid_structure<Length<0, 1, 1, U8>, Field<1, Byte>>());
  // A checksum range may touch, but not include, the Checksum field.
  static_assert(valid_structure<Field<1, Byte>, Checksum<std::uint8_t, 1, 0, 0, U8, checksum8>>());
  static_assert(valid_structure<Checksum<std::uint8_t, 1, 1, 1, U8, checksum8>, Field<1, Byte>>());
  // A container occupies one top-level position of a framing range.
  static_assert(valid_structure<Length<1, 1, 1, U8>, Field<1, Tuple<size::Fixed<2>, split::Implicit, Field<1, Byte>, Field<2, Byte>>>>());
}

namespace field_identity
{
  enum class Root { Head, Body };
  enum class Item { Head, Tail };

  using Record = Tuple<size::Fixed<2>, split::Implicit, Field<Item::Head, Byte>, Field<Item::Tail, Byte>>;

  // Differently typed IDs never collide.
  static_assert(valid_structure<Field<Root::Head, Byte>, Field<Root::Body, Record>, Field<0, Byte>, Field<0u, Byte>>());
  // A nested scope reuses the IDs of its enclosing scope.
  static_assert(valid_structure<Field<Root::Head, Tuple<size::Fixed<1>, split::Implicit, Field<Root::Head, Byte>>>>());
  // Repeated records share their member IDs.
  static_assert(valid_structure<Field<Root::Body, List<Record, 1, 4, size::Dynamic<1, U8>, split::Implicit>>>());
}

namespace size_policies
{
  template<typename Policy>
  consteval bool every_element()
  {
    return valid_structure<Field<1, Bytes<Policy>>, Field<2, Value<std::uint8_t, Policy, U8>>, Field<3, Enum<int, Policy, CaseByte<0, 'A'>>>, Stop<'!'>>();
  }

  static_assert(every_element<size::Fixed<1>>());
  static_assert(every_element<size::Dynamic<1, U8>>());
  static_assert(every_element<size::Terminated<';'>>());
  // A value may use any compile-time width accepted by its codec.
  static_assert(valid_structure<Field<1, Value<std::uint16_t, size::Fixed<1>, U16>>>());
  static_assert(valid_structure<Field<1, Value<std::uint16_t, size::Fixed<2>, U16>>>());
  // Policies that may resolve to zero content bytes stay valid.
  static_assert(valid_structure<Field<1, Prefixed>>());
  static_assert(valid_structure<Field<1, Line>>());
}

namespace root_boundaries
{
  // A terminal marker supplies the end.
  static_assert(valid_structure<Field<1, Rest>, Stop<'!'>>());
  static_assert(valid_structure<Field<1, Rest>, Delimiter<'\n'>>());
  static_assert(valid_structure<Field<1, Rest>, Stop<'!'>, Delimiter<'\n'>>());
  // Known fixed suffixes are reserved before the marker.
  static_assert(valid_structure<Field<1, Rest>, Field<2, Pair>, Stop<'!'>>());
  static_assert(valid_structure<Field<1, Rest>, Checksum<std::uint8_t, 1, 0, 0, U8, checksum8>, Stop<'!'>>());
  // A preceding Length bounds the ToRegionEnd field.
  static_assert(valid_structure<Length<0, 1, 1, U8>, Field<1, Rest>>());
  static_assert(valid_structure<Length<1, 1, 1, U8>, Field<1, Rest>>());
  // Fields outside the length range do not restrict the calculation.
  static_assert(valid_structure<Length<1, 1, 1, U8>, Field<1, Rest>, Field<2, Prefixed>, Stop<'!'>>());
  static_assert(valid_structure<Length<1, 2, 1, U8>, Field<1, Rest>, Field<2, Pair>, Field<3, Prefixed>>());
  // One ToRegionEnd field uses the length range, the next uses the marker.
  static_assert(valid_structure<Length<1, 1, 1, U8>, Field<1, Rest>, Field<2, Rest>, Stop<'!'>>());
  // A later Length validates an independently bounded range.
  static_assert(valid_structure<Field<1, Rest>, Length<0, 0, 1, U8>, Stop<'!'>>());
  static_assert(valid_structure<Field<1, Tuple<size::ToRegionEnd, split::Implicit, Field<1, Rest>>>, Length<0, 0, 1, U8>, Stop<'!'>>());
}

namespace implicit_split
{
  using Exact = Tuple<size::Fixed<3>, split::Implicit, Field<1, Byte>, Field<2, Pair>>;
  using Variable = Tuple<size::Fixed<8>, split::Implicit, Field<1, Prefixed>, Field<2, Line>>;
  using Reserved = Tuple<size::Fixed<10>, split::Implicit, Field<1, Pair>, Field<2, Rest>, Field<3, Byte>>;
  using Trailing = Tuple<size::Dynamic<1, U8>, split::Implicit, Field<1, Byte>, Field<2, Rest>>;
  using Records = List<Tuple<size::Fixed<3>, split::Implicit, Field<1, Byte>, Field<2, Pair>>, 0, 8, size::Dynamic<1, U8>, split::Implicit>;
  using Counted = List<Pair, 3, 3, size::Fixed<6>, split::Implicit>;
  // A container's own Fixed size supplies a reserved suffix width.
  using Suffix = Tuple<size::Fixed<7>, split::Implicit, Field<1, Rest>, Field<2, Exact>>;

  static_assert(valid_element<Exact>());
  static_assert(valid_element<Variable>());
  static_assert(valid_element<Reserved>());
  static_assert(valid_element<Trailing>());
  static_assert(valid_element<Records>());
  static_assert(valid_element<Counted>());
  static_assert(valid_element<Suffix>());
  // A bounded list supplies every repetition's region.
  static_assert(valid_element<List<Line, 1, 4, size::Dynamic<1, U8>, split::Implicit>>());
}

namespace fixed_split
{
  template<typename Element>
  consteval bool slot()
  {
    return valid_element<Tuple<size::Fixed<8>, split::Fixed<8>, Field<1, Element>>>();
  }

  // Every child policy that can consume a complete eight-byte slot.
  static_assert(slot<Bytes<size::Fixed<8>>>());
  static_assert(slot<Bytes<size::Dynamic<1, U8>>>());
  static_assert(slot<Bytes<size::Terminated<0>>>());
  static_assert(slot<Rest>());
  // Each slot bounds its own ToRegionEnd element.
  static_assert(valid_element<Tuple<size::Fixed<4>, split::Fixed<2>, Field<1, Rest>, Field<2, Rest>>>());
  static_assert(valid_element<List<Rest, 1, 3, size::Fixed<6>, split::Fixed<2>>>());
  static_assert(valid_element<List<Pair, 1, 3, size::Dynamic<1, U8>, split::Fixed<2>>>());
}

namespace contents
{
  using Command = Field<10, Value<std::uint8_t, size::Fixed<1>, U8>>;
  using Reply = Field<11, Enum<int, size::Terminated<':'>, CaseStr<1, "+CSQ">, CaseStr<2, "+CREG">>>;

  // Messages may share an ID, and a message may be empty beside another frame member.
  static_assert(valid_structure<Command, Contents<Content<match::Equals<10, 1>, Field<1, Byte>>, Content<match::Equals<10, 255>, Field<1, Pair>>, Content<match::Always>>>());
  static_assert(valid_structure<Contents<Content<match::Always, Field<1, Byte>>>>());
  static_assert(valid_structure<Command, Reply, Contents<Content<match::All<match::Equals<10, 'A'>, match::Equals<11, 2>>, Field<1, Byte>>>>());

  // Each message finds its own end: by a prefix, or by the frame.
  using Messages = Contents<Content<match::Equals<10, 1>, Field<1, Prefixed>>, Content<match::Always, Field<1, Rest>>>;
  static_assert(valid_structure<Command, Messages, Stop<0x03>>());
  static_assert(valid_structure<Length<2, 2, 1, U8>, Command, Messages>());
  static_assert(valid_structure<Length<1, 1, 1, U8>, Field<12, Rest>, Command, Contents<Content<match::Always, Field<1, Byte>>>>());

  // A Length fixes the position of the stop, so a terminator inside the message may contain it.
  using Terminated = Field<1, Tuple<size::ToRegionEnd, split::Implicit, Field<1, Bytes<size::Terminated<0xBB, 0xAA, 0x00>>>>>;
  static_assert(valid_structure<Length<1, 1, 1, U8>, Contents<Content<match::Always, Terminated>>, Stop<0xAA, 0x00>>());

  // A field that ends before the scan starts may contain the stop, in the message or in the header.
  using Marked = Bytes<size::Terminated<0xBB, 0xAA, 0x00>>;
  static_assert(valid_structure<Contents<Content<match::Always, Field<1, Marked>, Field<2, Rest>>>, Stop<0xAA, 0x00>>());
  static_assert(valid_structure<Field<12, Marked>, Contents<Content<match::Always, Field<1, Rest>>>, Stop<0xAA, 0x00>>());

  // A Length that covers only the header does not limit the message.
  static_assert(valid_structure<Length<1, 1, 1, U8>, Command, Contents<Content<match::Always, Field<1, Bytes<size::Fixed<300>>>>>>());

  // Keys differ in value, although a conversion to a common type would make them equal.
  using Wide = Field<13, Value<std::int64_t, size::Fixed<8>, codec::bin::IntegerLE<std::int64_t>>>;
  static_assert(valid_structure<Wide, Contents<Content<match::Equals<13, -1>>, Content<match::Equals<13, 4294967295u>>, Content<match::Equals<13, true>>, Content<match::Equals<13, 'A'>>>>());
}

namespace delimited_split
{
  using Fields = Tuple<size::Terminated<'\n'>, split::Delimited<','>, Field<1, Rest>, Field<2, Rest>, Field<3, Rest>>;
  using Items = List<Rest, 0, 8, size::ToRegionEnd, split::Delimited<','>>;
  using Wide = Tuple<size::Dynamic<1, U8>, split::Delimited<'\r', '\n'>, Field<1, Rest>, Field<2, Prefixed>>;
  // Omitted positions consume separators only, not their declared child sizes.
  using Omitted = Tuple<size::Fixed<1>, split::Delimited<','>, Field<1, Bytes<size::Fixed<8>>>, Field<2, Bytes<size::Fixed<8>>>>;
  using OmittedList = List<Bytes<size::Fixed<8>>, 2, 4, size::Fixed<1>, split::Delimited<','>>;
  using Empty = List<Rest, 0, 4, size::Fixed<1>, split::Delimited<','>>;
  // Three bytes lie between the smallest and largest content, although only 1, 5, and 9 can occur.
  using Unreachable = Tuple<size::Fixed<3>, split::Delimited<','>, Field<1, Bytes<size::Fixed<4>>>, Field<2, Bytes<size::Fixed<4>>>>;

  static_assert(valid_element<Fields>());
  static_assert(valid_structure<Length<1, 1, 1, U8>, Field<1, Items>>());
  static_assert(valid_element<Wide>());
  static_assert(valid_element<Omitted>());
  static_assert(valid_element<OmittedList>());
  static_assert(valid_element<Empty>());
  static_assert(valid_element<Unreachable>());
}

namespace enclosure
{
  using Quote = split::Quote<split::Sequence<'"'>, split::Sequence<'\\'>>;
  using Binary = split::Quote<split::Sequence<0xAA, 0x55>, split::Sequence<0x7D, 0x7E>>;
  using Bare = split::Quote<split::Sequence<'\''>>;

  // Both fixed-slot width branches: unquoted K == N and enclosed K + 2 * M == N.
  static_assert(valid_element<Tuple<size::Fixed<5>, split::Quoted<split::Fixed<5>, Quote>, Field<1, Bytes<size::Fixed<5>>>>>());
  static_assert(valid_element<Tuple<size::Fixed<5>, split::Quoted<split::Fixed<5>, Quote>, Field<1, Bytes<size::Fixed<3>>>>>());
  static_assert(valid_element<Tuple<size::Fixed<9>, split::Quoted<split::Fixed<9>, Binary>, Field<1, Bytes<size::Fixed<5>>>>>());
  static_assert(valid_element<Tuple<size::Fixed<5>, split::Quoted<split::Fixed<5>, Quote>, Field<1, Rest>>>());
  // Quoted delimited and implicit bases.
  static_assert(valid_element<Tuple<size::Terminated<'\n'>, split::Quoted<split::Delimited<','>, Quote, Bare>, Field<1, Rest>, Field<2, Rest>>>());
  static_assert(valid_element<Tuple<size::Fixed<6>, split::Quoted<split::Implicit, Quote>, Field<1, Byte>, Field<2, Rest>>>());
  static_assert(valid_element<List<Byte, 1, 2, size::Dynamic<1, U8>, split::Quoted<split::Fixed<1>, Quote>>>());
  // Distinct markers of different lengths at one level.
  static_assert(valid_element<Tuple<size::Dynamic<1, U8>, split::Quoted<split::Delimited<','>, Quote, Binary, Bare>, Field<1, Rest>>>());
}

namespace known_widths
{
  template<std::size_t N>
  using Raw = Bytes<size::Fixed<N>>;
  using Number = Value<std::uint32_t, size::ToRegionEnd, codec::bin::IntegerLE<std::uint32_t>>;

  // A codec may accept several widths, including one narrower than its type.
  static_assert(valid_element<Tuple<size::Fixed<4>, split::Fixed<2>, Field<1, Number>, Field<2, Number>>>());
  // A nested container fills its parent's width exactly.
  static_assert(valid_element<Tuple<size::Fixed<4>, split::Implicit, Field<1, Tuple<size::ToRegionEnd, split::Implicit, Field<1, Raw<4>>>>>>());
  static_assert(valid_element<Tuple<size::Fixed<5>, split::Implicit, Field<1, Tuple<size::Terminated<'\n'>, split::Implicit, Field<1, Raw<4>>>>>>());
  // One enum case of the slot's width is enough.
  static_assert(valid_element<Tuple<size::Fixed<2>, split::Fixed<2>, Field<1, Enum<int, size::ToRegionEnd, CaseByte<0, 'A'>, CaseByte<1, 'A', 'B'>>>>>());
  // The largest delimited content: every position present.
  static_assert(valid_element<Tuple<size::Fixed<3>, split::Delimited<','>, Field<1, Byte>, Field<2, Byte>>>());
  static_assert(valid_element<List<Byte, 1, 2, size::Fixed<3>, split::Delimited<','>>>());
  // A terminator may fill the whole slot of an optional element.
  static_assert(valid_element<Tuple<size::Fixed<1>, split::Fixed<1>, Field<1, List<Byte, 0, 1, size::Terminated<'\n'>, split::Implicit>>>>());
  // Prefixes and lengths at the limit of their codec.
  static_assert(valid_element<Tuple<size::Dynamic<1, U8>, split::Implicit, Field<1, Raw<255>>>>());
  static_assert(valid_element<Tuple<size::Dynamic<2, codec::ascii::Decimal<std::uint16_t>>, split::Implicit, Field<1, Raw<99>>>>());
  static_assert(valid_structure<Length<1, 1, 1, U8>, Field<1, Raw<255>>>());
}

namespace nested_separators
{
  using Quote = split::Quote<split::Sequence<'"'>>;
  using Items = List<Rest, 0, 4, size::ToRegionEnd, split::Delimited<','>>;

  // Different separators nest freely.
  static_assert(valid_element<List<Items, 0, 4, size::Terminated<'\n'>, split::Delimited<';'>>>());
  // An enclosure can hide the inner separators from its own container.
  static_assert(valid_element<List<Items, 0, 4, size::Terminated<'\n'>, split::Quoted<split::Delimited<','>, Quote>>>());
  // A single position never needs its separator.
  static_assert(valid_element<List<List<Rest, 0, 1, size::ToRegionEnd, split::Delimited<','>>, 0, 4, size::Terminated<'\n'>, split::Delimited<','>>>());
  static_assert(valid_element<List<Rest, 0, 1, size::Terminated<','>, split::Delimited<','>>>());
  static_assert(valid_element<Tuple<size::Terminated<','>, split::Delimited<','>, Field<1, Rest>>>());
}

namespace nested_terminators
{
  using Inner = Bytes<size::Terminated<0xAA, 0x00>>;

  // Different sequences nest freely.
  static_assert(valid_element<Tuple<size::Terminated<0xBB>, split::Implicit, Field<1, Inner>>>());
  // A shared prefix alone is not a conflict.
  static_assert(valid_element<Tuple<size::Terminated<0xAA, 0xBB>, split::Implicit, Field<1, Inner>>>());
  // Containment is one-directional: a shorter descendant terminator is allowed.
  static_assert(valid_element<Tuple<size::Terminated<0xAA, 0x00>, split::Implicit, Field<1, Bytes<size::Terminated<0xAA>>>>>());
  // Siblings may share a terminator.
  static_assert(valid_element<Tuple<size::Fixed<4>, split::Implicit, Field<1, Inner>, Field<2, Inner>>>());
  // A separator that is a prefix of the terminator is not an equal sequence.
  static_assert(valid_element<Tuple<size::Terminated<'\r', '\n'>, split::Delimited<'\r'>, Field<1, Rest>, Field<2, Rest>>>());

  // A marker checked at a numerically determined position imposes no scan conflict.
  static_assert(valid_structure<Length<1, 1, 1, U8>, Field<1, Tuple<size::ToRegionEnd, split::Implicit, Field<1, Inner>>>, Stop<0xAA, 0x00>>());
  static_assert(valid_structure<Field<1, Tuple<size::Fixed<4>, split::Implicit, Field<1, Inner>>>, Stop<0xAA, 0x00>>());
  static_assert(valid_structure<Field<1, Tuple<size::Dynamic<1, U8>, split::Implicit, Field<1, Inner>>>, Stop<0xAA, 0x00>>());
  // Fields outside the scanned region keep their terminators.
  static_assert(valid_structure<Field<1, Inner>, Field<2, Rest>, Stop<0xAA, 0x00>>());
  // Stop takes precedence over Delimiter as the scanned marker.
  static_assert(valid_structure<Field<1, Tuple<size::ToRegionEnd, split::Implicit, Field<1, Inner>>>, Stop<'!'>, Delimiter<0xAA, 0x00>>());
}

namespace element_counts
{
  static_assert(valid_element<List<Byte, 0, 1, size::Fixed<1>, split::Implicit>>());
  static_assert(valid_element<List<Byte, 1, 1, size::Fixed<1>, split::Implicit>>());
  static_assert(valid_element<List<Byte, 0, 255, size::Dynamic<1, U8>, split::Implicit>>());
  // An implicit ToRegionEnd element needs a bounded region and a capacity of one.
  static_assert(valid_element<List<Rest, 1, 1, size::Dynamic<1, U8>, split::Implicit>>());
}

namespace enum_cases
{
  enum class Mode : std::uint8_t { Off, On };

  static_assert(valid_element<Enum<Mode, size::Fixed<4>, CaseByte<Mode::Off, 'O', 'F', 'F'>, CaseByte<Mode::On, 'O', 'N'>>>());
  static_assert(valid_element<Enum<int, size::Dynamic<1, U8>, CaseByte<0>, CaseByte<1, 'A'>, CaseByte<2, 'A', 0>>>());
  static_assert(valid_element<Enum<int, size::Terminated<';'>, CaseByte<0>, CaseByte<1, 'A', 0>>>());
  static_assert(valid_structure<Field<1, Enum<int, size::ToRegionEnd, CaseByte<0, 'A'>>>, Stop<'!'>>());
  // A case may contain the stop when the scan starts after the Enum, or when a Length already states the position of the stop.
  static_assert(valid_structure<Field<1, Enum<int, size::Matched, CaseStr<1, "OK\r\n">>>, Field<2, Rest>, Stop<'\r', '\n'>>());
  static_assert(valid_structure<Length<1, 1, 1, U8>, Field<1, Enum<int, size::ToRegionEnd, CaseStr<1, "OK\r\n">>>, Stop<'\r', '\n'>>());
  // A part of a scanned sequence is not a conflict.
  static_assert(valid_element<Tuple<size::Terminated<'\r', '\n'>, split::Implicit, Field<1, Enum<int, size::Matched, CaseStr<1, "OK\r">, CaseStr<0, "">>>>>());
  // Padding to the fixed width keeps distinct representations distinct.
  static_assert(valid_element<Enum<int, size::Fixed<2>, CaseByte<0, 'A'>, CaseByte<1, 'A', 'B'>>>());
}

namespace composition
{
  using Signal = Tuple<size::Fixed<3>, split::Implicit, Field<1, Byte>, Field<2, Pair>>;
  using Signals = List<Signal, 0, 8, size::Dynamic<1, U8>, split::Implicit>;

  static_assert(valid_structure<Start<'@'>, Length<2, 2, 1, U8>, Field<1, Byte>, Field<2, Signals>, Checksum<std::uint8_t, 1, 0, 3, U8, checksum8>, Stop<'\r', '\n'>>());
}
