#pragma once

#include <cstddef>
#include <utility>
#include <array>
#include <optional>
#include <expected>
#include <tuple>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/contents.hpp>

#include <polyglot/schema/policy/split.hpp>

#include <polyglot/schema/traits/openings.hpp>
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

  template<std::size_t N, typename Element>
  std::optional<err::id> parse_position(reader& content, const split::fixed<N>&, storage<Element>& result)
  {
    const auto bytes = content.take(N);
    if (!bytes)
      return bytes.error();

    reader slot{*bytes, N};
    if (const auto failed = parse_element(slot, typename Element::size_policy_type{}, result))
      return failed;

    // The element must use every byte of its slot.
    if (!slot.is_finished())
      return err::id::field_invalid_size;

    return std::nullopt;
  }

  template<auto... Bytes, typename Element>
  std::optional<err::id> parse_position(reader& content, const split::delimited<Bytes...>& policy, storage<Element>& result)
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

    if (const auto failed = parse_element(position, typename Element::size_policy_type{}, result))
      return failed;

    content.advance(position.position());

    return std::nullopt;
  }

  // Each starts() overload tells whether the content has a first position. Under a separator, that position may be omitted.
  // The markers are those that may open an enclosure in the first position and in the second one.
  template<typename SplitPolicy>
  std::expected<bool, err::id> starts(const reader& content, const SplitPolicy&, reader::sequence_view first, reader::sequence_view)
  {
    return content.find_place({}, first, {}).transform([](place found) { return found != place::end; });
  }

  template<auto... Bytes>
  std::expected<bool, err::id> starts(const reader& content, const split::delimited<Bytes...>& policy, reader::sequence_view first, reader::sequence_view second)
  {
    return content.find_place(policy.sequence, first, second).transform([](place found) { return found != place::end; });
  }

  // Each follows() overload tells whether another position follows the one that ends here, and moves the content to its start.
  // The markers are those that may open an enclosure there. Behind the last position, there are none.
  template<typename SplitPolicy>
  std::expected<bool, err::id> follows(reader& content, const SplitPolicy&, reader::sequence_view next)
  {
    return content.find_place({}, next, {}).transform([](place found) { return found != place::end; });
  }

  template<auto... Bytes>
  std::expected<bool, err::id> follows(reader& content, const split::delimited<Bytes...>& policy, reader::sequence_view next)
  {
    const auto found = content.find_place(policy.sequence, {}, next);
    if (!found)
      return std::unexpected(found.error());

    if (*found == place::content)
      return std::unexpected(err::id::field_invalid_separator);

    if (*found == place::separator)
      content.advance(policy.sequence.size());

    return *found == place::separator;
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
      {
        constexpr std::array<reader::sequence_view, sizeof...(Fields) + 1> markers{traits::openings<typename Fields::element_type>...};

        const auto present = Index == 0 ? starts(content, split_policy, markers[0], markers[1]) : follows(content, split_policy, markers[Index]);
        if (const auto failed = require(present, true, err::id::container_invalid_count))
          return failed;
      }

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
  // An element without members interprets its bytes at once, after their end is found.
  template<typename Element>
    requires (!concepts::is_divided<Element>)
  std::optional<err::id> parse_content(reader& content, storage<Element>& result)
  {
    const auto bytes = content.take_rest();
    if (!bytes)
      return bytes.error();

    // A missing terminator is reported before the errors of the value.
    if constexpr (traits::is_size_policy_terminated<typename Element::size_policy_type>)
      if (content.is_finished())
        return err::id::field_invalid_terminator;

    auto decoded = Element::decode(*bytes);
    if (!decoded)
      return decoded.error();

    if constexpr (requires { result.value; })
      result.value = std::move(*decoded);

    return std::nullopt;
  }

  // The content of a container ends with the known end of the reader, or where a sequence that may end it stands.
  template<typename SizePolicy, typename SplitPolicy, typename... Fields>
  std::optional<err::id> parse_content(reader& content, storage<tuple<SizePolicy, SplitPolicy, Fields...>>& result)
  {
    content.set_overflow(err::id::field_invalid_size);

    if (const auto failed = parse_members(content, SplitPolicy{}, result.members))
      return failed;

    // The members must exhaust the content. Behind a separator, there are further positions.
    return require(follows(content, SplitPolicy{}, {}), false, traits::is_split_policy_delimited<SplitPolicy> ? err::id::container_invalid_count : err::id::field_invalid_size);
  }

  template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
  std::optional<err::id> parse_content(reader& content, storage<list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>>& result)
  {
    content.set_overflow(err::id::field_invalid_size);

    // Behind the last element of a full list, no enclosure can open.
    auto markers = [](std::size_t index) { return index < MaxNum ? reader::sequence_view{traits::openings<Element>} : reader::sequence_view{}; };

    auto more = starts(content, SplitPolicy{}, markers(0), markers(1));
    while (more && *more)
    {
      if (result.count == MaxNum)
        return err::id::container_invalid_count;

      if (const auto failed = parse_position(content, SplitPolicy{}, result.elements[result.count]))
        return failed;

      ++result.count;

      more = follows(content, SplitPolicy{}, markers(result.count));
    }

    if (!more)
      return more.error();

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
