#pragma once

#include <type_traits>

#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/frame.hpp>

#include <polyglot/schema/policy/match.hpp>

#include <polyglot/schema/traits/field.hpp>


namespace polyglot::detail
{
  // Match policies. The schema places every key before contents, so its value is already parsed.
  template<auto Id, auto Value, typename... Fields>
  bool selects(match::equals<Id, Value>, const frame<Fields...>& frame)
  {
    const auto& key = *traits::get_field<Id>(frame).value;

    return key == std::remove_cvref_t<decltype(key)>{Value};
  }

  template<typename... Conditions, typename... Fields>
  bool selects(match::all<Conditions...>, const frame<Fields...>& frame)
  {
    return (selects(Conditions{}, frame) && ...);
  }

  template<typename... Fields>
  bool selects(match::always, const frame<Fields...>&)
  {
    return true;
  }

  // Makes the first message that the header selects the active one. Returns false if there is none.
  template<typename... Messages, typename... Fields>
  bool select(contents<Messages...>& contents, const frame<Fields...>& frame)
  {
    return ((selects(typename Messages::match_policy_type{}, frame) && (contents.active.template emplace<Messages>(), true)) || ...);
  }
  // ==============
}
