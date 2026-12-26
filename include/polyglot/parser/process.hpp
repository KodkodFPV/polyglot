#pragma once

#include <cstddef>
#include <expected>

#include <polyglot/error.hpp>

#include <polyglot/schema/traits/size_policy.hpp>

#include "region.hpp"
#include "element.hpp"
#include "container.hpp"
#include "framing.hpp"


namespace polyglot::detail
{
  // Interprets the content that the size policy found, and returns the wire size of the element.
  template<typename Element>
  std::expected<std::size_t, err::id> process_extent(const extent_result& found, Element& element)
  {
    if (!found)
      return std::unexpected(found.error());

    if (auto failed = parse_content(found->bytes, element))
      return std::unexpected(*failed);

    if (found->quote)
      set_quote(element, *found->quote);

    return found->consumed;
  }

  // Every field at every depth takes the same two steps: its size policy finds its content in the region,
  // then its parse_content overload interprets those bytes. Containers recurse from there.
  // The content of a container without a known end is only found by parsing its elements, so both steps are one there.
  template<typename Element>
  std::expected<std::size_t, err::id> process(region region, Element& element)
  {
    using policy_type = typename Element::size_policy_type;

    clear(element);

    if constexpr (splits_in_place<Element> && (traits::is_size_policy_terminated<policy_type> || traits::is_size_policy_open_ended<policy_type>))
      return process_open(region, element, element);
    else
      return process_extent(find_extent(region, element), element);
  }
}
