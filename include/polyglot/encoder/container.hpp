#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <concepts>
#include <string_view>
#include <span>
#include <optional>
#include <tuple>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>

#include <polyglot/schema/policy/size.hpp>
#include <polyglot/schema/policy/split.hpp>

#include <polyglot/schema/traits/identity.hpp>
#include <polyglot/schema/traits/position.hpp>
#include <polyglot/schema/traits/size_policy.hpp>
#include <polyglot/schema/traits/split_policy.hpp>

#include "given.hpp"
#include "output.hpp"
#include "size_policy.hpp"


namespace polyglot
{
  namespace detail
  {
    //! Can the value be missing?
    template<typename T>
    inline constexpr bool is_omittable = std::same_as<T, std::nullopt_t>;

    //! True for every std::optional.
    template<typename T>
    inline constexpr bool is_omittable<std::optional<T>> = true;

    //! Is the value missing? This only reads it.
    template<typename T>
    bool is_omitted(T&& value)
    {
      using value_type = std::remove_cvref_t<T>;

      if constexpr (std::same_as<value_type, std::nullopt_t>)
        return true;
      else if constexpr (is_omittable<value_type>)
        return !value || detail::is_omitted(*value); // Unqualified, the call would also find a function of the application.
      else
        return false;
    }

    //! Does the size policy list the quote?
    template<typename SizePolicy, typename Quote>
    inline constexpr bool has_quote = false;

    //! Searches the quotes of a size::quoted.
    template<typename... Quotes, typename Quote>
    inline constexpr bool has_quote<size::quoted<Quotes...>, Quote> = (std::same_as<Quotes, Quote> || ...);

    //! Searches the quotes of a size::quotable.
    template<typename... Quotes, typename Quote>
    inline constexpr bool has_quote<size::quotable<Quotes...>, Quote> = (std::same_as<Quotes, Quote> || ...);

    //! Writes one position of a container, and returns whether it holds an element. An omitted one holds no bytes, not even those of its size policy.
    template<typename SplitPolicy, typename Element, typename Quote, typename First, typename... Rest>
    bool write_position(output& result, First&& first, Rest&&... rest)
    {
      using size_policy_type = typename Element::size_policy_type;

      static_assert(traits::is_tuple<Element> || sizeof...(Rest) == 0, "encoder: only a tuple takes several arguments");
      static_assert(std::is_void_v<Quote> || has_quote<size_policy_type, Quote>, "encoder: the size policy of the element does not have these quotes");

      if constexpr (is_omittable<std::remove_cvref_t<First>> && sizeof...(Rest) == 0)
      {
        static_assert(traits::is_split_policy_delimited<SplitPolicy>, "encoder: only a position of a delimited container can be omitted");

        if constexpr (!std::same_as<std::remove_cvref_t<First>, std::nullopt_t>)
          if (first)
            return write_position<SplitPolicy, Element, Quote>(result, *std::forward<First>(first));

        return false;
      }
      else
      {
        // The named quotes stand in place of the size policy.
        using policy_type = std::conditional_t<std::is_void_v<Quote>, size_policy_type, Quote>;

        write_element(result, policy_type{}, Element{}, std::forward<First>(first), std::forward<Rest>(rest)...);

        return true;
      }
    }

    //! Returns the argument that gives this field.
    template<typename Field, typename... Given>
    auto& get_given(Given&... given)
    {
      constexpr auto position = find_given<Field, Given...>();
      static_assert(position != traits::npos, "encoder: every field must be set exactly once");

      using given_type = std::tuple_element_t<position, std::tuple<Given...>>;
      static_assert(given_type::holds_value, "encoder: only a field that the message sets is given without a value");

      return std::get<position>(std::tie(given...));
    }

    //! Writes one field of a container with the argument that gives it, and returns whether it was not omitted.
    template<typename SplitPolicy, typename Field, typename... Given>
    bool write_field(output& result, Given&... given)
    {
      auto& source = get_given<Field>(given...);
      using quote_type = typename std::remove_reference_t<decltype(source)>::quote_type;

      return std::apply([&]<typename... Values>(Values&&... values) { return write_position<SplitPolicy, typename Field::element_type, quote_type>(result, std::forward<Values>(values)...); }, std::move(source.values));
    }

    //! Writes what stands before a position that is not the first one.
    template<typename SplitPolicy>
    void write_separator(output& result)
    {
      if constexpr (traits::is_split_policy_delimited<SplitPolicy>)
        result.copy(SplitPolicy::sequence);
    }

    //! Is the element a text?
    template<typename Element>
    inline constexpr bool is_text_value = false;

    //! True for every value with a std::string_view.
    template<typename SizePolicy, typename Codec>
    inline constexpr bool is_text_value<value<std::string_view, SizePolicy, Codec>> = true;

    // Each write_content() overload writes what stands between the prefix or the markers of an element.

    //! Writes the value of an element without members.
    template<typename Element, typename Value>
      requires (!concepts::is_divided<Element>)
    void write_content(output& result, const Element&, Value&& value)
    {
      // Unqualified, the call would also find a function of the application, in the namespace of the value.
      const auto converted = detail::convert<typename Element::value_type>(std::forward<Value>(value));
      if (!converted)
        return result.fail(converted.error());

      // In quotes with an escape, a fixed size is filled only behind the escapes, because they are content.
      if constexpr (is_text_value<Element>)
        if (result.has_escape())
        {
          using open_type = polyglot::value<std::string_view, size::implicit, typename Element::codec_type>;

          const auto start = result.position();
          result.write([&](std::span<std::uint8_t> room) { return open_type::encode(*converted, room); });
          result.escape(start);

          if constexpr (traits::is_size_policy_fixed<typename Element::size_policy_type>)
            result.fill(start, Element::size_policy_type::size);

          return;
        }

      result.write([&](std::span<std::uint8_t> room) { return Element::encode(*converted, room); });
    }

    //! Writes the members of a tuple, with the separators between them. Omitted optional fields at the end get none.
    template<typename SizePolicy, typename SplitPolicy, typename... Fields, typename... Given>
    void write_content(output& result, const tuple<SizePolicy, SplitPolicy, Fields...>&, Given&&... given)
    {
      validate_given<Given...>(std::type_identity<tuple<SizePolicy, SplitPolicy, Fields...>>{});

      const auto start = result.position();
      std::size_t owed = 0; // Separators that are written only when a field behind them is.

      auto write = [&]<std::size_t Index>()
      {
        using field_type = std::tuple_element_t<Index, std::tuple<Fields...>>;

        if constexpr (Index > 0)
          ++owed;

        if constexpr (concepts::is_optional<field_type>)
          if (std::apply([](auto&... values) { return (detail::is_omitted(values) && ...); }, get_given<field_type>(given...).values))
            return;

        for (; owed > 0; --owed)
          write_separator<SplitPolicy>(result);

        const bool holds_element = write_field<SplitPolicy, field_type>(result, given...);

        // Empty content has no positions at all.
        if (sizeof...(Fields) == 1 && !holds_element)
          result.fail(err::id::container_invalid_count);
      };

      [&]<std::size_t... I>(std::index_sequence<I...>) { (write.template operator()<I>(), ...); }(std::index_sequence_for<Fields...>{});

      // Without any bytes, the decoder would miss the first field.
      if constexpr (traits::required_count<Fields...> == 1 && sizeof...(Fields) > 1)
        if (result.position() == start)
          write_separator<SplitPolicy>(result);
    }
  }
}
