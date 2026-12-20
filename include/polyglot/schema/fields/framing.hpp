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
    requires (sizeof...(Bytes) > 0) && concepts::ByteSequence<Bytes...>
  struct Start : Size<size::Fixed<sizeof...(Bytes)>>
  {
    using Storage = std::array<std::uint8_t, sizeof...(Bytes)>;

    static constexpr Storage sequence{Bytes...};
  };
  // ===========

  // Stop field
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::ByteSequence<Bytes...>
  struct Stop : Size<size::Fixed<sizeof...(Bytes)>>
  {
    using Storage = std::array<std::uint8_t, sizeof...(Bytes)>;

    static constexpr Storage sequence{Bytes...};
  };
  // ===========

  // Delimetr field
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::ByteSequence<Bytes...>
  struct Delimiter : Size<size::Fixed<sizeof...(Bytes)>>
  {
    using Storage = std::array<std::uint8_t, sizeof...(Bytes)>;

    static constexpr Storage sequence{Bytes...};
  };
  // ==============

  // Length field
  template<std::size_t From, std::size_t To, std::size_t N, concepts::CodecLength Codec>
    requires (N > 0) && (Codec::accepts_size(N))
  struct Length : Size<size::Fixed<N>>
  {
    static constexpr std::size_t from = From;
    static constexpr std::size_t to = To;

    Codec                      codec{};
    std::optional<std::size_t> value;

    static_assert(From <= To, "Length: from must not follow to");
  };
  // ============

  // Checksum field
  namespace concepts
  {
    template<auto Calculate, typename Element>
    concept Calculates = requires(std::span<const std::uint8_t> bytes)
    {
      { Calculate(bytes) } -> std::same_as<Element>;
    };

    template<typename T>
    concept Comparable = requires(const T& first, const T& second)
    {
      { first != second } -> std::convertible_to<bool>;
    };
  }

  template<typename Element, std::size_t N, std::size_t From, std::size_t To, concepts::CodecValue<Element> Codec, auto Calculate>
    requires (N > 0) && (Codec::accepts_size(N)) && concepts::Calculates<Calculate, Element> && concepts::Comparable<Element>
  struct Checksum : Size<size::Fixed<N>>
  {
    using ElementT = Element;
    using Bytes = std::span<const std::uint8_t>;

    static constexpr std::size_t size      = N;
    static constexpr std::size_t from      = From;
    static constexpr std::size_t to        = To;
    static constexpr auto        calculate = Calculate;

    Codec                  codec{};
    std::optional<Element> value;

    static_assert(From <= To, "Checksum: from must not follow to");
  };
  // ==============
}
