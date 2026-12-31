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
#include <polyglot/schema/error.hpp>

#include <polyglot/schema/policy/size.hpp>

#include <polyglot/schema/concepts.hpp>

#include "elements.hpp"


namespace polyglot
{
  //! @addtogroup framing
  //! @{

  // Start field
  /**
   * Marks the start of a frame. It must be the first member.
   *
   * @tparam Bytes  The marker, at least one byte.
   */
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
  struct start : size_policy<size::fixed<sizeof...(Bytes)>>
  {
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};

    //! Checks that the bytes are the marker.
    static constexpr std::expected<void, field_error> decode(std::span<const std::uint8_t> input)
    {
      if (!std::ranges::equal(input, sequence))
        return std::unexpected(err::field::invalid_start);

      return {};
    }

    //! Writes the marker, and returns its size.
    static constexpr std::expected<std::size_t, field_error> encode(std::span<std::uint8_t> output)
    {
      return detail::copy_bytes(sequence, output);
    }
  };
  // ===========

  // Stop field
  /**
   * Marks the end of a frame. Only a delimiter may follow it.
   *
   * @tparam Bytes  The marker, at least one byte.
   */
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
  struct stop : size_policy<size::fixed<sizeof...(Bytes)>>
  {
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};

    //! Checks that the bytes are the marker.
    static constexpr std::expected<void, field_error> decode(std::span<const std::uint8_t> input)
    {
      if (!std::ranges::equal(input, sequence))
        return std::unexpected(err::field::invalid_stop);

      return {};
    }

    //! Writes the marker, and returns its size.
    static constexpr std::expected<std::size_t, field_error> encode(std::span<std::uint8_t> output)
    {
      return detail::copy_bytes(sequence, output);
    }
  };
  // ===========

  // Delimiter field
  /**
   * Separates a frame from the next one. It must be the last member.
   *
   * @tparam Bytes  The marker, at least one byte.
   */
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
  struct delimiter : size_policy<size::fixed<sizeof...(Bytes)>>
  {
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};

    //! Checks that the bytes are the delimiter.
    static constexpr std::expected<void, field_error> decode(std::span<const std::uint8_t> input)
    {
      if (!std::ranges::equal(input, sequence))
        return std::unexpected(err::field::invalid_delimiter);

      return {};
    }

    //! Writes the delimiter, and returns its size.
    static constexpr std::expected<std::size_t, field_error> encode(std::span<std::uint8_t> output)
    {
      return detail::copy_bytes(sequence, output);
    }
  };
  // ==============

  // Length field
  /**
   * Holds the number of bytes in a range of the frame. The encoder calculates it.
   *
   * `length<2, 2, 1, u8>` states the size of the member at position 2 in one byte.
   *
   * @tparam From   The position of the first member in the range, counted from zero.
   * @tparam To     The position of the last member in the range.
   * @tparam N      The number of bytes of the length itself.
   * @tparam Codec  Converts the number. Its type is unsigned.
   */
  template<std::size_t From, std::size_t To, std::size_t N, concepts::codec_length Codec>
    requires (N > 0) && (Codec::accepts_size(N))
  struct length : size_policy<size::fixed<N>>
  {
    using codec_type = Codec;

    static constexpr std::size_t from = From;
    static constexpr std::size_t to = To;

    static_assert(From <= To, "length: from must not follow to");

    //! Returns the number that the bytes state.
    static constexpr std::expected<std::size_t, error> decode(std::span<const std::uint8_t> input)
    {
      const auto decoded = Codec{}.decode(input);
      if (!decoded)
        return std::unexpected(decoded.error());

      if (!std::in_range<std::size_t>(*decoded))
        return std::unexpected(err::field::invalid_length);

      return static_cast<std::size_t>(*decoded);
    }

    //! Writes the number, and returns N.
    static constexpr std::expected<std::size_t, error> encode(std::size_t value, std::span<std::uint8_t> output)
    {
      return size::detail::encode_size<N, Codec>(value, output);
    }
  };
  // ============

  // Checksum field
  namespace concepts
  {
    //! Does the function calculate a value of this type from bytes?
    template<auto Calculate, typename Value>
    concept calculates = requires(std::span<const std::uint8_t> bytes)
    {
      { Calculate(bytes) } -> std::same_as<Value>;
    };

    //! Can two values be compared?
    template<typename T>
    concept comparable = requires(const T& first, const T& second)
    {
      { first != second } -> std::convertible_to<bool>;
    };
  }

  /**
   * Holds a checksum of a range of the frame. The decoder compares it, and the encoder calculates it.
   *
   * `checksum<std::uint8_t, 1, 0, 2, u8, sum>` holds the result of `sum` for the first three members.
   *
   * @tparam Value      The type of the checksum.
   * @tparam N          The number of bytes of the checksum.
   * @tparam From       The position of the first member in the range, counted from zero.
   * @tparam To         The position of the last member in the range. The checksum itself must not be in it.
   * @tparam Codec      Converts the checksum.
   * @tparam Calculate  A function that takes `std::span<const std::uint8_t>` and returns the checksum.
   */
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

    //! Returns the checksum that the bytes state.
    static constexpr std::expected<Value, error> decode(std::span<const std::uint8_t> input)
    {
      return Codec{}.decode(input);
    }

    //! Writes the checksum, and returns N.
    static constexpr std::expected<std::size_t, error> encode(Value value, std::span<std::uint8_t> output)
    {
      return size::detail::write_fixed<N>(output, [&](std::span<std::uint8_t> field) -> std::expected<std::size_t, error> { return Codec{}.encode(value, field); });
    }
  };
  // ==============

  //! @}
}
