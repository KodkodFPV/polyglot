#pragma once

#include <cstdint>
#include <cstddef>
#include <limits>
#include <utility>
#include <span>
#include <optional>
#include <expected>

#include <polyglot/error.hpp>

#include <polyglot/schema/policy/size.hpp>

#include <polyglot/schema/traits/size_policy.hpp>

#include "reader.hpp"
#include "storage.hpp"
#include "element.hpp"


namespace polyglot::detail
{
  // Size policies
  // Each parse_element() overload finds the content of an element, parses it, and moves the input behind the whole element.
  // The parse_content() overloads for a reader are declared later and found through it when the templates are instantiated.

  // The content is known and has arrived.
  template<typename Element>
  std::optional<err::id> parse_complete(std::expected<std::span<const std::uint8_t>, err::id> bytes, storage<Element>& result)
  {
    if (!bytes)
      return bytes.error();

    reader content{*bytes, bytes->size()};

    return parse_content(content, result);
  }

  template<std::size_t N, typename Element>
  std::optional<err::id> parse_element(reader& input, const size::fixed<N>&, storage<Element>& result)
  {
    return parse_complete(input.take(N), result);
  }

  template<std::size_t N, typename Codec, typename Element>
  std::optional<err::id> parse_element(reader& input, const size::dynamic<N, Codec>&, storage<Element>& result)
  {
    const auto prefix = input.take(N);
    if (!prefix)
      return prefix.error();

    const auto decoded = Codec{}.decode(*prefix);
    if (!decoded || !std::in_range<std::size_t>(*decoded))
      return err::id::field_invalid_length;

    const auto size = static_cast<std::size_t>(*decoded);
    if (size > std::numeric_limits<std::size_t>::max() - N)
      return err::id::field_invalid_length;

    return parse_complete(input.take(size), result);
  }

  template<auto... Bytes, typename Element>
  std::optional<err::id> parse_element(reader& input, const size::terminated<Bytes...>& policy, storage<Element>& result)
  {
    static constexpr ending terminator{size::terminated<Bytes...>::terminator_sequence};

    auto content = input.until(terminator);
    if (!content)
      return content.error();

    if (const auto failed = parse_content(*content, result))
      return failed;

    // The elements of a container may also have ended with the input, where the terminator is due.
    if (content->is_finished())
      return err::id::field_invalid_terminator;

    input.advance(content->position() + policy.terminator_size);

    return std::nullopt;
  }

  template<typename Element>
  std::optional<err::id> parse_element(reader& input, const size::to_region_end&, storage<Element>& result)
  {
    // Without a sequence that may end it, the end is known, and the whole content must arrive first.
    if (!input.has_endings())
      return parse_complete(input.take_rest(), result);

    auto content = input.rest();
    if (const auto failed = parse_content(content, result))
      return failed;

    input.advance(content.position());

    return std::nullopt;
  }

  // An element in quotes. Only quotable accepts one without them.
  template<typename Policy, typename Element>
    requires (traits::is_size_policy_quoted<Policy> || traits::is_size_policy_quotable<Policy>)
  std::optional<err::id> parse_element(reader& input, const Policy& policy, storage<Element>& result)
  {
    const auto quote = input.find_longest(policy.quotes, &size::active_quote::open);
    if (!quote)
      return quote.error();

    if (!*quote)
    {
      if constexpr (traits::is_size_policy_quotable<Policy>)
        return parse_element(input, size::to_region_end{}, result);
      else
        return err::id::field_invalid_quote;
    }

    if (const auto failed = parse_complete(input.take_enclosure(**quote), result))
      return failed;

    set_quote(result, **quote);

    return std::nullopt;
  }

  // Only an enumeration has this policy.
  template<typename Element>
  std::optional<err::id> parse_element(reader& input, const size::matched&, storage<Element>& result)
  {
    const auto entry = input.find_longest(Element::entries, &Element::entry::sequence);
    if (!entry)
      return entry.error();

    if (!*entry)
      return err::id::field_invalid_enum;

    return parse_complete(input.take((*entry)->sequence.size()), result);
  }
  // =============
}
