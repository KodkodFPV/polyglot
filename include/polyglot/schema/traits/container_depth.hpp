#pragma once

#include <cstddef>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/frame.hpp>


namespace polyglot::traits
{
  template<typename T>
  inline constexpr std::size_t container_depth = 0;

  namespace detail
  {
    template<typename... Ts>
    consteval std::size_t max_container_depth()
    {
      std::size_t result = 0;
      ((result = result < container_depth<Ts> ? container_depth<Ts> : result), ...);
      return result;
    }
  }

  template<auto ID, typename Element>
  inline constexpr std::size_t container_depth<Field<ID, Element>> = container_depth<Element>;

  template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
  inline constexpr std::size_t container_depth<List<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>> = 1 + container_depth<Element>;

  template<typename SizePolicy, typename SplitPolicy, typename... Fields>
  inline constexpr std::size_t container_depth<Tuple<SizePolicy, SplitPolicy, Fields...>> = 1 + detail::max_container_depth<Fields...>();

  template<typename... Fields>
  inline constexpr std::size_t container_depth<Frame<Fields...>> = detail::max_container_depth<Fields...>();
}
