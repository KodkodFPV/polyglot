#pragma once

#include <cstdint>
#include <cstddef>
#include <limits>
#include <utility>
#include <algorithm>
#include <ranges>
#include <span>
#include <optional>
#include <expected>
#include <tuple>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>

#include <polyglot/schema/traits/size_policy.hpp>

#include "region.hpp"


namespace polyglot::detail
{
  // The value bytes of one element together with the wire extent that carried them.
  struct Content
  {
    using ByteView = std::span<const std::uint8_t>;

    ByteView    bytes{};
    std::size_t consumed = 0;
  };

  using ContentResult = std::expected<Content, err::ID>;

  // Size policies
  template<std::size_t N>
  ContentResult content(Region region, const size::Fixed<N>&)
  {
    auto bytes = region.take(N);
    if (!bytes)
      return std::unexpected(bytes.error());

    return Content{*bytes, N};
  }

  template<std::size_t N, typename Codec>
  ContentResult content(Region region, const size::Dynamic<N, Codec>& policy)
  {
    auto prefix = region.take(N);
    if (!prefix)
      return std::unexpected(prefix.error());

    auto decoded = policy.codec.decode(*prefix);
    if (!decoded || !std::in_range<std::size_t>(*decoded))
      return std::unexpected(err::ID::FieldInvalidLength);

    const auto value_size = static_cast<std::size_t>(*decoded);
    if (value_size > std::numeric_limits<std::size_t>::max() - N)
      return std::unexpected(err::ID::FieldInvalidLength);

    auto bytes = region.take(N + value_size);
    if (!bytes)
      return std::unexpected(bytes.error());

    return Content{bytes->subspan(N), N + value_size};
  }

  template<auto... Bytes>
  ContentResult content(Region region, const size::Terminated<Bytes...>& policy)
  {
    constexpr std::size_t terminator = size::Terminated<Bytes...>::terminator_size;

    if (terminator > region.end)
      return std::unexpected(region.overflow);

    const auto found = std::ranges::search(region.available, policy.terminator_sequence);
    if (found.empty())
      return std::unexpected(region.available.size() < region.end ? err::ID::FrameNotReady : err::ID::FieldInvalidTerminator);

    const auto value_size = static_cast<std::size_t>(found.begin() - region.available.begin());

    return Content{region.available.first(value_size), value_size + terminator};
  }

  inline ContentResult content(Region region, const size::ToRegionEnd&)
  {
    auto bytes = region.take(region.end);
    if (!bytes)
      return std::unexpected(bytes.error());

    return Content{*bytes, region.end};
  }
  // =============

  // Elements
  template<typename Policy>
  std::optional<err::ID> parse_content(std::span<const std::uint8_t> bytes, Bytes<Policy>& element)
  {
    element.value = bytes;

    return std::nullopt;
  }

  template<typename T, typename Policy, typename Codec>
  std::optional<err::ID> parse_content(std::span<const std::uint8_t> bytes, Value<T, Policy, Codec>& element)
  {
    auto decoded = element.codec.decode(bytes);
    if (!decoded)
      return decoded.error();

    element.value = std::move(*decoded);

    return std::nullopt;
  }

  template<typename T, typename Policy, typename... Cases>
  std::optional<err::ID> parse_content(std::span<const std::uint8_t> bytes, Enum<T, Policy, Cases...>& element)
  {
    for (const auto& entry : element.entries)
    {
      if constexpr (traits::is_size_policy_fixed<Policy>)
      {
        // A fixed representation is the case sequence padded with zero bytes through its width.
        if (!std::ranges::equal(bytes.first(entry.sequence.size()), entry.sequence))
          continue;
        if (!std::ranges::all_of(bytes.subspan(entry.sequence.size()), [](std::uint8_t byte) { return byte == 0; }))
          continue;
      }
      else if (!std::ranges::equal(bytes, entry.sequence))
        continue;

      element.value = entry.value;

      return std::nullopt;
    }

    return err::ID::FieldInvalidEnum;
  }
  // ========

  // Clearing an omitted or unreached position must not leave an earlier result visible.
  template<typename Element>
  constexpr void clear(Element& element)
  {
    if constexpr (requires { element.value; })
      element.value.reset();
    else if constexpr (requires { element.count; })
    {
      element.count = 0;

      for (auto& child : element.elements)
        clear(child);
    }
    else if constexpr (requires { element.elements; })
      std::apply([](auto&... fields) { (clear(fields), ...); }, element.elements);
  }
}
