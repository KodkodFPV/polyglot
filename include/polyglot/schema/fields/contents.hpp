#pragma once

#include <tuple>
#include <variant>

#include <polyglot/schema/policy/match.hpp>

#include <polyglot/schema/traits/match_policy.hpp>

#include "containers.hpp"


namespace polyglot
{
  namespace concepts
  {
    template<typename T>
    concept MatchPolicy = traits::is_match_policy<T>;
  }

  // Message content
  template<concepts::MatchPolicy MatchPolicy, concepts::IsField... Fields>
  struct Content
  {
    using MatchPolicyT = MatchPolicy;
    using Storage      = std::tuple<Fields...>;

    Storage fields{};

    static_assert(detail::unique_ids<Fields...>(), "Content: field IDs must be unique");
  };
  // ===============

  namespace detail
  {
    template<typename T>
    inline constexpr bool is_content = false;

    template<typename MatchPolicy, typename... Fields>
    inline constexpr bool is_content<Content<MatchPolicy, Fields...>> = true;

    template<typename First, typename... Rest>
    consteval bool all_reachable()
    {
      if constexpr (sizeof...(Rest) == 0)
        return true;
      else
        return (!traits::match_policy_shadows<typename First::MatchPolicyT, typename Rest::MatchPolicyT> && ...) && all_reachable<Rest...>();
    }
  }

  namespace concepts
  {
    template<typename T>
    concept IsContent = detail::is_content<T>;
  }

  // Frame contents
  template<concepts::IsContent... Messages>
    requires (sizeof...(Messages) > 0)
  struct Contents
  {
    using Storage = std::variant<Messages...>;

    // Holds an empty first message until the parser selects one.
    Storage active{};

    static_assert(detail::all_reachable<Messages...>(), "Contents: a message is unreachable behind an earlier one");
  };
  // ==============
}
