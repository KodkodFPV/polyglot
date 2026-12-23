#pragma once

#include <cstdint>
#include <cstddef>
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

#include <polyglot/schema/traits/split_policy.hpp>
#include <polyglot/schema/traits/wire_size.hpp>

#include "region.hpp"
#include "quote.hpp"


namespace polyglot::detail
{
  // Split policies
  // Each parse_position() overload parses the position at the start of the remaining content and returns the bytes it occupies.
  // process() is declared below and found through Region when the templates are instantiated.

  // The element must use every byte of its position.
  template<typename Element>
  std::expected<std::size_t, err::ID> parse_whole(std::span<const std::uint8_t> bytes, Element& element)
  {
    auto consumed = process(complete_region(bytes), element);
    if (consumed && *consumed != bytes.size())
      return std::unexpected(err::ID::FieldInvalidSize);

    return consumed;
  }

  // Only the element itself can tell where its position ends.
  template<typename Element>
  std::expected<std::size_t, err::ID> parse_position(std::span<const std::uint8_t> rest, const split::Implicit&, Element& element)
  {
    return process(complete_region(rest), element);
  }

  template<std::size_t N, typename Element>
  std::expected<std::size_t, err::ID> parse_position(std::span<const std::uint8_t> rest, const split::Fixed<N>&, Element& element)
  {
    if (rest.size() < N)
      return std::unexpected(err::ID::FieldInvalidSize);

    return parse_whole(rest.first(N), element);
  }

  template<auto... Bytes, typename Element>
  std::expected<std::size_t, err::ID> parse_position(std::span<const std::uint8_t> rest, const split::Delimited<Bytes...>& policy, Element& element)
  {
    const auto found = std::ranges::search(rest, policy.sequence);
    const auto bytes = rest.first(static_cast<std::size_t>(found.begin() - rest.begin()));

    // An empty position is omitted: it counts, but its element stays cleared.
    if (bytes.empty())
      return 0;

    return parse_whole(bytes, element);
  }

  template<typename SplitPolicy, typename... Quotes, typename Element>
  std::expected<std::size_t, err::ID> parse_position(std::span<const std::uint8_t> rest, const split::Quoted<SplitPolicy, Quotes...>& policy, Element& element)
  {
    constexpr bool fixed = traits::is_split_policy_fixed<SplitPolicy>;

    // An enclosure cannot leave its fixed slot.
    if constexpr (fixed)
    {
      if (rest.size() < SplitPolicy::size)
        return std::unexpected(err::ID::FieldInvalidSize);

      rest = rest.first(SplitPolicy::size);
    }

    auto enclosed = enclosure(rest, policy);
    if (!enclosed)
      return std::unexpected(enclosed.error());

    const auto [marker, size] = *enclosed;

    if (size == 0)
      return parse_position(rest, policy.split_policy, element);

    // A closing marker must end a fixed slot, and meet a separator or the end of delimited content.
    if (fixed && size != rest.size())
      return std::unexpected(err::ID::FieldInvalidSize);

    if constexpr (traits::is_split_policy_delimited<SplitPolicy>)
      if (size != rest.size() && !matches(rest, size, SplitPolicy::sequence))
        return std::unexpected(err::ID::FieldInvalidSeparator);

    auto parsed = parse_whole(rest.subspan(marker, size - 2 * marker), element);
    if (!parsed)
      return parsed;

    return size;
  }
  // ==============

  // Containers
  template<typename SizePolicy, typename SplitPolicy, typename... Fields>
  std::optional<err::ID> parse_content(std::span<const std::uint8_t> rest, Tuple<SizePolicy, SplitPolicy, Fields...>& container)
  {
    constexpr bool delimited = traits::is_split_policy_delimited<traits::unquoted_split_policy_t<SplitPolicy>>;
    constexpr auto separator = traits::separator_width<SplitPolicy>;

    // Empty delimited content has no positions.
    if (delimited && rest.empty())
      return err::ID::ContainerInvalidCount;

    auto parse = [&]<std::size_t Index>() -> std::optional<err::ID>
    {
      constexpr auto reserved = traits::reserved_width<SplitPolicy, Index, Fields...>();

      if constexpr (Index > 0)
      {
        if (rest.size() < separator)
          return err::ID::ContainerInvalidCount;

        rest = rest.subspan(separator);
      }

      if (rest.size() < reserved)
        return err::ID::FieldInvalidSize;

      auto consumed = parse_position(rest.first(rest.size() - reserved), container.split_policy, std::get<Index>(container.elements));
      if (!consumed)
        return consumed.error();

      rest = rest.subspan(*consumed);

      return std::nullopt;
    };

    // Members are parsed in order until one fails.
    std::optional<err::ID> error;
    [&]<std::size_t... I>(std::index_sequence<I...>) { static_cast<void>(((error = parse.template operator()<I>()) || ...)); }(std::index_sequence_for<Fields...>{});
    if (error)
      return error;

    // The members must exhaust the content. Delimited content that remains holds further positions.
    if (!rest.empty())
      return delimited ? err::ID::ContainerInvalidCount : err::ID::FieldInvalidSize;

    return std::nullopt;
  }

  template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
  std::optional<err::ID> parse_content(std::span<const std::uint8_t> rest, List<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>& container)
  {
    while (!rest.empty())
    {
      if (container.count == MaxNum)
        return err::ID::ContainerInvalidCount;

      if (container.count > 0)
        rest = rest.subspan(traits::separator_width<SplitPolicy>);

      auto consumed = parse_position(rest, container.split_policy, container.elements[container.count]);
      if (!consumed)
        return consumed.error();

      rest = rest.subspan(*consumed);
      ++container.count;
    }

    if (container.count < MinNum)
      return err::ID::ContainerInvalidCount;

    return std::nullopt;
  }
  // ==========
}
