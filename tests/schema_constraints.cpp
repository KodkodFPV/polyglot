#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/framing.hpp>
#include <polyglot/schema/policy/split.hpp>
#include <polyglot/codec/binary_integer_le.hpp>
#include <polyglot/codec/binary_float_le.hpp>

#include "checksum.hpp"

#include <cstdint>
#include <cstddef>
#include <span>

using namespace polyglot;

using U8 = codec::bin::IntegerLE<std::uint8_t>;
using U16 = codec::bin::IntegerLE<std::uint16_t>;
using F32 = codec::bin::FloatLE<float>;

using Byte = Bytes<size::Fixed<1>>;

int wrong_checksum(std::span<const std::uint8_t>);

// Declarations rejected by a requires clause. Each group also holds a valid neighbor of its rejected ones.
namespace sequences
{
  template<auto... Sequence>
  concept ValidStart = requires { typename Start<Sequence...>; };

  template<auto... Sequence>
  concept ValidStop = requires { typename Stop<Sequence...>; };

  template<auto... Sequence>
  concept ValidDelimiter = requires { typename Delimiter<Sequence...>; };

  template<auto... Sequence>
  concept ValidTerminated = requires { typename size::Terminated<Sequence...>; };

  template<auto... Sequence>
  concept ValidDelimited = requires { typename split::Delimited<Sequence...>; };

  static_assert(ValidStart<0> && !ValidStart<>);
  static_assert(ValidStop<0> && !ValidStop<>);
  static_assert(ValidDelimiter<0> && !ValidDelimiter<>);
  static_assert(ValidTerminated<0> && !ValidTerminated<>);
  static_assert(ValidDelimited<0> && !ValidDelimited<>);
}

namespace widths
{
  template<std::size_t Size>
  concept ValidFixed = requires { typename size::Fixed<Size>; };

  template<std::size_t Size>
  concept ValidDynamic = requires { typename size::Dynamic<Size, U8>; };

  template<std::size_t Size>
  concept ValidLength = requires { typename Length<0, 0, Size, U8>; };

  template<std::size_t Size>
  concept ValidValue = requires { typename Value<float, size::Fixed<Size>, F32>; };

  static_assert(ValidFixed<1> && !ValidFixed<0>);
  static_assert(ValidDynamic<1> && !ValidDynamic<0> && !ValidDynamic<2>);
  static_assert(ValidLength<1> && !ValidLength<0> && !ValidLength<2>);
  static_assert(ValidValue<4> && !ValidValue<3>);
}

namespace checksums
{
  template<std::size_t Size, typename Codec, auto Calculate>
  concept ValidChecksum = requires { typename Checksum<std::uint8_t, Size, 0, 0, Codec, Calculate>; };

  static_assert(ValidChecksum<1, U8, checksum8>);
  static_assert(!ValidChecksum<0, U8, checksum8> && !ValidChecksum<2, U8, checksum8>);
  static_assert(!ValidChecksum<1, U16, checksum8>);
  static_assert(!ValidChecksum<1, U8, wrong_checksum>);
}

namespace elements
{
  template<typename Policy>
  concept ValidBytes = requires { typename Bytes<Policy>; };

  template<typename T>
  concept ValidValue = requires { typename Value<T, size::Fixed<1>, U8>; };

  template<typename... Cases>
  concept ValidEnum = requires { typename Enum<int, size::Fixed<1>, Cases...>; };

  static_assert(ValidBytes<size::Fixed<1>> && !ValidBytes<int>);
  static_assert(ValidValue<std::uint8_t> && !ValidValue<int>);
  static_assert(ValidEnum<CaseByte<0, 'A'>> && !ValidEnum<> && !ValidEnum<CaseByte<0u, 'A'>>);
}

namespace containers
{
  template<typename Element>
  concept ValidField = requires { typename Field<1, Element>; };

  template<typename... Fields>
  concept ValidTuple = requires { typename Tuple<size::Fixed<1>, split::Implicit, Fields...>; };

  template<typename Element>
  concept ValidList = requires { typename List<Element, 1, 1, size::Fixed<1>, split::Implicit>; };

  static_assert(ValidField<Byte> && !ValidField<Stop<'!'>>);
  static_assert(ValidTuple<Field<1, Byte>> && !ValidTuple<Byte> && !ValidTuple<Field<1, Byte>, Stop<'!'>>);
  static_assert(ValidList<Byte> && !ValidList<Field<1, Byte>>);
}
