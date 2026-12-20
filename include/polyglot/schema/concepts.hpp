#pragma once

#include <cstdint>
#include <array>
#include <concepts>
#include <span>
#include <optional>
#include <expected>

#include <polyglot/error.hpp>


namespace polyglot::concepts
{
  template<typename Codec, typename Element>
  concept CodecValue = std::same_as<typename Codec::ValueT, Element> && requires(const Codec& codec, Element value, std::span<const std::uint8_t> input, std::span<std::uint8_t> output)
  {
    { codec.decode(input) } -> std::same_as<std::expected<Element, err::ID>>;
    { codec.encode(value, output) } -> std::same_as<std::optional<err::ID>>;
  };

  template<typename Codec>
  concept CodecLength = CodecValue<Codec, typename Codec::ValueT> && std::unsigned_integral<typename Codec::ValueT> && (!std::same_as<typename Codec::ValueT, bool>);

  template<auto... Bytes>
  concept ByteSequence = requires
  {
    std::array<std::uint8_t, sizeof...(Bytes)>{Bytes...};
  };
}
