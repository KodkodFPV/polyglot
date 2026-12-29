#pragma once

#include <utility>
#include <concepts>

#include <polyglot/schema/policy/match.hpp>


namespace polyglot::traits
{
  //! Is the type a match::equals?
  template<typename MatchPolicy>
  inline constexpr bool is_match_policy_equals = false;

  //! True for every match::equals.
  template<auto Id, auto Value>
  inline constexpr bool is_match_policy_equals<match::equals<Id, Value>> = true;

  //! Is the type a match::all?
  template<typename MatchPolicy>
  inline constexpr bool is_match_policy_all = false;

  //! True for every match::all.
  template<typename... Conditions>
  inline constexpr bool is_match_policy_all<match::all<Conditions...>> = true;

  //! Is the type match::always?
  template<typename MatchPolicy>
  inline constexpr bool is_match_policy_always = false;

  //! True for match::always.
  template<>
  inline constexpr bool is_match_policy_always<match::always> = true;

  //! Is the type a match policy?
  template<typename T>
  inline constexpr bool is_match_policy = is_match_policy_equals<T> || is_match_policy_all<T> || is_match_policy_always<T>;

  namespace detail
  {
    //! Do two conditions compare the same field with the same value?
    template<typename First, typename Second>
    consteval bool is_same_condition()
    {
      if constexpr (!match::detail::is_same_field<First, Second>())
        return false;
      else if constexpr (std::integral<decltype(First::value)> && std::integral<decltype(Second::value)>)
        return std::cmp_equal(+First::value, +Second::value);
      else if constexpr (requires { First::value == Second::value; })
        return First::value == Second::value;
      else
        return false;
    }

    //! Is the equals condition among those of the policy?
    template<typename Policy, typename Condition>
    inline constexpr bool has_condition = false;

    //! A match::equals is its own only condition.
    template<auto Id, auto Value, typename Condition>
    inline constexpr bool has_condition<match::equals<Id, Value>, Condition> = is_same_condition<match::equals<Id, Value>, Condition>();

    //! A match::all has several conditions.
    template<typename... Conditions, typename Condition>
    inline constexpr bool has_condition<match::all<Conditions...>, Condition> = (is_same_condition<Conditions, Condition>() || ...);
  }

  //! Does the first policy hold whenever the second one does, so that a later second one is never reached?
  template<typename First, typename Second>
  inline constexpr bool match_policy_shadows = false;

  //! A condition holds whenever the second policy has the same one.
  template<auto Id, auto Value, typename Second>
  inline constexpr bool match_policy_shadows<match::equals<Id, Value>, Second> = detail::has_condition<Second, match::equals<Id, Value>>;

  //! Several conditions hold whenever the second policy has all of them.
  template<typename... Conditions, typename Second>
  inline constexpr bool match_policy_shadows<match::all<Conditions...>, Second> = (detail::has_condition<Second, Conditions> && ...);

  //! Nothing is reached behind match::always.
  template<typename Second>
  inline constexpr bool match_policy_shadows<match::always, Second> = true;
}
