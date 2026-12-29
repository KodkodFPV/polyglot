#pragma once

#include <cstddef>
#include <utility>
#include <tuple>

#include <polyglot/schema/fields/elements.hpp>
#include <polyglot/schema/fields/framing.hpp>

#include "position.hpp"


namespace polyglot::traits
{
  //! Returns From and To of the length or the checksum at this position.
  template<std::size_t Pos, typename... Fields>
  consteval auto range()
  {
    static_assert(Pos != npos, "Range: field position must not be npos");

    if constexpr (Pos != npos)
    {
      using field_type = std::tuple_element_t<Pos, std::tuple<Fields...>>;
      return std::pair{field_type::from, field_type::to};
    }
  }
}
