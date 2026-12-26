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

#include "reader.hpp"
#include "element.hpp"


namespace polyglot::detail
{
  // Size policies
  // Each parse_sized() overload finds the content of an element, parses it, and moves the input behind the whole element.
  // The parse_content() overloads for a reader are declared later and found through it when the templates are instantiated.

  // The content is known and has arrived.
  template<typename Element>
  std::optional<err::id> parse_complete(std::expected<std::span<const std::uint8_t>, err::id> bytes, Element& element)
  {
    if (!bytes)
      return bytes.error();

    reader content{*bytes, bytes->size()};

    return parse_content(content, element);
  }

  template<std::size_t N, typename Element>
  std::optional<err::id> parse_sized(reader& input, const size::fixed<N>&, Element& element)
  {
    return parse_complete(input.take(N), element);
  }

  template<std::size_t N, typename Codec, typename Element>
  std::optional<err::id> parse_sized(reader& input, const size::dynamic<N, Codec>& policy, Element& element)
  {
    const auto prefix = input.take(N);
    if (!prefix)
      return prefix.error();

    const auto decoded = policy.codec.decode(*prefix);
    if (!decoded || !std::in_range<std::size_t>(*decoded))
      return err::id::field_invalid_length;

    const auto size = static_cast<std::size_t>(*decoded);
    if (size > std::numeric_limits<std::size_t>::max() - N)
      return err::id::field_invalid_length;

    return parse_complete(input.take(size), element);
  }

  template<auto... Bytes, typename Element>
  std::optional<err::id> parse_sized(reader& input, const size::terminated<Bytes...>& policy, Element& element)
  {
    static constexpr ending terminator{size::terminated<Bytes...>::terminator_sequence};

    auto content = input.until(terminator);
    if (!content)
      return content.error();

    if (const auto failed = parse_content(*content, element))
      return failed;

    // The elements of a container may also have ended with the input, where the terminator is due.
    if (content->is_finished())
      return err::id::field_invalid_terminator;

    input.advance(content->position() + policy.terminator_size);

    return std::nullopt;
  }

  template<typename Element>
  std::optional<err::id> parse_sized(reader& input, const size::to_region_end&, Element& element)
  {
    // Without a sequence that may end it, the end is known, and the whole content must arrive first.
    if (!input.has_endings())
      return parse_complete(input.take_rest(), element);

    auto content = input.rest();
    if (const auto failed = parse_content(content, element))
      return failed;

    input.advance(content.position());

    return std::nullopt;
  }

  template<typename Element>
  std::optional<err::id> parse_enclosure(reader& input, const size::active_quote& quote, Element& element)
  {
    if (const auto failed = parse_complete(input.take_enclosure(quote), element))
      return failed;

    set_quote(element, quote);

    return std::nullopt;
  }

  template<typename... Quotes, typename Element>
  std::optional<err::id> parse_sized(reader& input, const size::quoted<Quotes...>& policy, Element& element)
  {
    const auto quote = input.find_longest(policy.quotes, &size::active_quote::open);
    if (!quote)
      return quote.error();

    if (!*quote)
      return err::id::field_invalid_quote;

    return parse_enclosure(input, **quote, element);
  }

  template<typename... Quotes, typename Element>
  std::optional<err::id> parse_sized(reader& input, const size::quotable<Quotes...>& policy, Element& element)
  {
    const auto quote = input.find_longest(policy.quotes, &size::active_quote::open);
    if (!quote)
      return quote.error();

    if (!*quote)
      return parse_sized(input, size::to_region_end{}, element);

    return parse_enclosure(input, **quote, element);
  }

  // Only an enumeration has this policy.
  template<typename Element>
  std::optional<err::id> parse_sized(reader& input, const size::matched&, Element& element)
  {
    const auto entry = input.find_longest(element.entries, &Element::entry::sequence);
    if (!entry)
      return entry.error();

    if (!*entry)
      return err::id::field_invalid_enum;

    return parse_complete(input.take((*entry)->sequence.size()), element);
  }
  // =============
}
