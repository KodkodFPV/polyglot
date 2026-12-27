#pragma once

#include <type_traits>
#include <concepts>
#include <tuple>

#include <polyglot/schema/fields/contents.hpp>

#include <polyglot/schema/policy/match.hpp>

#include <polyglot/schema/traits/position.hpp>

#include "container.hpp"


namespace polyglot::detail
{
  // Can the writer write this message? A frame without contents has none, so its message is void.
  template<typename Contents, typename Message>
  inline constexpr bool has_message = false;

  template<typename... Messages, typename Message>
  inline constexpr bool has_message<contents<Messages...>, Message> = (std::same_as<Messages, Message> || ...);

  template<typename Frame, typename Message>
  consteval bool carries_message()
  {
    if constexpr (constexpr auto position = traits::position_contents<Frame>; position != traits::npos)
      return has_message<std::tuple_element_t<position, typename Frame::fields_type>, Message>;
    else
      return std::is_void_v<Message>;
  }

  // Match policies
  // The value that a message requires for a field of the header, in the type of this field.
  template<typename Frame, auto Id, auto Value>
  inline constexpr auto key_value = typename std::tuple_element_t<traits::position_id<Id, Frame>, typename Frame::fields_type>::value_type{Value};

  // Each make_keys() overload returns the fields that the policy requires, as if the callback had given them.
  template<typename Frame, auto Id, auto Value>
  auto make_keys(const match::equals<Id, Value>&)
  {
    return std::tuple{set<Id>(key_value<Frame, Id, Value>)};
  }

  template<typename Frame, typename... Conditions>
  auto make_keys(const match::all<Conditions...>&)
  {
    return std::tuple_cat(make_keys<Frame>(Conditions{})...);
  }

  template<typename Frame>
  auto make_keys(const match::always&)
  {
    return std::tuple{};
  }

  // Is the argument one of these fields?
  template<typename Given, typename Keys>
  inline constexpr bool gives_key = false;

  template<typename Given, typename... Keys>
  inline constexpr bool gives_key<Given, std::tuple<Keys...>> = (traits::detail::is_same_id<Given::id, Keys::id>() || ...);
  // ==============
}
