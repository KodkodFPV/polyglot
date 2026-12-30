#pragma once

#include <cstdint>
#include <cstddef>
#include <utility>
#include <span>
#include <optional>
#include <expected>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/containers.hpp>

#include <polyglot/schema/policy/size.hpp>

#include <polyglot/schema/traits/size_policy.hpp>
#include <polyglot/schema/traits/suffix_width.hpp>

#include "reader.hpp"
#include "storage.hpp"


namespace polyglot::detail
{
  // Size policies
  // Each parse_element() overload finds the content of an element, parses it, and moves the input behind the whole element.
  // The parse_content() overloads for a reader are declared later and found through it when the templates are instantiated.

  //! An element without members interprets its bytes at once, after their end is found.
  template<typename Element>
  std::optional<err::id> decode_value(const reader& input, std::span<const std::uint8_t> bytes, storage<Element>& result)
  {
    auto decoded = Element::decode(bytes);
    if (!decoded)
      return decoded.error();

    if constexpr (requires { result.value; })
      result.value = std::move(*decoded);

    if constexpr (is_text<storage<Element>>)
      result.quote = input.quote();

    return std::nullopt;
  }

  //! The content is known and has arrived.
  template<typename Element>
  std::optional<err::id> parse_complete(const reader& input, std::expected<std::span<const std::uint8_t>, err::id> bytes, storage<Element>& result)
  {
    if (!bytes)
      return bytes.error();

    auto content = input.over(*bytes);
    if (const auto failed = parse_content(content, result))
      return failed;

    return content.is_finished() ? std::nullopt : std::optional{err::id::field_invalid_size};
  }

  //! The sequence must stand behind the content. Missing is the error if something else does. Moves the input behind the sequence.
  template<typename Element>
  std::optional<err::id> parse_ended(reader& input, reader content, std::span<const std::uint8_t> sequence, err::id missing, storage<Element>& result)
  {
    if constexpr (concepts::is_divided<Element>)
    {
      if (const auto failed = parse_content(content, result))
        return failed;
    }
    else
    {
      const auto bytes = content.take_rest();
      if (!bytes)
        return bytes.error();

      // A missing sequence is reported before the errors of the value.
      if (content.is_finished())
        return missing;

      if (const auto failed = decode_value(content, *bytes, result))
        return failed;
    }

    const auto found = content.stands(sequence);
    if (!found)
      return found.error();

    if (!*found)
      return missing;

    input.advance(content.position() + sequence.size());

    return std::nullopt;
  }

  //! The size of the content is known.
  template<std::size_t N, typename Element>
  std::optional<err::id> parse_element(reader& input, const size::fixed<N>&, storage<Element>& result)
  {
    return parse_complete(input, input.take(N), result);
  }

  //! The prefix holds the size of the content.
  template<std::size_t N, typename Codec, typename Element>
  std::optional<err::id> parse_element(reader& input, const size::dynamic<N, Codec>&, storage<Element>& result)
  {
    const auto count = input.take(N).and_then(size::dynamic<N, Codec>::decode);
    if (!count)
      return count.error();

    return parse_complete(input, input.take(*count), result);
  }

  //! The content ends at the terminator.
  template<auto... Bytes, typename Element>
  std::optional<err::id> parse_element(reader& input, const size::terminated<Bytes...>& policy, storage<Element>& result)
  {
    static constexpr ending terminator{size::terminated<Bytes...>::terminator_sequence};

    const auto content = input.until(terminator);
    if (!content)
      return content.error();

    return parse_ended(input, *content, policy.terminator_sequence, err::id::field_invalid_terminator, result);
  }

  //! Only the content itself, or what stands around the element, ends it.
  template<typename Element>
  std::optional<err::id> parse_element(reader& input, const size::implicit&, storage<Element>& result)
  {
    // Without a sequence that may end an open element, the end is known, and the whole content must arrive first.
    if constexpr (traits::is_open<Element>)
      if (!input.has_endings())
        return parse_complete(input, input.take_rest(), result);

    auto content = input.rest();
    if (const auto failed = parse_content(content, result))
      return failed;

    input.advance(content.position());

    return std::nullopt;
  }

  //! An element in quotes. Only quotable accepts one without them.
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
        return parse_element(input, size::implicit{}, result);
      else
        return err::id::field_invalid_quote;
    }

    // Behind the opening marker, the closing one ends the content like a terminator.
    input.advance((*quote)->open.size());
    const ending close{(*quote)->close};

    const auto content = input.within(**quote, close);
    if (!content)
      return content.error();

    return parse_ended(input, *content, close.sequence, err::id::field_invalid_quote, result);
  }

  //! Only an enumeration has this policy.
  template<typename Element>
  std::optional<err::id> parse_element(reader& input, const size::matched&, storage<Element>& result)
  {
    const auto entry = input.find_longest(Element::entries, &Element::entry::sequence);
    if (!entry)
      return entry.error();

    if (!*entry)
      return err::id::field_invalid_enum;

    return parse_complete(input, input.take((*entry)->sequence.size()), result);
  }
  // =============
}
