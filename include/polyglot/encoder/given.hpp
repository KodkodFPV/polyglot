#pragma once

#include <cstddef>
#include <limits>
#include <type_traits>
#include <utility>
#include <concepts>
#include <algorithm>
#include <array>
#include <expected>
#include <tuple>

#include <polyglot/error.hpp>

#include <polyglot/schema/traits/position.hpp>


namespace polyglot
{
  //! @addtogroup calls
  //! @{

  namespace detail
  {
    //! The arguments of one set(). It only refers to them. Without named quotes, Quote is void.
    template<auto Id, typename Quote, typename... Values>
    struct given_field
    {
      static constexpr auto id          = Id;
      static constexpr bool holds_value = sizeof...(Values) > 0;

      using quote_type = Quote;

      std::tuple<Values...> values;
    };

    //! Is the type a result of set()?
    template<typename T>
    inline constexpr bool is_given_field = false;

    //! True for every given_field.
    template<auto Id, typename Quote, typename... Values>
    inline constexpr bool is_given_field<given_field<Id, Quote, Values...>> = true;

    //! Does one of the containers have a field with this ID?
    template<auto Id, typename... Containers>
    inline constexpr bool is_declared = ((traits::position_id<Id, Containers> != traits::npos) || ...);

    //! Checks the arguments that give the fields of the containers.
    template<typename... Given, typename... Containers>
    consteval void validate_given(std::type_identity<Containers>...)
    {
      static_assert((is_given_field<std::remove_cvref_t<Given>> && ...), "encoder: fields are given as set<Id>(value)");
      static_assert((!std::is_lvalue_reference_v<Given> && ...), "encoder: the result of set must be passed on directly, because it refers to its values");
      static_assert((is_declared<std::remove_cvref_t<Given>::id, Containers...> && ...), "encoder: no field has this ID");
    }

    //! Returns the position of the argument that names this field, or npos.
    template<typename Field, typename... Given>
    consteval std::size_t find_given()
    {
      constexpr std::array<bool, sizeof...(Given)> found{traits::detail::is_same_id<Field::id, Given::id>()...};
      static_assert(std::ranges::count(found, true) <= 1, "encoder: every field must be set exactly once");

      return traits::find_position(found);
    }

    //! Integers and characters. A bool is a state and not a number.
    template<typename T>
    concept number = std::integral<T> && !std::same_as<T, bool>;

    //! Does the type convert to the value without narrowing?
    template<typename T, typename Value>
    concept converts_without_narrowing = std::convertible_to<T, Value> && requires(T&& value) { Value{std::forward<T>(value)}; };

    //! A number may have another type than the field, because its value can be tested.
    template<typename Value, typename T>
    std::expected<Value, err::id> convert(T&& value)
    {
      if constexpr (number<Value> && number<std::remove_cvref_t<T>>)
      {
        using limits = std::numeric_limits<Value>;

        // The plus turns a character into an integer, which std::cmp_less needs.
        if (std::cmp_less(+value, +limits::min()) || std::cmp_greater(+value, +limits::max()))
          return std::unexpected(err::id::codec_value_out_of_range);

        return static_cast<Value>(value);
      }
      else
      {
        static_assert(converts_without_narrowing<T, Value>, "encoder: value must convert to the type of its field without narrowing");

        return Value(std::forward<T>(value));
      }
    }
  }

  /**
   * Gives the value of one field to frame_builder::fill(), to list_builder::append(), or to the set of the tuple around it.
   *
   * - `set<1>(42)` gives a single value.
   * - `set<2>(set<3>(1), set<4>(2))` gives the members of a tuple, in any order.
   * - `set<5>(std::array{1, 2})` gives the elements of a list. A function that takes its list_builder can append them as well.
   * - `set<6>(std::nullopt)` omits a position between separators or a polyglot::optional field, and so does an empty `std::optional`.
   * - `set<7, double_quote>()` only names the quotes of a field that the message sets.
   *
   * @tparam Id     The ID of the field.
   * @tparam Quote  The quotes around the field, one of those in its size policy. Leave it out for a field without quotes.
   *
   * @param values  The value, the members, or the source of the elements. They must live until the fill() or append() that gets them returns.
   *
   * @return An object that refers to the values. Pass it on directly, and do not store it.
   */
  template<auto Id, typename Quote = void, typename... Values>
  [[nodiscard]] constexpr detail::given_field<Id, Quote, Values&&...> set(Values&&... values)
  {
    static_assert(sizeof...(Values) > 0 || !std::is_void_v<Quote>, "encoder: set needs a value, or the quotes of a field that the message sets");

    return {std::forward_as_tuple(std::forward<Values>(values)...)};
  }

  //! @}
}
