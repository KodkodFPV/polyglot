#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <concepts>
#include <array>
#include <span>
#include <expected>

#include <polyglot/error.hpp>


namespace polyglot::concepts
{
  // A codec has no state: its settings are template parameters.
  template<typename Codec, typename Element>
  concept codec_value = std::is_empty_v<Codec> && std::default_initializable<Codec> && std::same_as<typename Codec::value_type, Element> && requires(const Codec& codec, Element value, std::span<const std::uint8_t> input, std::span<std::uint8_t> output)
  {
    { codec.decode(input) } -> std::same_as<std::expected<Element, err::id>>;
    { codec.encode(value, output) } -> std::same_as<std::expected<std::size_t, err::id>>;
  };

  template<typename Codec>
  concept codec_length = codec_value<Codec, typename Codec::value_type> && std::unsigned_integral<typename Codec::value_type> && (!std::same_as<typename Codec::value_type, bool>);

  template<auto... Bytes>
  concept byte_sequence = requires
  {
    std::array<std::uint8_t, sizeof...(Bytes)>{Bytes...};
  };
}
