#pragma once

#include <cstddef>
#include <type_traits>
#include <concepts>
#include <array>
#include <tuple>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/contents.hpp>

#include <polyglot/schema/policy/match.hpp>
#include <polyglot/schema/policy/split.hpp>

#include <polyglot/schema/check/wire_size.hpp>

#include <polyglot/schema/traits/position.hpp>

#include "container.hpp"
#include "output.hpp"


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
  // The conditions of a message, each on another field of the header. A frame without contents has no message and no conditions.
  template<typename Message>
  struct conditions
  {
    using type = std::tuple<>;
  };

  template<auto Id, auto Value, typename... Fields>
  struct conditions<content<match::equals<Id, Value>, Fields...>>
  {
    using type = std::tuple<match::equals<Id, Value>>;
  };

  template<typename... Conditions, typename... Fields>
  struct conditions<content<match::all<Conditions...>, Fields...>>
  {
    using type = std::tuple<Conditions...>;
  };

  // Returns the position of the condition on this field, or npos.
  template<auto Id, typename... Conditions>
  consteval std::size_t find_condition(std::type_identity<std::tuple<Conditions...>>)
  {
    return traits::find_position(std::array<bool, sizeof...(Conditions)>{traits::detail::is_same_id<Id, Conditions::id>()...});
  }

  // Writes a field of the header with the value that the message requires. The callback can only name its quotes.
  template<typename Field, auto Id, auto Value, typename... Given>
  void write_key(output& result, const Field&, const match::equals<Id, Value>&, Given&...)
  {
    using element_type = typename Field::element_type;

    constexpr typename element_type::value_type value{Value};

    if constexpr (constexpr auto position = find_given<Field, Given...>(); position != traits::npos)
    {
      using given_type = std::tuple_element_t<position, std::tuple<Given...>>;
      static_assert(!given_type::holds_value, "writer: the message sets this field itself");

      write_position<check::unbounded, typename given_type::quote_type>(result, split::implicit{}, element_type{}, value);
    }
    else
      write_position<check::unbounded, void>(result, split::implicit{}, element_type{}, value);
  }
  // ==============
}
