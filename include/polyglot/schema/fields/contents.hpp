#pragma once

#include <variant>
#include <tuple>

#include <polyglot/schema/policy/match.hpp>

#include <polyglot/schema/traits/match_policy.hpp>

#include "containers.hpp"


namespace polyglot
{
  namespace concepts
  {
    template<typename T>
    concept match_policy = traits::is_match_policy<T>;
  }

  // Message content
  template<concepts::match_policy MatchPolicy, concepts::is_field... Fields>
  struct content
  {
    using match_policy_type = MatchPolicy;
    using storage_type      = std::tuple<Fields...>;

    storage_type fields{};

    static_assert(detail::has_unique_ids<Fields...>(), "content: field IDs must be unique");
  };
  // ===============

  namespace detail
  {
    template<typename T>
    inline constexpr bool is_content = false;

    template<typename MatchPolicy, typename... Fields>
    inline constexpr bool is_content<content<MatchPolicy, Fields...>> = true;

    template<typename First, typename... Rest>
    consteval bool all_reachable()
    {
      if constexpr (sizeof...(Rest) == 0)
        return true;
      else
        return (!traits::match_policy_shadows<typename First::match_policy_type, typename Rest::match_policy_type> && ...) && all_reachable<Rest...>();
    }
  }

  namespace concepts
  {
    template<typename T>
    concept is_content = detail::is_content<T>;
  }

  // Frame contents
  template<concepts::is_content... Messages>
    requires (sizeof...(Messages) > 0)
  struct contents
  {
    using storage_type = std::variant<Messages...>;

    // Holds an empty first message until the parser selects one.
    storage_type active{};

    static_assert(detail::all_reachable<Messages...>(), "contents: a message is unreachable behind an earlier one");
  };
  // ==============
}
