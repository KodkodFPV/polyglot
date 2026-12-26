#pragma once

#include <cstddef>
#include <expected>

#include <polyglot/error.hpp>

#include "region.hpp"
#include "element.hpp"
#include "container.hpp"
#include "framing.hpp"


namespace polyglot::detail
{
  // Every field at every depth takes the same two steps: its size policy finds its content in the region,
  // then its parse_content overload interprets those bytes. Containers recurse from there.
  template<typename Element>
  std::expected<std::size_t, err::id> process(region region, Element& element)
  {
    clear(element);

    auto found = find_extent(region, element);
    if (!found)
      return std::unexpected(found.error());

    if (auto failed = parse_content(found->bytes, element))
      return std::unexpected(*failed);

    if (found->quote)
      set_quote(element, *found->quote);

    return found->consumed;
  }
}
