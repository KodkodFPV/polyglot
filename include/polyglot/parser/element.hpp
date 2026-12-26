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
#include "quote.hpp"


namespace polyglot::detail
{
  // The value bytes of one element together with the wire extent that carried them.
  struct extent
  {
    using byte_view = std::span<const std::uint8_t>;

    byte_view                 bytes{};
    std::size_t               consumed = 0;
    const size::active_quote* quote    = nullptr; // The quote of the enclosure around the bytes, or null.
  };

  using extent_result = std::expected<extent, err::id>;

  // Size policies
  template<std::size_t N>
  extent_result find_extent(region region, const size_policy<size::fixed<N>>&)
  {
    auto bytes = region.take(N);
    if (!bytes)
      return std::unexpected(bytes.error());

    return extent{*bytes, N};
  }

  template<std::size_t N, typename Codec>
  extent_result find_extent(region region, const size_policy<size::dynamic<N, Codec>>& element)
  {
    auto prefix = region.take(N);
    if (!prefix)
      return std::unexpected(prefix.error());

    auto decoded = element.policy_size.codec.decode(*prefix);
    if (!decoded || !std::in_range<std::size_t>(*decoded))
      return std::unexpected(err::id::field_invalid_length);

    const auto value_size = static_cast<std::size_t>(*decoded);
    if (value_size > std::numeric_limits<std::size_t>::max() - N)
      return std::unexpected(err::id::field_invalid_length);

    auto bytes = region.take(N + value_size);
    if (!bytes)
      return std::unexpected(bytes.error());

    return extent{bytes->subspan(N), N + value_size};
  }

  template<auto... Bytes>
  extent_result find_extent(region region, const size_policy<size::terminated<Bytes...>>& element)
  {
    constexpr std::size_t terminator = size::terminated<Bytes...>::terminator_size;

    if (terminator > region.end)
      return std::unexpected(region.overflow);

    const auto available = region.available();
    const auto found = std::ranges::search(available, element.policy_size.terminator_sequence);
    if (found.empty())
      return std::unexpected(available.size() < region.end ? err::id::frame_not_ready : err::id::field_invalid_terminator);

    const auto value_size = static_cast<std::size_t>(found.begin() - available.begin());

    return extent{available.first(value_size), value_size + terminator};
  }

  inline extent_result find_extent(region region, const size_policy<size::to_region_end>&)
  {
    const auto end = find_end(region);
    if (!end)
      return std::unexpected(end.error());

    const auto bytes = region.take(*end);
    if (!bytes)
      return std::unexpected(bytes.error());

    return extent{*bytes, *end};
  }

  // The enclosure that the quote opens at the start of the region.
  inline extent_result enclosed_extent(region region, const size::active_quote& quote)
  {
    auto size = find_enclosure(region, quote);
    if (!size)
      return std::unexpected(size.error());

    return extent{region.available().first(*size - quote.close.size()).subspan(quote.open.size()), *size, &quote};
  }

  template<typename... Quotes>
  extent_result find_extent(region region, const size_policy<size::quoted<Quotes...>>&)
  {
    const auto quote = find_quote(region, size::quoted<Quotes...>::quotes);
    if (!quote)
      return std::unexpected(quote.error());

    if (!*quote)
      return std::unexpected(err::id::field_invalid_quote);

    return enclosed_extent(region, **quote);
  }

  template<typename... Quotes>
  extent_result find_extent(region region, const size_policy<size::quotable<Quotes...>>&)
  {
    const auto quote = find_quote(region, size::quotable<Quotes...>::quotes);
    if (!quote)
      return std::unexpected(quote.error());

    if (!*quote)
      return find_extent(region, size_policy<size::to_region_end>{});

    return enclosed_extent(region, **quote);
  }

  template<typename T, typename... Cases>
  extent_result find_extent(region region, const enumeration<T, size::matched, Cases...>& element)
  {
    const auto available = region.available();

    std::optional<std::size_t> longest;

    for (const auto& entry : element.entries)
    {
      const auto size = entry.sequence.size();
      const auto arrived = std::min(size, available.size());

      if (size > region.end || !std::ranges::equal(available.first(arrived), entry.sequence.first(arrived)))
        continue;

      // The case agrees with every received byte and needs more of them, so it is longer than any complete one.
      if (arrived < size)
        return std::unexpected(err::id::frame_not_ready);

      longest = std::max(longest.value_or(0), size);
    }

    if (!longest)
      return std::unexpected(err::id::field_invalid_enum);

    return extent{available.first(*longest), *longest};
  }
  // =============

  // Elements
  template<typename Policy>
  std::optional<err::id> parse_content(std::span<const std::uint8_t> bytes, polyglot::bytes<Policy>& element)
  {
    element.value = bytes;

    return std::nullopt;
  }

  template<typename T, typename Policy, typename Codec>
  std::optional<err::id> parse_content(std::span<const std::uint8_t> bytes, value<T, Policy, Codec>& element)
  {
    auto decoded = element.codec.decode(bytes);
    if (!decoded)
      return decoded.error();

    element.value = std::move(*decoded);

    return std::nullopt;
  }

  template<typename T, typename Policy, typename... Cases>
  std::optional<err::id> parse_content(std::span<const std::uint8_t> bytes, enumeration<T, Policy, Cases...>& element)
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

    return err::id::field_invalid_enum;
  }
  // ========

  // Clearing an omitted or unreached position must not leave an earlier result visible.
  template<typename Element>
  constexpr void clear(Element& element)
  {
    if constexpr (requires { element.value; })
    {
      element.value.reset();

      if constexpr (concepts::is_text<Element>)
        element.quote = nullptr;
    }
    else if constexpr (requires { element.count; })
    {
      element.count = 0;

      for (auto& child : element.elements)
        clear(child);
    }
    else if constexpr (requires { element.elements; })
      std::apply([](auto&... fields) { (clear(fields), ...); }, element.elements);
  }

  // Gives the quote to every text of a parsed element. A text inside an inner enclosure already has its own.
  template<typename Element>
  constexpr void set_quote(Element& element, const size::active_quote& quote)
  {
    if constexpr (concepts::is_text<Element>)
    {
      if (!element.quote)
        element.quote = &quote;
    }
    else if constexpr (requires { element.count; })
    {
      for (auto& child : std::span{element.elements}.first(element.count))
        set_quote(child, quote);
    }
    else if constexpr (requires { element.elements; })
      std::apply([&](auto&... fields) { (set_quote(fields, quote), ...); }, element.elements);
  }
}
