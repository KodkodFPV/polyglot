#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/check/structure.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/ascii_decimal.hpp>

#include "checksum.hpp"

#include <cstdint>
#include <type_traits>

using namespace polyglot;

using u8 = codec::bin::integer_le<std::uint8_t>;
using u16 = codec::bin::integer_le<std::uint16_t>;

using byte = bytes<size::fixed<1>>;
using pair = bytes<size::fixed<2>>;
using rest = bytes<size::to_region_end>;
using prefixed = bytes<size::dynamic<1, u8>>;
using line = bytes<size::terminated<'\n'>>;

template<typename... Fields>
consteval bool valid_structure()
{
  check::validate_structure(std::type_identity<frame<Fields...>>{});
  return true;
}

template<typename Element>
consteval bool valid_element()
{
  return valid_structure<field<1, Element>>();
}

namespace frame_shape
{
  static_assert(valid_structure<field<1, byte>>());
  static_assert(valid_structure<start<'$'>, field<1, byte>>());
  static_assert(valid_structure<field<1, byte>, stop<'\r', '\n'>>());
  static_assert(valid_structure<field<1, byte>, delimiter<'\n'>>());
  static_assert(valid_structure<field<1, byte>, stop<'\r'>, delimiter<'\n'>>());
  // Framing fields alone form a frame.
  static_assert(valid_structure<start<'$'>>() && valid_structure<stop<'\r'>>() && valid_structure<delimiter<'\n'>>());
  // Every framing kind in its required order.
  static_assert(valid_structure<start<'$'>, length<1, 3, 1, u8>, field<1, byte>, field<2, byte>, checksum<std::uint8_t, 1, 1, 2, u8, checksum8>, stop<'\r'>, delimiter<'\n'>>());
  // A length range may include the length field itself.
  static_assert(valid_structure<length<0, 1, 1, u8>, field<1, byte>>());
  // A checksum range may touch, but not include, the checksum field.
  static_assert(valid_structure<field<1, byte>, checksum<std::uint8_t, 1, 0, 0, u8, checksum8>>());
  static_assert(valid_structure<checksum<std::uint8_t, 1, 1, 1, u8, checksum8>, field<1, byte>>());
  // A container occupies one top-level position of a framing range.
  static_assert(valid_structure<length<1, 1, 1, u8>, field<1, tuple<size::fixed<2>, split::implicit, field<1, byte>, field<2, byte>>>>());
}

namespace field_identity
{
  enum class root { head, body };
  enum class item { head, tail };

  using record = tuple<size::fixed<2>, split::implicit, field<item::head, byte>, field<item::tail, byte>>;

  // Differently typed IDs never collide.
  static_assert(valid_structure<field<root::head, byte>, field<root::body, record>, field<0, byte>, field<0u, byte>>());
  // A nested scope reuses the IDs of its enclosing scope.
  static_assert(valid_structure<field<root::head, tuple<size::fixed<1>, split::implicit, field<root::head, byte>>>>());
  // Repeated records share their member IDs.
  static_assert(valid_structure<field<root::body, list<record, 1, 4, size::dynamic<1, u8>, split::implicit>>>());
}

namespace size_policies
{
  template<typename Policy>
  consteval bool every_element()
  {
    return valid_structure<field<1, bytes<Policy>>, field<2, value<std::uint8_t, Policy, u8>>, field<3, enumeration<int, Policy, case_byte<0, 'A'>>>, stop<'!'>>();
  }

  static_assert(every_element<size::fixed<1>>());
  static_assert(every_element<size::dynamic<1, u8>>());
  static_assert(every_element<size::terminated<';'>>());
  // A value may use any compile-time width accepted by its codec.
  static_assert(valid_structure<field<1, value<std::uint16_t, size::fixed<1>, u16>>>());
  static_assert(valid_structure<field<1, value<std::uint16_t, size::fixed<2>, u16>>>());
  // Policies that may resolve to zero content bytes stay valid.
  static_assert(valid_structure<field<1, prefixed>>());
  static_assert(valid_structure<field<1, line>>());
}

namespace root_boundaries
{
  // A terminal marker supplies the end.
  static_assert(valid_structure<field<1, rest>, stop<'!'>>());
  static_assert(valid_structure<field<1, rest>, delimiter<'\n'>>());
  static_assert(valid_structure<field<1, rest>, stop<'!'>, delimiter<'\n'>>());
  // Known fixed suffixes are reserved before the marker.
  static_assert(valid_structure<field<1, rest>, field<2, pair>, stop<'!'>>());
  static_assert(valid_structure<field<1, rest>, checksum<std::uint8_t, 1, 0, 0, u8, checksum8>, stop<'!'>>());
  // A preceding length bounds the to_region_end field.
  static_assert(valid_structure<length<0, 1, 1, u8>, field<1, rest>>());
  static_assert(valid_structure<length<1, 1, 1, u8>, field<1, rest>>());
  // Fields outside the length range do not restrict the calculation.
  static_assert(valid_structure<length<1, 1, 1, u8>, field<1, rest>, field<2, prefixed>, stop<'!'>>());
  static_assert(valid_structure<length<1, 2, 1, u8>, field<1, rest>, field<2, pair>, field<3, prefixed>>());
  // One to_region_end field uses the length range, the next uses the marker.
  static_assert(valid_structure<length<1, 1, 1, u8>, field<1, rest>, field<2, rest>, stop<'!'>>());
  // A later length validates an independently bounded range.
  static_assert(valid_structure<field<1, rest>, length<0, 0, 1, u8>, stop<'!'>>());
  static_assert(valid_structure<field<1, tuple<size::to_region_end, split::implicit, field<1, rest>>>, length<0, 0, 1, u8>, stop<'!'>>());
}

namespace implicit_split
{
  using exact = tuple<size::fixed<3>, split::implicit, field<1, byte>, field<2, pair>>;
  using variable = tuple<size::fixed<8>, split::implicit, field<1, prefixed>, field<2, line>>;
  using reserved = tuple<size::dynamic<1, u8>, split::implicit, field<1, pair>, field<2, rest>, field<3, byte>>;
  using trailing = tuple<size::dynamic<1, u8>, split::implicit, field<1, byte>, field<2, rest>>;
  using records = list<tuple<size::fixed<3>, split::implicit, field<1, byte>, field<2, pair>>, 0, 8, size::dynamic<1, u8>, split::implicit>;
  using counted = list<pair, 3, 3, size::fixed<6>, split::implicit>;
  // A container's own fixed size supplies a reserved suffix width.
  using suffix = tuple<size::dynamic<1, u8>, split::implicit, field<1, rest>, field<2, exact>>;

  static_assert(valid_element<exact>());
  static_assert(valid_element<variable>());
  static_assert(valid_element<reserved>());
  static_assert(valid_element<trailing>());
  static_assert(valid_element<records>());
  static_assert(valid_element<counted>());
  static_assert(valid_element<suffix>());
  // A bounded list supplies every repetition's region.
  static_assert(valid_element<list<line, 1, 4, size::dynamic<1, u8>, split::implicit>>());
}

namespace fixed_split
{
  template<typename Element>
  consteval bool slot()
  {
    return valid_element<tuple<size::fixed<8>, split::fixed<8>, field<1, Element>>>();
  }

  // Every child policy that can consume a complete eight-byte slot.
  static_assert(slot<bytes<size::fixed<8>>>());
  static_assert(slot<bytes<size::dynamic<1, u8>>>());
  static_assert(slot<bytes<size::terminated<0>>>());
  static_assert(valid_element<tuple<size::fixed<4>, split::fixed<2>, field<1, pair>, field<2, pair>>>());
  static_assert(valid_element<list<pair, 1, 3, size::fixed<6>, split::fixed<2>>>());
  static_assert(valid_element<list<pair, 1, 3, size::dynamic<1, u8>, split::fixed<2>>>());
}

namespace messages
{
  using command = field<10, value<std::uint8_t, size::fixed<1>, u8>>;
  using reply = field<11, enumeration<int, size::terminated<':'>, case_str<1, "+CSQ">, case_str<2, "+CREG">>>;

  // Messages may share an ID, and a message may be empty beside another frame member.
  static_assert(valid_structure<command, contents<content<match::equals<10, 1>, field<1, byte>>, content<match::equals<10, 255>, field<1, pair>>, content<match::always>>>());
  static_assert(valid_structure<contents<content<match::always, field<1, byte>>>>());
  static_assert(valid_structure<command, reply, contents<content<match::all<match::equals<10, 'A'>, match::equals<11, 2>>, field<1, byte>>>>());

  // Each message finds its own end: by a prefix, or by the frame.
  using messages_type = contents<content<match::equals<10, 1>, field<1, prefixed>>, content<match::always, field<1, rest>>>;
  static_assert(valid_structure<command, messages_type, stop<0x03>>());
  static_assert(valid_structure<length<2, 2, 1, u8>, command, messages_type>());
  static_assert(valid_structure<length<1, 1, 1, u8>, field<12, rest>, command, contents<content<match::always, field<1, byte>>>>());

  // A terminator inside the message may contain the stop, whether or not a length fixes the position of the stop.
  using terminated = field<1, tuple<size::to_region_end, split::implicit, field<1, bytes<size::terminated<0xBB, 0xAA, 0x00>>>>>;
  static_assert(valid_structure<length<1, 1, 1, u8>, contents<content<match::always, terminated>>, stop<0xAA, 0x00>>());
  static_assert(valid_structure<contents<content<match::always, terminated>>, stop<0xAA, 0x00>>());

  // A field that finds its own end may contain the stop, in the message or in the header.
  using marked = bytes<size::terminated<0xBB, 0xAA, 0x00>>;
  static_assert(valid_structure<contents<content<match::always, field<1, marked>, field<2, rest>>>, stop<0xAA, 0x00>>());
  static_assert(valid_structure<field<12, marked>, contents<content<match::always, field<1, rest>>>, stop<0xAA, 0x00>>());

  // A length that covers only the header does not limit the message.
  static_assert(valid_structure<length<1, 1, 1, u8>, command, contents<content<match::always, field<1, bytes<size::fixed<300>>>>>>());

  // Keys differ in value, although a conversion to a common type would make them equal.
  using wide = field<13, value<std::int64_t, size::fixed<8>, codec::bin::integer_le<std::int64_t>>>;
  static_assert(valid_structure<wide, contents<content<match::equals<13, -1>>, content<match::equals<13, 4294967295u>>, content<match::equals<13, true>>, content<match::equals<13, 'A'>>>>());
}

namespace delimited_split
{
  using fields = tuple<size::terminated<'\n'>, split::delimited<','>, field<1, rest>, field<2, rest>, field<3, rest>>;
  using items = list<rest, 0, 8, size::to_region_end, split::delimited<','>>;
  using wide = tuple<size::dynamic<1, u8>, split::delimited<'\r', '\n'>, field<1, rest>, field<2, prefixed>>;
  // Omitted positions consume separators only, not their declared child sizes.
  using omitted = tuple<size::fixed<1>, split::delimited<','>, field<1, bytes<size::fixed<8>>>, field<2, bytes<size::fixed<8>>>>;
  using omitted_list = list<bytes<size::fixed<8>>, 2, 4, size::fixed<1>, split::delimited<','>>;
  using empty = list<rest, 0, 4, size::fixed<1>, split::delimited<','>>;
  // Three bytes lie between the smallest and largest content, although only 1, 5, and 9 can occur.
  using unreachable = tuple<size::fixed<3>, split::delimited<','>, field<1, bytes<size::fixed<4>>>, field<2, bytes<size::fixed<4>>>>;

  static_assert(valid_element<fields>());
  static_assert(valid_structure<length<1, 1, 1, u8>, field<1, items>>());
  static_assert(valid_element<wide>());
  static_assert(valid_element<omitted>());
  static_assert(valid_element<omitted_list>());
  static_assert(valid_element<empty>());
  static_assert(valid_element<unreachable>());
}

namespace enclosure
{
  using quote = size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'\\'>>;
  using binary = size::quote<size::sequence<0xAA, 0x55>, size::sequence<0xAA, 0x55>, size::sequence<0x7D, 0x7E>>;
  using bare = size::quote<size::sequence<'\''>, size::sequence<'\''>>;

  // A slot may leave the element its width with or without the markers, and each marker counts with its own width.
  using uneven = size::quote<size::sequence<'<', '<'>, size::sequence<'>'>>;
  template<std::size_t N, typename Policy>
  using number = tuple<size::fixed<N>, split::fixed<N>, field<1, value<std::uint8_t, Policy, u8>>>;
  static_assert(valid_element<number<1, size::quotable<quote>>>() && valid_element<number<3, size::quotable<quote>>>());
  static_assert(valid_element<number<4, size::quoted<uneven>>>() && valid_element<number<5, size::quoted<uneven, binary>>>());

  // Different quotes in one element, and different size policies in one container.
  static_assert(valid_element<tuple<size::terminated<'\n'>, split::delimited<','>, field<1, bytes<size::quotable<quote, binary, bare>>>, field<2, bytes<size::quoted<quote>>>, field<3, rest>>>());
  static_assert(valid_element<tuple<size::fixed<6>, split::implicit, field<1, bytes<size::quoted<quote>>>, field<2, bytes<size::quotable<quote>>>, field<3, byte>>>());

  // An enclosure hides the sequences around it from the content of a container and from the cases of an enumeration.
  using items = list<rest, 0, 4, size::quotable<quote>, split::delimited<','>>;
  using name = enumeration<int, size::quotable<quote>, case_str<1, "A">, case_str<2, "A,B">>;
  static_assert(valid_element<tuple<size::terminated<'\n'>, split::delimited<','>, field<1, items>, field<2, name>>>());
}

namespace known_widths
{
  template<std::size_t N>
  using raw = bytes<size::fixed<N>>;
  using number = value<std::uint32_t, size::fixed<2>, codec::bin::integer_le<std::uint32_t>>;

  // A codec may accept several widths, including one narrower than its type.
  static_assert(valid_element<tuple<size::fixed<4>, split::fixed<2>, field<1, number>, field<2, number>>>());
  // A nested container fills its parent's width exactly.
  static_assert(valid_element<tuple<size::fixed<4>, split::implicit, field<1, tuple<size::fixed<4>, split::implicit, field<1, raw<4>>>>>>());
  static_assert(valid_element<tuple<size::fixed<5>, split::implicit, field<1, tuple<size::terminated<'\n'>, split::implicit, field<1, raw<4>>>>>>());
  // One enum case of the slot's width is enough.
  static_assert(valid_element<tuple<size::fixed<3>, split::fixed<3>, field<1, enumeration<int, size::terminated<';'>, case_byte<0, 'A'>, case_byte<1, 'A', 'B'>>>>>());
  // The rest of a known content and a sole element state their width as well.
  static_assert(valid_element<tuple<size::fixed<6>, split::implicit, field<1, raw<1>>, field<2, raw<4>>, field<3, raw<1>>>>());
  static_assert(valid_element<list<raw<4>, 0, 1, size::fixed<4>, split::implicit>>());
  // The largest delimited content: every position present.
  static_assert(valid_element<tuple<size::fixed<3>, split::delimited<','>, field<1, byte>, field<2, byte>>>());
  static_assert(valid_element<list<byte, 1, 2, size::fixed<3>, split::delimited<','>>>());
  // A terminator may fill the whole slot of an optional element.
  static_assert(valid_element<tuple<size::fixed<1>, split::fixed<1>, field<1, list<byte, 0, 1, size::terminated<'\n'>, split::implicit>>>>());
  // Prefixes and lengths at the limit of their codec.
  static_assert(valid_element<tuple<size::dynamic<1, u8>, split::implicit, field<1, raw<255>>>>());
  static_assert(valid_element<tuple<size::dynamic<2, codec::ascii::decimal<std::uint16_t>>, split::implicit, field<1, raw<99>>>>());
  static_assert(valid_structure<length<1, 1, 1, u8>, field<1, raw<255>>>());
}

namespace nested_separators
{
  using items = list<rest, 0, 4, size::to_region_end, split::delimited<','>>;
  using fixed_items = list<rest, 0, 4, size::fixed<4>, split::delimited<','>>;

  // Different separators nest freely.
  static_assert(valid_element<list<items, 0, 4, size::terminated<'\n'>, split::delimited<';'>>>());
  // A single position never needs its separator.
  static_assert(valid_element<list<list<rest, 0, 1, size::to_region_end, split::delimited<','>>, 0, 4, size::terminated<'\n'>, split::delimited<','>>>());
  static_assert(valid_element<list<rest, 0, 1, size::terminated<','>, split::delimited<','>>>());
  static_assert(valid_element<tuple<size::terminated<','>, split::delimited<','>, field<1, rest>>>());

  // The end of a container is only tested where its separator starts.
  static_assert(valid_element<tuple<size::terminated<'\n'>, split::delimited<'\r', '\n'>, field<1, rest>, field<2, rest>>>());
  static_assert(valid_element<tuple<size::terminated<'\r', '\n'>, split::delimited<'\r'>, field<1, rest>, field<2, rest>>>());
  // Behind one reserved byte, the marker may stand at the first two offsets, and here it stands at the third.
  static_assert(valid_structure<field<1, list<rest, 0, 4, size::to_region_end, split::delimited<'-', '\r', '\n'>>>, field<2, byte>, stop<'\n'>>());
  // A container with a known end is free of every sequence around it.
  static_assert(valid_element<tuple<size::terminated<'\n'>, split::delimited<','>, field<1, list<rest, 0, 4, size::dynamic<1, u8>, split::delimited<','>>>, field<2, rest>>>());
  static_assert(valid_element<list<fixed_items, 0, 4, size::terminated<','>, split::fixed<4>>>());
}

namespace nested_terminators
{
  using inner = bytes<size::terminated<0xAA, 0x00>>;

  // An element finds its own terminator, whatever the containers around it end with.
  static_assert(valid_element<tuple<size::terminated<0xBB>, split::implicit, field<1, inner>>>());
  static_assert(valid_element<tuple<size::terminated<0xAA, 0x00>, split::implicit, field<1, inner>>>());
  static_assert(valid_element<tuple<size::terminated<0xAA>, split::implicit, field<1, inner>>>());
  static_assert(valid_element<list<inner, 0, 4, size::terminated<0xAA, 0x00>, split::implicit>>());
  static_assert(valid_element<list<inner, 0, 4, size::dynamic<1, u8>, split::delimited<0xAA, 0x00>>>());
  static_assert(valid_structure<field<1, tuple<size::to_region_end, split::implicit, field<1, inner>>>, stop<0xAA, 0x00>>());
  static_assert(valid_structure<field<1, list<inner, 1, 1, size::to_region_end, split::implicit>>, delimiter<0xAA, 0x00>>());
  // Siblings may share a terminator.
  static_assert(valid_element<tuple<size::fixed<4>, split::implicit, field<1, inner>, field<2, inner>>>());
}

namespace element_counts
{
  static_assert(valid_element<list<byte, 0, 1, size::fixed<1>, split::implicit>>());
  static_assert(valid_element<list<byte, 1, 1, size::fixed<1>, split::implicit>>());
  static_assert(valid_element<list<byte, 0, 255, size::dynamic<1, u8>, split::implicit>>());
  // An implicit to_region_end element needs a bounded region and a capacity of one.
  static_assert(valid_element<list<rest, 1, 1, size::dynamic<1, u8>, split::implicit>>());
}

namespace enum_cases
{
  enum class mode : std::uint8_t { off, on };

  static_assert(valid_element<enumeration<mode, size::fixed<4>, case_byte<mode::off, 'O', 'F', 'F'>, case_byte<mode::on, 'O', 'N'>>>());
  static_assert(valid_element<enumeration<int, size::dynamic<1, u8>, case_byte<0>, case_byte<1, 'A'>, case_byte<2, 'A', 0>>>());
  static_assert(valid_element<enumeration<int, size::terminated<';'>, case_byte<0>, case_byte<1, 'A', 0>>>());
  static_assert(valid_structure<field<1, enumeration<int, size::to_region_end, case_byte<0, 'A'>>>, stop<'!'>>());
  // A case may contain the stop when it does not end there, or when a length already states the position of the stop.
  static_assert(valid_structure<field<1, enumeration<int, size::matched, case_str<1, "OK\r\n">>>, field<2, rest>, stop<'\r', '\n'>>());
  static_assert(valid_structure<length<1, 1, 1, u8>, field<1, enumeration<int, size::to_region_end, case_str<1, "OK\r\n">>>, stop<'\r', '\n'>>());
  // The same holds for the sequences of a container, except where a position starts.
  template<typename Policy>
  using status = enumeration<int, Policy, case_str<1, "OK\r\n">, case_str<2, "A,B">>;
  static_assert(valid_element<tuple<size::terminated<'\r', '\n'>, split::delimited<','>, field<1, status<size::matched>>, field<2, status<size::fixed<4>>>, field<3, status<size::terminated<';'>>>>>());
  static_assert(valid_element<list<status<size::matched>, 0, 4, size::terminated<'\r', '\n'>, split::implicit>>());
  static_assert(valid_element<list<status<size::fixed<4>>, 0, 4, size::terminated<'\r', '\n'>, split::fixed<4>>>());
  // An implicit tuple does not test for its end where a member starts, and a prefix or an enclosure stands before the case.
  using comma = enumeration<int, size::matched, case_str<1, ",A">>;
  static_assert(valid_element<tuple<size::terminated<','>, split::implicit, field<1, comma>, field<2, byte>>>());
  static_assert(valid_element<list<enumeration<int, size::dynamic<1, u8>, case_str<1, ",A">>, 0, 4, size::terminated<','>, split::implicit>>());
  static_assert(valid_element<list<enumeration<int, size::quoted<size::quote<size::sequence<'"'>, size::sequence<'"'>>>, case_str<1, ",A">>, 0, 4, size::terminated<'\n'>, split::delimited<','>>>());
  // Without an empty case, the member behind the enumeration never starts the position.
  using letter = field<1, enumeration<int, size::matched, case_str<1, "A">>>;
  using text = field<2, bytes<size::quoted<size::quote<size::sequence<'"'>, size::sequence<'"'>>>>>;
  static_assert(valid_element<list<tuple<size::to_region_end, split::implicit, letter, text>, 0, 4, size::terminated<'"'>, split::delimited<','>>>());
  static_assert(valid_element<tuple<size::terminated<'\n'>, split::delimited<','>, field<1, tuple<size::to_region_end, split::implicit, letter, field<2, enumeration<int, size::matched, case_str<1, ",B">>>>>, field<2, rest>>>());
  // A part of a sequence that ends the element is not a conflict.
  static_assert(valid_element<tuple<size::terminated<'\r', '\n'>, split::implicit, field<1, enumeration<int, size::to_region_end, case_str<1, "OK\r">, case_str<0, "">>>>>());
  // Padding to the fixed width keeps distinct representations distinct.
  static_assert(valid_element<enumeration<int, size::fixed<2>, case_byte<0, 'A'>, case_byte<1, 'A', 'B'>>>());
}

namespace composition
{
  using signal = tuple<size::fixed<3>, split::implicit, field<1, byte>, field<2, pair>>;
  using signals = list<signal, 0, 8, size::dynamic<1, u8>, split::implicit>;

  static_assert(valid_structure<start<'@'>, length<2, 2, 1, u8>, field<1, byte>, field<2, signals>, checksum<std::uint8_t, 1, 0, 3, u8, checksum8>, stop<'\r', '\n'>>());
}
