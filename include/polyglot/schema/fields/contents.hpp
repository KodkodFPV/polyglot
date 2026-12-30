#pragma once

#include <polyglot/schema/policy/match.hpp>

#include <polyglot/schema/traits/match_policy.hpp>

#include "containers.hpp"


namespace polyglot
{
  //! @addtogroup messages
  //! @{

  namespace concepts
  {
    //! Is the type a match policy?
    template<typename T>
    concept match_policy = traits::is_match_policy<T>;
  }

  // Message content
  /**
   * Describes one message that a frame can carry. Its fields follow one another directly.
   *
   * @tparam MatchPolicy  When a received frame carries this message, see polyglot::match.
   * @tparam Fields       polyglot::field, or nothing for a message without fields.
   */
  template<concepts::match_policy MatchPolicy, concepts::is_field... Fields>
  struct content
  {
    using match_policy_type = MatchPolicy;

    static_assert(detail::has_unique_ids<Fields...>(), "content: field IDs must be unique");
  };
  // ===============

  namespace detail
  {
    //! Is the type a polyglot::content?
    template<typename T>
    inline constexpr bool is_content = false;

    //! True for every polyglot::content.
    template<typename MatchPolicy, typename... Fields>
    inline constexpr bool is_content<content<MatchPolicy, Fields...>> = true;

    //! Is every message free of an earlier one that matches whenever it does?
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
    //! Is the type a polyglot::content?
    template<typename T>
    concept is_content = detail::is_content<T>;
  }

  // Frame contents
  /**
   * Lists the messages that a frame can carry at this position. A frame carries one of them.
   *
   * @tparam Messages  polyglot::content, at least one. The decoder takes the first one whose match policy holds.
   */
  template<concepts::is_content... Messages>
    requires (sizeof...(Messages) > 0)
  struct contents
  {
    static_assert(detail::all_reachable<Messages...>(), "contents: a message is unreachable behind an earlier one");
  };
  // ==============

  //! @}
}
