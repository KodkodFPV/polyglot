#pragma once

#include <cstddef>
#include <type_traits>
#include <utility>
#include <algorithm>
#include <array>
#include <tuple>

#include <polyglot/schema/traits/position.hpp>

#include "output.hpp"
#include "size.hpp"


namespace polyglot
{
  namespace detail
  {
    // The arguments of one set(). It only refers to them.
    template<auto Id, typename... Values>
    struct given_field
    {
      static constexpr auto id = Id;

      std::tuple<Values...> values;
    };

    template<typename T>
    inline constexpr bool is_given_field = false;

    template<auto Id, typename... Values>
    inline constexpr bool is_given_field<given_field<Id, Values...>> = true;

    // Checks the arguments that give the fields of the containers.
    template<typename... Given, typename... Containers>
    consteval void validate_given(std::type_identity<Containers>...)
    {
      static_assert((is_given_field<std::remove_cvref_t<Given>> && ...), "writer: fields are given as set<Id>(value)");
      static_assert((!std::is_lvalue_reference_v<Given> && ...), "writer: the result of set must be passed on directly, because it refers to its values");

      auto is_declared = []<auto Id>() { return ((traits::position_id<Id, Containers> != traits::npos) || ...); };
      static_assert((is_declared.template operator()<std::remove_cvref_t<Given>::id>() && ...), "writer: no field has this ID");
    }

    // Returns the position of the argument that gives this field.
    template<typename Field, typename... Given>
    consteval std::size_t find_given()
    {
      constexpr std::array<bool, sizeof...(Given)> found{traits::detail::is_same_id<Field::id, Given::id>()...};
      static_assert(std::ranges::count(found, true) == 1, "writer: every field must be set exactly once");

      return traits::find_position(found);
    }

    // Writes one field with the argument that gives it.
    template<typename Field, typename... Given>
    void write_field(output& result, const Field&, Given&... given)
    {
      using element_type = typename Field::element_type;

      auto& field = std::get<find_given<Field, Given...>()>(std::tie(given...));
      std::apply([&]<typename... Values>(Values&&... values) { write_element(result, typename element_type::size_policy_type{}, element_type{}, std::forward<Values>(values)...); }, std::move(field.values));
    }
  }

  // Names a field and gives its value. Pass the result on directly: it refers to the value.
  template<auto Id, typename... Values>
    requires (sizeof...(Values) > 0)
  [[nodiscard]] constexpr detail::given_field<Id, Values&&...> set(Values&&... values)
  {
    return {std::forward_as_tuple(std::forward<Values>(values)...)};
  }
}
