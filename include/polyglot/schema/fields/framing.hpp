#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <concepts>
#include <array>
#include <span>
#include <optional>

#include <polyglot/schema/policy/size.hpp>

#include <polyglot/schema/concepts.hpp>


namespace polyglot
{
  // Start field
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
  struct start : size_policy<size::fixed<sizeof...(Bytes)>>
  {
    using storage_type = std::array<std::uint8_t, sizeof...(Bytes)>;

    static constexpr storage_type sequence{Bytes...};
  };
  // ===========

  // Stop field
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
  struct stop : size_policy<size::fixed<sizeof...(Bytes)>>
  {
    using storage_type = std::array<std::uint8_t, sizeof...(Bytes)>;

    static constexpr storage_type sequence{Bytes...};
  };
  // ===========

  // Delimiter field
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
  struct delimiter : size_policy<size::fixed<sizeof...(Bytes)>>
  {
    using storage_type = std::array<std::uint8_t, sizeof...(Bytes)>;

    static constexpr storage_type sequence{Bytes...};
  };
  // ==============

  // Length field
  template<std::size_t From, std::size_t To, std::size_t N, concepts::codec_length Codec>
    requires (N > 0) && (Codec::accepts_size(N))
  struct length : size_policy<size::fixed<N>>
  {
    static constexpr std::size_t from = From;
    static constexpr std::size_t to = To;

    Codec                      codec{};
    std::optional<std::size_t> value;

    static_assert(From <= To, "length: from must not follow to");
  };
  // ============

  // Checksum field
  namespace concepts
  {
    template<auto Calculate, typename Element>
    concept calculates = requires(std::span<const std::uint8_t> bytes)
    {
      { Calculate(bytes) } -> std::same_as<Element>;
    };

    template<typename T>
    concept comparable = requires(const T& first, const T& second)
    {
      { first != second } -> std::convertible_to<bool>;
    };
  }

  template<typename Element, std::size_t N, std::size_t From, std::size_t To, concepts::codec_value<Element> Codec, auto Calculate>
    requires (N > 0) && (Codec::accepts_size(N)) && concepts::calculates<Calculate, Element> && concepts::comparable<Element>
  struct checksum : size_policy<size::fixed<N>>
  {
    using element_type = Element;
    using bytes_type = std::span<const std::uint8_t>;

    static constexpr std::size_t size      = N;
    static constexpr std::size_t from      = From;
    static constexpr std::size_t to        = To;
    static constexpr auto        calculate = Calculate;

    Codec                  codec{};
    std::optional<Element> value;

    static_assert(From <= To, "checksum: from must not follow to");
  };
  // ==============
}
