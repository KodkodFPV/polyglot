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
  std::optional<err::ID> parse_content(std::span<const std::uint8_t> bytes, Start<Bytes...>& field)
  {
    return std::ranges::equal(bytes, field.sequence) ? std::nullopt : std::optional{err::ID::FieldInvalidStart};
  }

  template<auto... Bytes>
  std::optional<err::ID> parse_content(std::span<const std::uint8_t> bytes, Stop<Bytes...>& field)
  {
    return std::ranges::equal(bytes, field.sequence) ? std::nullopt : std::optional{err::ID::FieldInvalidStop};
  }

  template<auto... Bytes>
  std::optional<err::ID> parse_content(std::span<const std::uint8_t> bytes, Delimiter<Bytes...>& field)
  {
    return std::ranges::equal(bytes, field.sequence) ? std::nullopt : std::optional{err::ID::FieldInvalidDelimiter};
  }

  template<std::size_t From, std::size_t To, std::size_t N, typename Codec>
  std::optional<err::ID> parse_content(std::span<const std::uint8_t> bytes, Length<From, To, N, Codec>& field)
  {
    auto decoded = field.codec.decode(bytes);
    if (!decoded || !std::in_range<std::size_t>(*decoded))
      return err::ID::FieldInvalidLength;

    field.value = static_cast<std::size_t>(*decoded);

    return std::nullopt;
  }

  template<typename Element, std::size_t Size, std::size_t From, std::size_t To, typename Codec, auto Calculate>
  std::optional<err::ID> parse_content(std::span<const std::uint8_t> bytes, Checksum<Element, Size, From, To, Codec, Calculate>& field)
  {
    auto decoded = field.codec.decode(bytes);
    if (!decoded)
      return err::ID::ChecksumInvalid;

    field.value = *decoded;

    return std::nullopt;
  }
}
