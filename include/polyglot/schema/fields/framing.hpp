#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <concepts>
#include <algorithm>
#include <array>
#include <span>
#include <expected>

#include <polyglot/error.hpp>

#include <polyglot/schema/policy/size.hpp>

#include <polyglot/schema/concepts.hpp>

#include "elements.hpp"


namespace polyglot
{
  // Start field
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
  struct start : size_policy<size::fixed<sizeof...(Bytes)>>
  {
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};

    static constexpr std::expected<void, err::id> decode(std::span<const std::uint8_t> input)
    {
      if (!std::ranges::equal(input, sequence))
        return std::unexpected(err::id::field_invalid_start);

      return {};
    }

    static constexpr std::expected<std::size_t, err::id> encode(std::span<std::uint8_t> output)
    {
      return detail::copy_bytes(sequence, output);
    }
  };
  // ===========

  // Stop field
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
  struct stop : size_policy<size::fixed<sizeof...(Bytes)>>
  {
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};

    static constexpr std::expected<void, err::id> decode(std::span<const std::uint8_t> input)
    {
      if (!std::ranges::equal(input, sequence))
        return std::unexpected(err::id::field_invalid_stop);

      return {};
    }

    static constexpr std::expected<std::size_t, err::id> encode(std::span<std::uint8_t> output)
    {
      return detail::copy_bytes(sequence, output);
    }
  };
  // ===========

  // Delimiter field
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
  struct delimiter : size_policy<size::fixed<sizeof...(Bytes)>>
  {
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};

    static constexpr std::expected<void, err::id> decode(std::span<const std::uint8_t> input)
    {
      if (!std::ranges::equal(input, sequence))
        return std::unexpected(err::id::field_invalid_delimiter);

      return {};
    }

    static constexpr std::expected<std::size_t, err::id> encode(std::span<std::uint8_t> output)
    {
      return detail::copy_bytes(sequence, output);
    }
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

    static constexpr std::expected<std::size_t, err::id> decode(std::span<const std::uint8_t> input)
    {
      const auto decoded = Codec{}.decode(input);
      if (!decoded || !std::in_range<std::size_t>(*decoded))
        return std::unexpected(err::id::field_invalid_length);

      return static_cast<std::size_t>(*decoded);
    }

    static constexpr std::expected<std::size_t, err::id> encode(std::size_t value, std::span<std::uint8_t> output)
    {
      return size::detail::encode_size<N, Codec>(value, output);
    }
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

    static constexpr std::expected<Value, err::id> decode(std::span<const std::uint8_t> input)
    {
      return Codec{}.decode(input).transform_error([](err::id) { return err::id::checksum_invalid; });
    }

    static constexpr std::expected<std::size_t, err::id> encode(Value value, std::span<std::uint8_t> output)
    {
      return size::detail::write_fixed<N>(output, [&](std::span<std::uint8_t> field) { return Codec{}.encode(value, field).transform_error([](err::id) { return err::id::checksum_invalid; }); });
    }
  };
  // ==============
}
