#pragma once

#include <cstddef>
#include <utility>
#include <tuple>

#include <polyglot/schema/fields.hpp>
#include <polyglot/schema/frame.hpp>

#include "position.hpp"


namespace polyglot::schema::traits
{
  template<std::size_t Pos, typename... Fields>
  consteval auto range()
  {
    if constexpr (Pos == npos)
      return std::pair{std::size_t{0}, std::size_t{0}};
    else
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
