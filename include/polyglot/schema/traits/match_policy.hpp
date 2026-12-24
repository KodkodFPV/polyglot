#pragma once

#include <utility>
#include <concepts>

#include <polyglot/schema/policy/match.hpp>


namespace polyglot::traits
{
  template<typename MatchPolicy>
  inline constexpr bool is_match_policy_equals = false;

  template<auto Id, auto Expected>
  inline constexpr bool is_match_policy_equals<match::equals<Id, Expected>> = true;

  template<typename MatchPolicy>
  inline constexpr bool is_match_policy_all = false;

  template<typename... Conditions>
  inline constexpr bool is_match_policy_all<match::all<Conditions...>> = true;

  template<typename MatchPolicy>
  inline constexpr bool is_match_policy_always = false;

  template<>
  inline constexpr bool is_match_policy_always<match::always> = true;

  template<typename T>
  inline constexpr bool is_match_policy = is_match_policy_equals<T> || is_match_policy_all<T> || is_match_policy_always<T>;

  namespace detail
  {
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

    // Is the equals condition among those of the policy?
    template<typename Policy, typename Condition>
    inline constexpr bool has_condition = false;

    template<auto Id, auto Expected, typename Condition>
    inline constexpr bool has_condition<match::equals<Id, Expected>, Condition> = is_same_condition<match::equals<Id, Expected>, Condition>();

    template<typename... Conditions, typename Condition>
    inline constexpr bool has_condition<match::all<Conditions...>, Condition> = (is_same_condition<Conditions, Condition>() || ...);
  }

  // Does the first policy hold whenever the second one does, so that a later second one is never reached?
  template<typename First, typename Second>
  inline constexpr bool match_policy_shadows = false;

  template<auto Id, auto Expected, typename Second>
  inline constexpr bool match_policy_shadows<match::equals<Id, Expected>, Second> = detail::has_condition<Second, match::equals<Id, Expected>>;

  template<typename... Conditions, typename Second>
  inline constexpr bool match_policy_shadows<match::all<Conditions...>, Second> = (detail::has_condition<Second, Conditions> && ...);

  template<typename Second>
  inline constexpr bool match_policy_shadows<match::always, Second> = true;
}
