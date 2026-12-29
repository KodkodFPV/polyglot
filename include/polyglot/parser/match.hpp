#pragma once

#include <type_traits>

#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/frame.hpp>

#include <polyglot/schema/policy/match.hpp>

#include "storage.hpp"


namespace polyglot::detail
{
  // Match policies
  //! Does the policy hold? The schema places every key before contents, so its value is already parsed.
  template<auto Id, auto Value, typename... Fields>
  bool matches(match::equals<Id, Value>, const storage<frame<Fields...>>& frame)
  {
    const auto& key = *get_field<Id>(frame).value;

    return key == std::remove_cvref_t<decltype(key)>{Value};
  }

  //! Every condition must hold.
  template<typename... Conditions, typename... Fields>
  bool matches(match::all<Conditions...>, const storage<frame<Fields...>>& frame)
  {
    return (matches(Conditions{}, frame) && ...);
  }

  //! Holds for every frame.
  template<typename... Fields>
  bool matches(match::always, const storage<frame<Fields...>>&)
  {
    return true;
  }

  //! Makes the first message that the header selects the active one. Returns false if there is none.
  template<typename... Messages, typename... Fields>
  bool select(storage<contents<Messages...>>& contents, const storage<frame<Fields...>>& frame)
  {
    return ((matches(typename Messages::match_policy_type{}, frame) && (contents.active.template emplace<storage<Messages>>(), true)) || ...);
  }
  // ==============
}
