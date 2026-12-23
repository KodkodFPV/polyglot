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
  std::expected<std::size_t, err::ID> process(Region region, Element& element)
  {
    clear(element);

    auto found = content(region, element.policy_size);
    if (!found)
      return std::unexpected(found.error());

    if (auto failed = parse_content(found->bytes, element))
      return std::unexpected(*failed);

    return found->consumed;
  }
}
