#pragma once

#include <cstddef>
#include <type_traits>
#include <utility>
#include <concepts>
#include <algorithm>
#include <array>
#include <optional>
#include <tuple>

#include <polyglot/schema/fields/containers.hpp>

#include <polyglot/schema/policy/size.hpp>
#include <polyglot/schema/policy/split.hpp>

#include <polyglot/schema/traits/identity.hpp>
#include <polyglot/schema/traits/position.hpp>
#include <polyglot/schema/traits/split_policy.hpp>

#include "output.hpp"
#include "size.hpp"


namespace polyglot
{
  namespace detail
  {
    // The arguments of one set(). It only refers to them. Without named quotes, Quote is void.
    template<auto Id, typename Quote, typename... Values>
    struct given_field
    {
      static constexpr auto id = Id;

      using quote_type = Quote;

      std::tuple<Values...> values;
    };

    template<typename T>
    inline constexpr bool is_given_field = false;

    template<auto Id, typename Quote, typename... Values>
    inline constexpr bool is_given_field<given_field<Id, Quote, Values...>> = true;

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

    template<typename T>
    inline constexpr bool is_optional = std::same_as<T, std::nullopt_t>;

    template<typename T>
    inline constexpr bool is_optional<std::optional<T>> = true;

    template<typename SizePolicy, typename Quote>
    inline constexpr bool has_quote = false;

    template<typename... Quotes, typename Quote>
    inline constexpr bool has_quote<size::quoted<Quotes...>, Quote> = (std::same_as<Quotes, Quote> || ...);

    template<typename... Quotes, typename Quote>
    inline constexpr bool has_quote<size::quotable<Quotes...>, Quote> = (std::same_as<Quotes, Quote> || ...);

    // Writes one position of a container. An omitted one holds no bytes, not even those of its size policy.
    template<typename Quote, typename SplitPolicy, typename Element, typename First, typename... Rest>
    void write_position(output& result, const SplitPolicy& split_policy, const Element& element, First&& first, Rest&&... rest)
    {
      static_assert(traits::is_tuple<Element> || sizeof...(Rest) == 0, "writer: only a tuple takes several arguments");

      if constexpr (is_optional<std::remove_cvref_t<First>> && sizeof...(Rest) == 0)
      {
        static_assert(traits::is_split_policy_delimited<SplitPolicy>, "writer: only a position of a delimited container can be omitted");

        if constexpr (!std::same_as<std::remove_cvref_t<First>, std::nullopt_t>)
          if (first)
            write_position<Quote>(result, split_policy, element, *std::forward<First>(first));
      }
      else if constexpr (!std::is_void_v<Quote>)
      {
        static_assert(has_quote<typename Element::size_policy_type, Quote>, "writer: the size policy of the element does not have these quotes");

        write_element(result, Quote{}, element, std::forward<First>(first), std::forward<Rest>(rest)...);
      }
      else
        write_element(result, typename Element::size_policy_type{}, element, std::forward<First>(first), std::forward<Rest>(rest)...);
    }

    // Writes one field of a container with the argument that gives it.
    template<typename SplitPolicy, typename Field, typename... Given>
    void write_field(output& result, const SplitPolicy& split_policy, const Field&, Given&... given)
    {
      auto& field = std::get<find_given<Field, Given...>()>(std::tie(given...));
      using quote_type = typename std::remove_cvref_t<decltype(field)>::quote_type;

      std::apply([&]<typename... Values>(Values&&... values) { write_position<quote_type>(result, split_policy, typename Field::element_type{}, std::forward<Values>(values)...); }, std::move(field.values));
    }

    // Writes what stands before a position that is not the first one.
    template<typename SplitPolicy>
    void write_separator(output& result, const SplitPolicy&)
    {
      if constexpr (traits::is_split_policy_delimited<SplitPolicy>)
        result.copy(SplitPolicy::sequence);
    }

    template<typename SizePolicy, typename SplitPolicy, typename... Fields, typename... Given>
    void write_content(output& result, const tuple<SizePolicy, SplitPolicy, Fields...>&, Given&&... given)
    {
      validate_given<Given...>(std::type_identity<tuple<SizePolicy, SplitPolicy, Fields...>>{});

      auto write = [&]<std::size_t Index>()
      {
        if constexpr (Index > 0)
          write_separator(result, SplitPolicy{});

        write_field(result, SplitPolicy{}, std::tuple_element_t<Index, std::tuple<Fields...>>{}, given...);
      };

      [&]<std::size_t... I>(std::index_sequence<I...>) { (write.template operator()<I>(), ...); }(std::index_sequence_for<Fields...>{});
    }
  }

  // Names a field and gives its value, or the fields of its tuple. Quote names the quotes around it, one of those in the schema.
  // Pass the result on directly: it refers to its arguments.
  template<auto Id, typename Quote = void, typename... Values>
    requires (sizeof...(Values) > 0)
  [[nodiscard]] constexpr detail::given_field<Id, Quote, Values&&...> set(Values&&... values)
  {
    return {std::forward_as_tuple(std::forward<Values>(values)...)};
  }
}
