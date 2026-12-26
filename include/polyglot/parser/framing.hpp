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

#include "storage.hpp"


namespace polyglot::detail
{
  template<auto... Bytes>
  std::optional<err::id> decode(std::span<const std::uint8_t> bytes, storage<start<Bytes...>>&)
  {
    return std::ranges::equal(bytes, start<Bytes...>::sequence) ? std::nullopt : std::optional{err::id::field_invalid_start};
  }

  template<auto... Bytes>
  std::optional<err::id> decode(std::span<const std::uint8_t> bytes, storage<stop<Bytes...>>&)
  {
    return std::ranges::equal(bytes, stop<Bytes...>::sequence) ? std::nullopt : std::optional{err::id::field_invalid_stop};
  }

  template<auto... Bytes>
  std::optional<err::id> decode(std::span<const std::uint8_t> bytes, storage<delimiter<Bytes...>>&)
  {
    return std::ranges::equal(bytes, delimiter<Bytes...>::sequence) ? std::nullopt : std::optional{err::id::field_invalid_delimiter};
  }

  template<std::size_t From, std::size_t To, std::size_t N, typename Codec>
  std::optional<err::id> decode(std::span<const std::uint8_t> bytes, storage<length<From, To, N, Codec>>& result)
  {
    auto decoded = Codec{}.decode(bytes);
    if (!decoded || !std::in_range<std::size_t>(*decoded))
      return err::id::field_invalid_length;

    result.value = static_cast<std::size_t>(*decoded);

    return std::nullopt;
  }

  template<typename Value, std::size_t Size, std::size_t From, std::size_t To, typename Codec, auto Calculate>
  std::optional<err::id> decode(std::span<const std::uint8_t> bytes, storage<checksum<Value, Size, From, To, Codec, Calculate>>& result)
  {
    auto decoded = Codec{}.decode(bytes);
    if (!decoded)
      return err::id::checksum_invalid;

    result.value = *decoded;

    return std::nullopt;
  }
}
