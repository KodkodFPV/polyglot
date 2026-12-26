#pragma once

#include <optional>

#include <polyglot/error.hpp>

#include <polyglot/schema/traits/size_policy.hpp>

#include "reader.hpp"
#include "element.hpp"
#include "framing.hpp"
#include "size.hpp"
#include "container.hpp"


namespace polyglot::detail
{
  // The content of an element without a split policy. Its end is found first, and the bytes before it are interpreted at once.
  template<typename Element>
    requires (!requires { typename Element::split_policy_type; })
  std::optional<err::id> parse_content(reader& content, Element& element)
  {
    const auto bytes = content.take_rest();
    if (!bytes)
      return bytes.error();

    // A missing terminator is reported before the errors of the value.
    if constexpr (traits::is_size_policy_terminated<typename Element::size_policy_type>)
      if (content.is_finished())
        return err::id::field_invalid_terminator;

    return parse_bytes(*bytes, element);
  }

  // Parses a field at any depth and moves the input behind it. Its size policy finds the content, and containers recurse from there.
  template<typename Element>
  std::optional<err::id> process(reader& input, Element& element)
  {
    clear(element);

    return parse_sized(input, element.policy_size, element);
  }
}
