#pragma once

#include <cstddef>
#include <utility>
#include <tuple>

#include <polyglot/schema/fields/elements.hpp>
#include <polyglot/schema/fields/framing.hpp>
#include <polyglot/schema/frame.hpp>

#include "position.hpp"


namespace polyglot::traits
{
  template<std::size_t Pos, typename... Fields>
  consteval auto range()
  {
    static_assert(Pos != npos, "Range: field position must not be npos");

    if constexpr (Pos != npos)
    {
      using T = std::tuple_element_t<Pos, std::tuple<Fields...>>;
      return std::pair{T::from, T::to};
    }
  }

  template<typename T, std::size_t Pos>
  inline constexpr bool length_covers = false;

  template<typename... Fields, std::size_t Pos>
  inline constexpr bool length_covers<Frame<Fields...>, Pos> = []
  {
    static_assert(Pos != npos, "Length covers: field position must not be npos");

    constexpr auto length_pos = position_length<Frame<Fields...>>;

    if constexpr (length_pos == npos || Pos >= sizeof...(Fields))
      return false;
    else
    {
      constexpr auto bounds = range<length_pos, Fields...>();
      return bounds.first <= Pos && Pos <= bounds.second;
    }
  }();
}
