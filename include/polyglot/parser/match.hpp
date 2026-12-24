#pragma once

#include <type_traits>

#include <polyglot/schema/frame.hpp>

#include <polyglot/schema/policy/match.hpp>

#include <polyglot/schema/traits/field.hpp>


namespace polyglot::detail
{
  // Match policies. The schema places every key before Contents, so its value is already parsed.
  template<auto ID, auto Expected, typename... Fields>
  bool selects(match::Equals<ID, Expected>, const Frame<Fields...>& frame)
  {
    const auto& key = *traits::field<ID>(frame).value;

    return key == std::remove_cvref_t<decltype(key)>{Expected};
  }

  template<typename... Conditions, typename... Fields>
  bool selects(match::All<Conditions...>, const Frame<Fields...>& frame)
  {
    return (selects(Conditions{}, frame) && ...);
  }

  template<typename... Fields>
  bool selects(match::Always, const Frame<Fields...>&)
  {
    return true;
  }
  // ==============
}
