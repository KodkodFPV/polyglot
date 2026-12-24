#pragma once

#include <utility>
#include <concepts>

#include <polyglot/schema/policy/match.hpp>


namespace polyglot::traits
{
  template<typename MatchPolicy>
  inline constexpr bool is_match_policy_equals = false;

  template<auto ID, auto Expected>
  inline constexpr bool is_match_policy_equals<match::Equals<ID, Expected>> = true;

  template<typename MatchPolicy>
  inline constexpr bool is_match_policy_all = false;

  template<typename... Conditions>
  inline constexpr bool is_match_policy_all<match::All<Conditions...>> = true;

  template<typename MatchPolicy>
  inline constexpr bool is_match_policy_always = false;

  template<>
  inline constexpr bool is_match_policy_always<match::Always> = true;

  template<typename T>
  inline constexpr bool is_match_policy = is_match_policy_equals<T> || is_match_policy_all<T> || is_match_policy_always<T>;

  namespace detail
  {
    template<typename First, typename Second>
    consteval bool same_condition()
    {
      if constexpr (!match::detail::same_field<First, Second>())
        return false;
      else if constexpr (std::integral<decltype(First::value)> && std::integral<decltype(Second::value)>)
        return std::cmp_equal(+First::value, +Second::value);
      else if constexpr (requires { First::value == Second::value; })
        return First::value == Second::value;
      else
        return false;
    }

    // Is the Equals condition among those of the policy?
    template<typename Policy, typename Condition>
    inline constexpr bool has_condition = false;

    template<auto ID, auto Expected, typename Condition>
    inline constexpr bool has_condition<match::Equals<ID, Expected>, Condition> = same_condition<match::Equals<ID, Expected>, Condition>();

    template<typename... Conditions, typename Condition>
    inline constexpr bool has_condition<match::All<Conditions...>, Condition> = (same_condition<Conditions, Condition>() || ...);
  }

  // Does the first policy hold whenever the second one does, so that a later second one is never reached?
  template<typename First, typename Second>
  inline constexpr bool match_policy_shadows = false;

  template<auto ID, auto Expected, typename Second>
  inline constexpr bool match_policy_shadows<match::Equals<ID, Expected>, Second> = detail::has_condition<Second, match::Equals<ID, Expected>>;

  template<typename... Conditions, typename Second>
  inline constexpr bool match_policy_shadows<match::All<Conditions...>, Second> = (detail::has_condition<Second, Conditions> && ...);

  template<typename Second>
  inline constexpr bool match_policy_shadows<match::Always, Second> = true;
}
