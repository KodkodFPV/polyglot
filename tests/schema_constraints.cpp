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

  // Only an Enum has cases that can end a field.
  template<typename Policy>
  concept ValidEnumPolicy = requires { typename Enum<int, Policy, CaseByte<0, 'A'>>; };

  template<typename Policy>
  concept ValidValuePolicy = requires { typename Value<std::uint8_t, Policy, U8>; };

  static_assert(ValidEnumPolicy<size::Matched> && ValidEnumPolicy<size::ToRegionEnd> && !ValidEnumPolicy<int>);
  static_assert(ValidBytes<size::ToRegionEnd> && !ValidBytes<size::Matched>);
  static_assert(ValidValuePolicy<size::ToRegionEnd> && !ValidValuePolicy<size::Matched>);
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

  template<typename Policy>
  concept ValidTuplePolicy = requires { typename Tuple<Policy, split::Implicit, Field<1, Byte>>; };

  template<typename Policy>
  concept ValidListPolicy = requires { typename List<Byte, 1, 1, Policy, split::Implicit>; };

  static_assert(ValidTuplePolicy<size::ToRegionEnd> && !ValidTuplePolicy<size::Matched>);
  static_assert(ValidListPolicy<size::ToRegionEnd> && !ValidListPolicy<size::Matched>);
}

namespace contents
{
  template<typename... Conditions>
  concept ValidAll = requires { typename match::All<Conditions...>; };

  template<typename... Arguments>
  concept ValidContent = requires { typename Content<Arguments...>; };

  template<typename... Messages>
  concept ValidContents = requires { typename Contents<Messages...>; };

  using First = match::Equals<1, 1>;
  using Second = match::Equals<2, 7>;
  using Message = Content<match::Always, Field<1, Byte>>;

  static_assert(ValidAll<First> && ValidAll<First, Second> && !ValidAll<>);
  static_assert(!ValidAll<match::Always> && !ValidAll<match::All<First>>);

  // A message may have no fields, but it always states its match policy.
  static_assert(ValidContent<match::Always> && ValidContent<First, Field<1, Byte>> && ValidContent<match::All<First, Second>, Field<1, Byte>>);
  static_assert(!ValidContent<> && !ValidContent<Field<1, Byte>>);
  static_assert(!ValidContent<match::Always, Byte> && !ValidContent<match::Always, Length<0, 0, 1, U8>>);

  static_assert(ValidContents<Message> && !ValidContents<> && !ValidContents<Field<1, Byte>>);
  static_assert(!containers::ValidField<Contents<Message>> && !containers::ValidTuple<Contents<Message>> && !containers::ValidList<Contents<Message>>);

  // Neither message always wins over the other, so their order decides.
  static_assert(sizeof(Contents<Content<First>, Content<Second>>) > 0);
  static_assert(sizeof(Contents<Content<match::All<First, Second>>, Content<First>, Content<match::Always>>) > 0);

  template<auto Key>
  using Large = Content<match::Equals<1, Key>, Field<1, List<Byte, 0, 64, size::Fixed<8>, split::Implicit>>>;

  static_assert(sizeof(Contents<Large<1>, Large<2>>) < sizeof(Large<1>) + sizeof(Large<2>));
}
