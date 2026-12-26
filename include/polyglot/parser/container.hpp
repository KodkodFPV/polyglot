#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <span>
#include <optional>
#include <expected>
#include <functional>
#include <tuple>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>

#include <polyglot/schema/traits/first_member.hpp>
#include <polyglot/schema/traits/size_policy.hpp>
#include <polyglot/schema/traits/split_policy.hpp>
#include <polyglot/schema/traits/wire_size.hpp>

#include "region.hpp"
#include "element.hpp"
#include "quote.hpp"


namespace polyglot::detail
{
  // Opening markers
  // Does an enclosure open behind these bytes, where the element starts? It may also be the one of its first member.
  template<typename Element>
  std::expected<bool, err::id> opens(region rest, std::span<const std::uint8_t> before = {})
  {
    std::expected<bool, err::id> result = false;

    if constexpr (!std::is_void_v<Element>)
    {
      using policy_type = typename Element::size_policy_type;

      result = opens<traits::first_member<Element>>(rest, before);

      if constexpr (traits::is_size_policy_quoted<policy_type> || traits::is_size_policy_quotable<policy_type>)
        for (const auto& quote : policy_type::quotes)
        {
          const auto found = stands(rest, 0, before, quote.open);
          if (!found || *found)
            result = result && *result ? result : found;
        }
    }

    return result;
  }
  // ===============

  // Split policies
  // Each parse_position() overload parses the position at the start of the remaining content and returns the bytes it occupies.
  // process() is declared below and found through region when the templates are instantiated.

  // Only the element itself can tell where its position ends.
  template<typename Element>
  std::expected<std::size_t, err::id> parse_position(region rest, const split::implicit&, Element& element)
  {
    return process(rest, element);
  }

  template<std::size_t N, typename Element>
  std::expected<std::size_t, err::id> parse_position(region rest, const split::fixed<N>&, Element& element)
  {
    const auto slot = rest.take(N);
    if (!slot)
      return std::unexpected(slot.error());

    // The element must use every byte of its slot.
    const auto consumed = process(complete_region(*slot), element);
    if (consumed && *consumed != N)
      return std::unexpected(err::id::field_invalid_size);

    return consumed;
  }

  template<auto... Bytes, typename Element>
  std::expected<std::size_t, err::id> parse_position(region rest, const split::delimited<Bytes...>& policy, Element& element)
  {
    // The separator stands before the reserved bytes of the container.
    const ending separator{policy.sequence, rest.reserved, rest.endings};
    rest.endings = &separator;

    // An opening marker may start with the separator or with an end, so it is tested first.
    const auto enclosed = opens<Element>(rest);
    if (!enclosed)
      return std::unexpected(enclosed.error());

    // An empty position is omitted: it counts, but its element stays cleared.
    if (!*enclosed)
      if (const auto omitted = ends(rest); !omitted || *omitted)
        return omitted.transform([](bool) { return std::size_t{0}; });

    return process(rest, element);
  }

  // Each follows() overload tells whether another position follows the one that ends here. Next is its element, or void behind the last one.
  // Reserved bytes stand before some ends, so an end may seem to stand inside an enclosure. An opening marker is therefore tested first.
  template<typename Next, typename SplitPolicy>
  std::expected<bool, err::id> follows(region rest, const SplitPolicy&)
  {
    if (const auto enclosed = opens<Next>(rest); !enclosed || *enclosed)
      return enclosed;

    return ends(rest).transform(std::logical_not{});
  }

  template<typename Next, auto... Bytes>
  std::expected<bool, err::id> follows(region rest, const split::delimited<Bytes...>& policy)
  {
    if (const auto enclosed = opens<Next>(rest, policy.sequence); !enclosed || *enclosed)
      return enclosed;

    if (const auto ended = ends(rest); !ended || *ended)
      return ended.transform(std::logical_not{});

    const auto separated = stands(rest, 0, policy.sequence);
    if (separated && !*separated)
      return std::unexpected(err::id::field_invalid_separator);

    return separated;
  }

  // Does the content have a first position? Next is the element of the second one: under a separator, the first may be omitted.
  template<typename First, typename Next, typename SplitPolicy>
  std::expected<bool, err::id> starts(region content, const SplitPolicy& policy)
  {
    if constexpr (traits::is_split_policy_delimited<SplitPolicy>)
      if (const auto omitted = opens<Next>(content, policy.sequence); !omitted || *omitted)
        return omitted;

    return follows<First>(content, split::implicit{});
  }
  // ==============

  // Containers
  template<typename T>
  concept splits_content = requires { typename T::split_policy_type; };

  // Each parse_elements() overload parses the positions of a container and returns the size of its content.
  // The content ends with its region, or where a sequence that may end it stands.
  template<typename SizePolicy, typename SplitPolicy, typename... Fields>
  std::expected<std::size_t, err::id> parse_elements(region content, tuple<SizePolicy, SplitPolicy, Fields...>& container)
  {
    // Behind the last member, there is no element.
    using elements_type = std::tuple<typename Fields::element_type..., void>;

    constexpr bool delimited = traits::is_split_policy_delimited<SplitPolicy>;

    content.overflow = err::id::field_invalid_size;

    // Empty delimited content has no positions.
    if constexpr (delimited)
      if (const auto started = starts<std::tuple_element_t<0, elements_type>, std::tuple_element_t<1, elements_type>>(content, container.split_policy); !started || !*started)
        return std::unexpected(started ? err::id::container_invalid_count : started.error());

    std::size_t cursor = 0;

    auto parse = [&]<std::size_t Index>() -> std::optional<err::id>
    {
      constexpr auto suffix = traits::reserved_width<SplitPolicy, Index, Fields...>();

      if constexpr (delimited && Index > 0)
      {
        const auto separated = follows<std::tuple_element_t<Index, elements_type>>(content.from(cursor), container.split_policy);
        if (!separated || !*separated)
          return separated ? err::id::container_invalid_count : separated.error();

        cursor += traits::separator_width<SplitPolicy>;
      }

      const auto rest = content.from(cursor);
      if (rest.end < suffix)
        return rest.overflow;

      const auto consumed = parse_position(rest.before(suffix), container.split_policy, std::get<Index>(container.elements));
      if (!consumed)
        return consumed.error();

      cursor += *consumed;

      return std::nullopt;
    };

    // Members are parsed in order until one fails.
    std::optional<err::id> error;
    [&]<std::size_t... I>(std::index_sequence<I...>) { static_cast<void>(((error = parse.template operator()<I>()) || ...)); }(std::index_sequence_for<Fields...>{});
    if (error)
      return std::unexpected(*error);

    // The members must exhaust the content. Behind a separator, there are further positions.
    const auto more = follows<void>(content.from(cursor), container.split_policy);
    if (!more)
      return std::unexpected(more.error());

    if (*more)
      return std::unexpected(delimited ? err::id::container_invalid_count : err::id::field_invalid_size);

    return cursor;
  }

  template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
  std::expected<std::size_t, err::id> parse_elements(region content, list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>& container)
  {
    content.overflow = err::id::field_invalid_size;

    std::size_t cursor = 0;

    // Empty content has no positions.
    auto more = starts<Element, Element>(content, container.split_policy);
    while (more && *more)
    {
      if (container.count == MaxNum)
        return std::unexpected(err::id::container_invalid_count);

      if (container.count > 0)
        cursor += traits::separator_width<SplitPolicy>;

      const auto consumed = parse_position(content.from(cursor), container.split_policy, container.elements[container.count]);
      if (!consumed)
        return consumed;

      cursor += *consumed;
      ++container.count;

      more = follows<Element>(content.from(cursor), container.split_policy);
    }

    if (!more)
      return std::unexpected(more.error());

    if (container.count < MinNum)
      return std::unexpected(err::id::container_invalid_count);

    return cursor;
  }

  // Each process_open() overload parses a container that ends where its elements do, and returns its wire size.
  template<auto... Bytes, typename Container>
  std::expected<std::size_t, err::id> process_open(region region, const size_policy<size::terminated<Bytes...>>& policy, Container& container)
  {
    constexpr std::size_t terminator = size::terminated<Bytes...>::terminator_size;

    if (terminator > region.end)
      return std::unexpected(region.overflow);

    // The elements see neither the sequences nor the reserved bytes from outside.
    const ending own{policy.policy_size.terminator_sequence};
    const auto size = parse_elements({region.available(), region.end, region.overflow, 0, &own}, container);
    if (!size)
      return size;

    // The content may also have ended with its region.
    if (*size == region.end)
      return std::unexpected(err::id::field_invalid_terminator);

    return *size + terminator;
  }

  template<typename Container>
  std::expected<std::size_t, err::id> process_open(region region, const size_policy<size::to_region_end>&, Container& container)
  {
    // Without a sequence that may end it, the end is known, and the whole content must arrive first.
    if (!region.endings)
      if (const auto bytes = region.take(region.end); !bytes)
        return std::unexpected(bytes.error());

    return parse_elements(region, container);
  }

  template<typename... Quotes, typename Container>
  std::expected<std::size_t, err::id> process_open(region region, const size_policy<size::quotable<Quotes...>>&, Container& container)
  {
    const auto quote = find_quote(region, size::quotable<Quotes...>::quotes);
    if (!quote)
      return std::unexpected(quote.error());

    if (!*quote)
      return process_open(region, size_policy<size::to_region_end>{}, container);

    return process_extent(enclosed_extent(region, **quote), container);
  }

  // The content of a container with a known end.
  template<splits_content Container>
  std::optional<err::id> parse_content(std::span<const std::uint8_t> bytes, Container& container)
  {
    const auto size = parse_elements(complete_region(bytes), container);

    return size ? std::nullopt : std::optional{size.error()};
  }
  // ==========
}
