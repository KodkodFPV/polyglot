#pragma once

#include <cstddef>
#include <utility>
#include <optional>
#include <expected>
#include <tuple>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/contents.hpp>

#include <polyglot/schema/policy/split.hpp>

#include <polyglot/schema/traits/size_policy.hpp>
#include <polyglot/schema/traits/split_policy.hpp>
#include <polyglot/schema/traits/suffix_width.hpp>

#include "reader.hpp"
#include "size_policy.hpp"
#include "storage.hpp"


namespace polyglot::detail
{
  // Split policies
  // Each parse_position() overload parses the position at the start of the content and moves the content behind it.

  // Only the element itself can tell where its position ends.
  template<typename Element>
  std::optional<err::id> parse_position(reader& content, const split::implicit&, storage<Element>& result)
  {
    return parse_element(content, typename Element::size_policy_type{}, result);
  }

  template<auto... Bytes, typename Element>
  std::optional<err::id> parse_position(reader& content, const split::delimited<Bytes...>& policy, storage<Element>& result)
  {
    // For the element, the separator is an end like the others.
    const auto separator = content.make_separator(policy.sequence);
    auto position = content.with(separator);

    const auto ended = position.ends();
    if (!ended)
      return ended.error();

    // An empty position is omitted: it counts, but its element stays cleared.
    if (*ended)
      return std::nullopt;

    if (const auto failed = parse_element(position, typename Element::size_policy_type{}, result))
      return failed;

    content.advance(position.position());

    return std::nullopt;
  }

  // Each follows() overload tells whether another position follows the one that ends here, and moves the content to its start.
  inline std::expected<bool, err::id> follows(reader& content, const split::implicit&)
  {
    return content.ends().transform([](bool ended) { return !ended; });
  }

  template<auto... Bytes>
  std::expected<bool, err::id> follows(reader& content, const split::delimited<Bytes...>& policy)
  {
    if (const auto ended = content.ends(); !ended || *ended)
      return ended.transform([](bool) { return false; });

    const auto found = content.stands(policy.sequence);
    if (!found)
      return found;

    if (*found)
      content.advance(policy.sequence.size());
    else if (!content.has_reserved()) // The reserved bytes may follow at once.
      return std::unexpected(err::id::field_invalid_separator);

    return *found;
  }
  // ==============

  // Contents
  // Turns an answer other than the expected one into an error.
  inline std::optional<err::id> require(const std::expected<bool, err::id>& answer, bool expected, err::id error)
  {
    if (!answer)
      return answer.error();

    return *answer == expected ? std::nullopt : std::optional{error};
  }

  // Parses members that stand in a fixed order, until one fails.
  template<typename SplitPolicy, typename... Fields>
  std::optional<err::id> parse_members(reader& content, const SplitPolicy& split_policy, std::tuple<storage<Fields>...>& members)
  {
    auto parse = [&]<std::size_t Index>() -> std::optional<err::id>
    {
      // Only a separator shows that a member is missing.
      if constexpr (traits::is_split_policy_delimited<SplitPolicy>)
        if (const auto failed = require(Index == 0 ? content.ends() : follows(content, split_policy), Index > 0, err::id::container_invalid_count))
          return failed;

      constexpr auto suffix = *traits::member_suffix_width<SplitPolicy, Index, Fields...>();

      auto member = content.before(suffix);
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
  template<typename Element>
    requires (!concepts::is_divided<Element>)
  std::optional<err::id> parse_content(reader& content, storage<Element>& result)
  {
    const auto bytes = content.take_rest();
    if (!bytes)
      return bytes.error();

    // Between separators, a value that leaves all its bytes to the reserved fields is omitted.
    if (bytes->empty() && content.is_position())
      return std::nullopt;

    return decode_value(content, *bytes, result);
  }

  // The content of a container ends with the known end of the reader, or where a sequence that may end it stands.
  template<typename SizePolicy, typename SplitPolicy, typename... Fields>
  std::optional<err::id> parse_content(reader& content, storage<tuple<SizePolicy, SplitPolicy, Fields...>>& result)
  {
    content.set_overflow(err::id::field_invalid_size);

    if (const auto failed = parse_members(content, SplitPolicy{}, result.members))
      return failed;

    // Empty content has no positions, and behind a separator, there are further ones.
    if constexpr (traits::is_split_policy_delimited<SplitPolicy>)
      return content.position() == 0 ? std::optional{err::id::container_invalid_count} : require(follows(content, SplitPolicy{}), false, err::id::container_invalid_count);
    else
      return std::nullopt;
  }

  template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
  std::optional<err::id> parse_content(reader& content, storage<list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>>& result)
  {
    content.set_overflow(err::id::field_invalid_size);

    // The count ends a closed list without a size of its own.
    if constexpr (traits::is_size_policy_implicit<SizePolicy> && !traits::is_open<list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>>)
    {
      for (; result.count < MaxNum; ++result.count)
        if (const auto failed = parse_position(content, SplitPolicy{}, result.elements[result.count]))
          return failed;

      return std::nullopt;
    }

    // Without separators, nothing shows where the reserved bytes start, so the elements get everything before them.
    if constexpr (traits::is_split_policy_implicit<SplitPolicy>)
      if (content.has_reserved())
        return parse_complete(content, content.take_rest(), result);

    auto more = follows(content, split::implicit{});
    while (more && *more)
    {
      if (result.count == MaxNum)
        return err::id::container_invalid_count;

      if (const auto failed = parse_position(content, SplitPolicy{}, result.elements[result.count]))
        return failed;

      ++result.count;

      more = follows(content, SplitPolicy{});
    }

    if (!more)
      return more.error();

    // Content without bytes has no positions, although the reserved bytes hid its end from the first one.
    if constexpr (traits::is_split_policy_delimited<SplitPolicy>)
      if (content.position() == 0 && result.count > 0)
      {
        result.count = 0;
        clear(result.elements.front());
      }

    if (result.count < MinNum)
      return err::id::container_invalid_count;

    return std::nullopt;
  }

  // The fields of a message stand next to each other, like the members of an implicit tuple. The frame checks what follows them.
  template<typename MatchPolicy, typename... Fields>
  std::optional<err::id> parse_content(reader& input, storage<content<MatchPolicy, Fields...>>& result)
  {
    return parse_members(input, split::implicit{}, result.members);
  }
  // ========
}
