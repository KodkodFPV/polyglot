#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <concepts>
#include <array>
#include <span>

#include <polyglot/schema/policy/size.hpp>

#include <polyglot/schema/concepts.hpp>


namespace polyglot
{
  // Start field
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
  struct start : size_policy<size::fixed<sizeof...(Bytes)>>
  {
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};
  };
  // ===========

  // Stop field
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
  struct stop : size_policy<size::fixed<sizeof...(Bytes)>>
  {
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};
  };
  // ===========

  // Delimiter field
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
  struct delimiter : size_policy<size::fixed<sizeof...(Bytes)>>
  {
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};
  };
  // ==============

  // Length field
  template<std::size_t From, std::size_t To, std::size_t N, concepts::codec_length Codec>
    requires (N > 0) && (Codec::accepts_size(N))
  struct length : size_policy<size::fixed<N>>
  {
    using codec_type = Codec;

    static constexpr std::size_t from = From;
    static constexpr std::size_t to = To;

    static_assert(From <= To, "length: from must not follow to");
  };
  // ============

  // Checksum field
  namespace concepts
  {
    template<auto Calculate, typename Value>
    concept calculates = requires(std::span<const std::uint8_t> bytes)
    {
      { Calculate(bytes) } -> std::same_as<Value>;
    };

    template<typename T>
    concept comparable = requires(const T& first, const T& second)
    {
      { first != second } -> std::convertible_to<bool>;
    };
  }

  template<typename Value, std::size_t N, std::size_t From, std::size_t To, concepts::codec_value<Value> Codec, auto Calculate>
    requires (N > 0) && (Codec::accepts_size(N)) && concepts::calculates<Calculate, Value> && concepts::comparable<Value>
  struct checksum : size_policy<size::fixed<N>>
  {
    using codec_type = Codec;

    static constexpr std::size_t size      = N;
    static constexpr std::size_t from      = From;
    static constexpr std::size_t to        = To;
    static constexpr auto        calculate = Calculate;

    static_assert(From <= To, "checksum: from must not follow to");
  };
  // ==============
}
