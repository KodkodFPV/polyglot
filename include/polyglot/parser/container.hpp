#pragma once

#include <cstddef>
#include <type_traits>
#include <utility>
#include <optional>
#include <expected>
#include <tuple>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/contents.hpp>

#include <polyglot/schema/policy/split.hpp>

#include <polyglot/schema/traits/openings.hpp>
#include <polyglot/schema/traits/split_policy.hpp>
#include <polyglot/schema/traits/wire_size.hpp>

#include "reader.hpp"


namespace polyglot::detail
{
  // Split policies
  // Each parse_position() overload parses the position at the start of the content and moves the content behind it.
  // process() is declared later and found through the reader when the templates are instantiated.

  // Only the element itself can tell where its position ends.
  template<typename Element>
  std::optional<err::id> parse_position(reader& content, const split::implicit&, Element& element)
  {
    return process(content, element);
  }

  template<std::size_t N, typename Element>
  std::optional<err::id> parse_position(reader& content, const split::fixed<N>&, Element& element)
  {
    const auto bytes = content.take(N);
    if (!bytes)
      return bytes.error();

    reader slot{*bytes, N};
    if (const auto failed = process(slot, element))
      return failed;

    // The element must use every byte of its slot.
    if (!slot.is_finished())
      return err::id::field_invalid_size;

    return std::nullopt;
  }

  template<auto... Bytes, typename Element>
  std::optional<err::id> parse_position(reader& content, const split::delimited<Bytes...>& policy, Element& element)
  {
    const auto separator = content.make_separator(policy.sequence);
    auto position = content.with(separator);

    // For the element, the separator is an end like the others.
    const auto found = position.find_place({}, traits::openings<Element>, {});
    if (!found)
      return found.error();

    // An empty position is omitted: it counts, but its element stays cleared.
    if (*found == place::end)
      return std::nullopt;

    if (const auto failed = process(position, element))
      return failed;

    content.advance(position.position());

    return std::nullopt;
  }

  // Each follows() overload tells whether another position follows the one that ends here. Next is its element, or void behind the last one.
  template<typename Next, typename SplitPolicy>
  std::expected<bool, err::id> follows(const reader& content, const SplitPolicy&)
  {
    return content.find_place({}, traits::openings<Next>, {}).transform([](place next) { return next != place::end; });
  }

  template<typename Next, auto... Bytes>
  std::expected<bool, err::id> follows(const reader& content, const split::delimited<Bytes...>& policy)
  {
    const auto found = content.find_place(policy.sequence, {}, traits::openings<Next>);
    if (found && *found == place::content)
      return std::unexpected(err::id::field_invalid_separator);

    return found.transform([](place next) { return next == place::separator; });
  }

  // Each starts() overload tells whether the content has a first position. Under a separator, that position may be omitted.
  template<typename First, typename Second, typename SplitPolicy>
  std::expected<bool, err::id> starts(const reader& content, const SplitPolicy& policy)
  {
    return follows<First>(content, policy);
  }

  template<typename First, typename Second, auto... Bytes>
  std::expected<bool, err::id> starts(const reader& content, const split::delimited<Bytes...>& policy)
  {
    return content.find_place(policy.sequence, traits::openings<First>, traits::openings<Second>).transform([](place next) { return next != place::end; });
  }
  // ==============

  // Containers
  // Parses members that stand in a fixed order, until one fails.
  template<typename SplitPolicy, typename... Fields>
  std::optional<err::id> parse_members(reader& content, const SplitPolicy& split_policy, std::tuple<Fields...>& members)
  {
    auto parse = [&]<std::size_t Index>() -> std::optional<err::id>
    {
      if constexpr (traits::is_split_policy_delimited<SplitPolicy> && Index > 0)
      {
        const auto separated = follows<typename std::tuple_element_t<Index, std::tuple<Fields...>>::element_type>(content, split_policy);
        if (!separated || !*separated)
          return separated ? err::id::container_invalid_count : separated.error();

        content.advance(traits::separator_width<SplitPolicy>);
      }

      auto member = content.before(traits::reserved_width<SplitPolicy, Index, Fields...>());
      if (!member)
        return member.error();

      if (const auto failed = parse_position(*member, split_policy, std::get<Index>(members)))
        return failed;

      content.advance(member->position());

      return std::nullopt;
    };

    std::optional<err::id> error;
    [&]<std::size_t... I>(std::index_sequence<I...>) { static_cast<void>(((error = parse.template operator()<I>()) || ...)); }(std::index_sequence_for<Fields...>{});

    return error;
  }

  // Each parse_content() overload parses the content and moves it to its end.
  // The content of a container ends with the known end of the reader, or where a sequence that may end it stands.
  template<typename SizePolicy, typename SplitPolicy, typename... Fields>
  std::optional<err::id> parse_content(reader& content, tuple<SizePolicy, SplitPolicy, Fields...>& container)
  {
    constexpr bool delimited = traits::is_split_policy_delimited<SplitPolicy>;

    content.set_overflow(err::id::field_invalid_size);

    // Empty delimited content has no positions.
    if constexpr (delimited)
    {
      // Behind the last member, there is no element.
      using elements_type = std::tuple<typename Fields::element_type..., void>;

      const auto started = starts<std::tuple_element_t<0, elements_type>, std::tuple_element_t<1, elements_type>>(content, container.split_policy);
      if (!started || !*started)
        return started ? err::id::container_invalid_count : started.error();
    }

    if (const auto failed = parse_members(content, container.split_policy, container.elements))
      return failed;

    // The members must exhaust the content. Behind a separator, there are further positions.
    const auto more = follows<void>(content, container.split_policy);
    if (!more)
      return more.error();

    if (*more)
      return delimited ? err::id::container_invalid_count : err::id::field_invalid_size;

    return std::nullopt;
  }

  template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
  std::optional<err::id> parse_content(reader& content, list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>& container)
  {
    content.set_overflow(err::id::field_invalid_size);

    // Behind the last element of a full list, there is no next one, and no opening marker of it.
    using second_type = std::conditional_t<(MaxNum > 1), Element, void>;

    // Empty content has no positions.
    auto more = starts<Element, second_type>(content, container.split_policy);
    while (more && *more)
    {
      if (container.count == MaxNum)
        return err::id::container_invalid_count;

      if (container.count > 0)
        content.advance(traits::separator_width<SplitPolicy>);

      if (const auto failed = parse_position(content, container.split_policy, container.elements[container.count]))
        return failed;

      ++container.count;

      more = container.count < MaxNum ? follows<Element>(content, container.split_policy) : follows<void>(content, container.split_policy);
    }

    if (!more)
      return more.error();

    if (container.count < MinNum)
      return err::id::container_invalid_count;

    return std::nullopt;
  }

  // The fields of a message stand next to each other, like the members of an implicit tuple. The frame checks what follows them.
  template<typename MatchPolicy, typename... Fields>
  std::optional<err::id> parse_content(reader& input, content<MatchPolicy, Fields...>& message)
  {
    return parse_members(input, split::implicit{}, message.fields);
  }
  // ==========
}
