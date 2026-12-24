#pragma once

#include <cstdint>
#include <cstddef>
#include <utility>
#include <algorithm>
#include <ranges>
#include <span>
#include <optional>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/framing.hpp>


namespace polyglot::detail
{
  template<auto... Bytes>
  std::optional<err::id> parse_content(std::span<const std::uint8_t> bytes, start<Bytes...>& field)
  {
    return std::ranges::equal(bytes, field.sequence) ? std::nullopt : std::optional{err::id::field_invalid_start};
  }

  template<auto... Bytes>
  std::optional<err::id> parse_content(std::span<const std::uint8_t> bytes, stop<Bytes...>& field)
  {
    return std::ranges::equal(bytes, field.sequence) ? std::nullopt : std::optional{err::id::field_invalid_stop};
  }

  template<auto... Bytes>
  std::optional<err::id> parse_content(std::span<const std::uint8_t> bytes, delimiter<Bytes...>& field)
  {
    return std::ranges::equal(bytes, field.sequence) ? std::nullopt : std::optional{err::id::field_invalid_delimiter};
  }

  template<std::size_t From, std::size_t To, std::size_t N, typename Codec>
  std::optional<err::id> parse_content(std::span<const std::uint8_t> bytes, length<From, To, N, Codec>& field)
  {
    auto decoded = field.codec.decode(bytes);
    if (!decoded || !std::in_range<std::size_t>(*decoded))
      return err::id::field_invalid_length;

    field.value = static_cast<std::size_t>(*decoded);

    return std::nullopt;
  }

  template<typename Element, std::size_t Size, std::size_t From, std::size_t To, typename Codec, auto Calculate>
  std::optional<err::id> parse_content(std::span<const std::uint8_t> bytes, checksum<Element, Size, From, To, Codec, Calculate>& field)
  {
    auto decoded = field.codec.decode(bytes);
    if (!decoded)
      return err::id::checksum_invalid;

    field.value = *decoded;

    return std::nullopt;
  }
}
