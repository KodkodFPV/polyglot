#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/fields/framing.hpp>
#include <polyglot/schema/policy/match.hpp>
#include <polyglot/schema/policy/split.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/binary_float_le.hpp>

#include "checksum.hpp"

#include <cstdint>
#include <cstddef>
#include <span>

using namespace polyglot;

using u8 = codec::bin::integer_le<std::uint8_t>;
using u16 = codec::bin::integer_le<std::uint16_t>;
using f32 = codec::bin::float_le<float>;

using byte = bytes<size::fixed<1>>;

int wrong_checksum(std::span<const std::uint8_t>);

// Declarations rejected by a requires clause. Each group also holds a valid neighbor of its rejected ones.
namespace sequences
{
  template<auto... Sequence>
  concept valid_start = requires { typename start<Sequence...>; };

  template<auto... Sequence>
  concept valid_stop = requires { typename stop<Sequence...>; };

  template<auto... Sequence>
  concept valid_delimiter = requires { typename delimiter<Sequence...>; };

  template<auto... Sequence>
  concept valid_terminated = requires { typename size::terminated<Sequence...>; };

  template<auto... Sequence>
  concept valid_delimited = requires { typename split::delimited<Sequence...>; };

  static_assert(valid_start<0> && !valid_start<>);
  static_assert(valid_stop<0> && !valid_stop<>);
  static_assert(valid_delimiter<0> && !valid_delimiter<>);
  static_assert(valid_terminated<0> && !valid_terminated<>);
  static_assert(valid_delimited<0> && !valid_delimited<>);
}

namespace widths
{
  template<std::size_t Size>
  concept valid_fixed = requires { typename size::fixed<Size>; };

  template<std::size_t Size>
  concept valid_dynamic = requires { typename size::dynamic<Size, u8>; };

  template<std::size_t Size>
  concept valid_length = requires { typename length<0, 0, Size, u8>; };

  template<std::size_t Size>
  concept valid_value = requires { typename value<float, size::fixed<Size>, f32>; };

  static_assert(valid_fixed<1> && !valid_fixed<0>);
  static_assert(valid_dynamic<1> && !valid_dynamic<0> && !valid_dynamic<2>);
  static_assert(valid_length<1> && !valid_length<0> && !valid_length<2>);
  static_assert(valid_value<4> && !valid_value<3>);
}

namespace checksums
{
  template<std::size_t Size, typename Codec, auto Calculate>
  concept valid_checksum = requires { typename checksum<std::uint8_t, Size, 0, 0, Codec, Calculate>; };

  static_assert(valid_checksum<1, u8, checksum8>);
  static_assert(!valid_checksum<0, u8, checksum8> && !valid_checksum<2, u8, checksum8>);
  static_assert(!valid_checksum<1, u16, checksum8>);
  static_assert(!valid_checksum<1, u8, wrong_checksum>);
}

namespace elements
{
  template<typename Policy>
  concept valid_bytes = requires { typename bytes<Policy>; };

  template<typename T>
  concept valid_value = requires { typename value<T, size::fixed<1>, u8>; };

  template<typename... Cases>
  concept valid_enum = requires { typename enumeration<int, size::fixed<1>, Cases...>; };

  static_assert(valid_bytes<size::fixed<1>> && !valid_bytes<int>);
  static_assert(valid_value<std::uint8_t> && !valid_value<int>);
  static_assert(valid_enum<case_byte<0, 'A'>> && !valid_enum<> && !valid_enum<case_byte<0u, 'A'>>);

  // Only an enumeration has cases that can end a field.
  template<typename Policy>
  concept valid_enum_policy = requires { typename enumeration<int, Policy, case_byte<0, 'A'>>; };

  template<typename Policy>
  concept valid_value_policy = requires { typename value<std::uint8_t, Policy, u8>; };

  static_assert(valid_enum_policy<size::matched> && valid_enum_policy<size::to_region_end> && !valid_enum_policy<int>);
  static_assert(valid_bytes<size::to_region_end> && !valid_bytes<size::matched>);
  static_assert(valid_value_policy<size::to_region_end> && !valid_value_policy<size::matched>);
}

namespace containers
{
  template<typename Element>
  concept valid_field = requires { typename field<1, Element>; };

  template<typename... Fields>
  concept valid_tuple = requires { typename tuple<size::fixed<1>, split::implicit, Fields...>; };

  template<typename Element>
  concept valid_list = requires { typename list<Element, 1, 1, size::fixed<1>, split::implicit>; };

  static_assert(valid_field<byte> && !valid_field<stop<'!'>>);
  static_assert(valid_tuple<field<1, byte>> && !valid_tuple<byte> && !valid_tuple<field<1, byte>, stop<'!'>>);
  static_assert(valid_list<byte> && !valid_list<field<1, byte>>);

  template<typename Policy>
  concept valid_tuple_policy = requires { typename tuple<Policy, split::implicit, field<1, byte>>; };

  template<typename Policy>
  concept valid_list_policy = requires { typename list<byte, 1, 1, Policy, split::implicit>; };

  static_assert(valid_tuple_policy<size::to_region_end> && !valid_tuple_policy<size::matched>);
  static_assert(valid_list_policy<size::to_region_end> && !valid_list_policy<size::matched>);
}

namespace messages
{
  template<typename... Conditions>
  concept valid_all = requires { typename match::all<Conditions...>; };

  template<typename... Arguments>
  concept valid_content = requires { typename content<Arguments...>; };

  template<typename... Messages>
  concept valid_contents = requires { typename contents<Messages...>; };

  using first = match::equals<1, 1>;
  using second = match::equals<2, 7>;
  using message = content<match::always, field<1, byte>>;

  static_assert(valid_all<first> && valid_all<first, second> && !valid_all<>);
  static_assert(!valid_all<match::always> && !valid_all<match::all<first>>);

  // A message may have no fields, but it always states its match policy.
  static_assert(valid_content<match::always> && valid_content<first, field<1, byte>> && valid_content<match::all<first, second>, field<1, byte>>);
  static_assert(!valid_content<> && !valid_content<field<1, byte>>);
  static_assert(!valid_content<match::always, byte> && !valid_content<match::always, length<0, 0, 1, u8>>);

  static_assert(valid_contents<message> && !valid_contents<> && !valid_contents<field<1, byte>>);
  static_assert(!containers::valid_field<contents<message>> && !containers::valid_tuple<contents<message>> && !containers::valid_list<contents<message>>);

  // Neither message always wins over the other, so their order decides.
  static_assert(sizeof(contents<content<first>, content<second>>) > 0);
  static_assert(sizeof(contents<content<match::all<first, second>>, content<first>, content<match::always>>) > 0);

  template<auto Key>
  using large = content<match::equals<1, Key>, field<1, list<byte, 0, 64, size::fixed<8>, split::implicit>>>;

  static_assert(sizeof(contents<large<1>, large<2>>) < sizeof(large<1>) + sizeof(large<2>));
}
