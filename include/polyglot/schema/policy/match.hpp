#pragma once

#include <cstddef>
#include <concepts>


namespace polyglot::match
{
  // Equals match policy
  template<auto ID, auto Expected>
  struct Equals
  {
    static constexpr auto id    = ID;
    static constexpr auto value = Expected;
  };
  // ===================

  // All match policy
  namespace detail
  {
    template<typename T>
    inline constexpr bool is_equals = false;

    template<auto ID, auto Expected>
    inline constexpr bool is_equals<Equals<ID, Expected>> = true;

    // IDs of different types name different fields.
    template<typename First, typename Second>
    consteval bool same_field()
    {
      if constexpr (std::same_as<decltype(First::id), decltype(Second::id)>)
        return First::id == Second::id;
      else
        return false;
    }

    template<typename... Conditions>
    consteval bool unique_fields()
    {
      return ([]<typename Condition>()
      {
        return (std::size_t{0} + ... + static_cast<std::size_t>(same_field<Condition, Conditions>())) == 1;
      }.template operator()<Conditions>() && ...);
    }
  }

  template<typename... Conditions>
    requires (sizeof...(Conditions) > 0) && (detail::is_equals<Conditions> && ...)
  struct All
  {
    static_assert(detail::unique_fields<Conditions...>(), "All: conditions must compare different fields");
  };
  // ================

  // Always match policy
  struct Always {};
  // ===================
}
