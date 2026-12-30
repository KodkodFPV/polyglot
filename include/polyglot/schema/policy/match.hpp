#pragma once

#include <cstddef>
#include <concepts>


//! When a frame carries a message.
namespace polyglot::match
{
  //! @addtogroup messages
  //! @{

  // Equals match policy
  /**
   * Holds if a field before the contents has this value. The encoder writes the value itself.
   *
   * `match::equals<id::command, 1>`
   *
   * @tparam Id     The ID of a value or an enumeration directly in the frame.
   * @tparam Value  A value that the field can have.
   */
  template<auto Id, auto Value>
  struct equals
  {
    static constexpr auto id    = Id;
    static constexpr auto value = Value;
  };
  // ===================

  // All match policy
  namespace detail
  {
    //! Is the type a match::equals?
    template<typename T>
    inline constexpr bool is_equals = false;

    //! True for every match::equals.
    template<auto Id, auto Value>
    inline constexpr bool is_equals<equals<Id, Value>> = true;

    //! IDs of different types name different fields.
    template<typename First, typename Second>
    consteval bool is_same_field()
    {
      if constexpr (std::same_as<decltype(First::id), decltype(Second::id)>)
        return First::id == Second::id;
      else
        return false;
    }

    //! Does every condition name another field?
    template<typename... Conditions>
    consteval bool has_unique_fields()
    {
      return ([]<typename Condition>()
      {
        return (std::size_t{0} + ... + static_cast<std::size_t>(is_same_field<Condition, Conditions>())) == 1;
      }.template operator()<Conditions>() && ...);
    }
  }

  /**
   * Holds if all its conditions hold.
   *
   * @tparam Conditions  match::equals of different fields, at least one.
   */
  template<typename... Conditions>
    requires (sizeof...(Conditions) > 0) && (detail::is_equals<Conditions> && ...)
  struct all
  {
    static_assert(detail::has_unique_fields<Conditions...>(), "all: conditions must compare different fields");
  };
  // ================

  // Always match policy
  //! Holds for every frame. Only the last message can have it.
  struct always {};
  // ===================

  //! @}
}
