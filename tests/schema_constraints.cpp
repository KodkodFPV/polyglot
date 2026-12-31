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
#include <expected>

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

namespace codecs
{
  struct stateless
  {
    using value_type = std::uint8_t;

    static constexpr bool accepts_size(std::size_t size) { return size == 1; }

    std::expected<std::uint8_t, codec_error> decode(std::span<const std::uint8_t>) const;
    std::expected<std::size_t, codec_error> encode(std::uint8_t, std::span<std::uint8_t>) const;
  };

  struct stateful : stateless
  {
    std::uint8_t offset = 0;
  };

  struct constructed : stateless
  {
    explicit constructed(std::uint8_t);
  };

  enum class application_error : std::uint8_t { rejected = 1 };

  // Its two calls may have different error types.
  template<typename DecodeError, typename EncodeError>
  struct fails_with : stateless
  {
    std::expected<std::uint8_t, DecodeError> decode(std::span<const std::uint8_t>) const;
    std::expected<std::size_t, EncodeError> encode(std::uint8_t, std::span<std::uint8_t>) const;
  };

  template<typename Codec>
  concept valid_value = requires { typename value<std::uint8_t, size::fixed<1>, Codec>; };

  template<typename Codec>
  concept valid_length = requires { typename length<0, 0, 1, Codec>; };

  template<typename Codec>
  concept valid_checksum = requires { typename checksum<std::uint8_t, 1, 0, 0, Codec, checksum8>; };

  template<typename Codec>
  concept valid_prefix = requires { typename size::dynamic<1, Codec>; };

  static_assert(valid_value<stateless> && !valid_value<stateful> && !valid_value<constructed>);
  static_assert(valid_length<stateless> && !valid_length<stateful> && !valid_length<constructed>);
  static_assert(valid_checksum<stateless> && !valid_checksum<stateful> && !valid_checksum<constructed>);
  static_assert(valid_prefix<stateless> && !valid_prefix<stateful> && !valid_prefix<constructed>);

  template<typename DecodeError, typename EncodeError>
  concept valid_everywhere = valid_value<fails_with<DecodeError, EncodeError>> && valid_length<fails_with<DecodeError, EncodeError>> && valid_checksum<fails_with<DecodeError, EncodeError>> && valid_prefix<fails_with<DecodeError, EncodeError>>;

  template<typename DecodeError, typename EncodeError>
  concept valid_anywhere = valid_value<fails_with<DecodeError, EncodeError>> || valid_length<fails_with<DecodeError, EncodeError>> || valid_checksum<fails_with<DecodeError, EncodeError>> || valid_prefix<fails_with<DecodeError, EncodeError>>;

  using own_error = elib::error<application_error>;
  static_assert(valid_everywhere<own_error, own_error> && valid_everywhere<polyglot::error, polyglot::error> && valid_everywhere<codec_error, own_error>);
  static_assert(!valid_anywhere<err::codec, codec_error> && !valid_anywhere<codec_error, err::codec>);
  static_assert(!valid_anywhere<application_error, codec_error> && !valid_anywhere<codec_error, application_error>);
  static_assert(!valid_anywhere<int, codec_error> && !valid_anywhere<codec_error, int>);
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

  static_assert(valid_enum_policy<size::matched> && valid_enum_policy<size::implicit> && !valid_enum_policy<int>);
  static_assert(valid_bytes<size::implicit> && !valid_bytes<size::matched>);
  static_assert(valid_value_policy<size::implicit> && !valid_value_policy<size::matched>);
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

  static_assert(valid_tuple_policy<size::implicit> && !valid_tuple_policy<size::matched>);
  static_assert(valid_list_policy<size::implicit> && !valid_list_policy<size::matched>);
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
}
