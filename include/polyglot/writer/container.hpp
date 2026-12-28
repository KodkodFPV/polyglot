#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <concepts>
#include <ranges>
#include <string_view>
#include <span>
#include <optional>
#include <functional>
#include <tuple>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>

#include <polyglot/schema/policy/size.hpp>
#include <polyglot/schema/policy/split.hpp>

#include <polyglot/schema/check/wire_size.hpp>

#include <polyglot/schema/traits/identity.hpp>
#include <polyglot/schema/traits/position.hpp>
#include <polyglot/schema/traits/split_policy.hpp>

#include "given.hpp"
#include "output.hpp"
#include "size_policy.hpp"


namespace polyglot
{
  namespace detail
  {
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

    // Writes one position of a container, and returns whether it holds an element. An omitted one holds no bytes, not even those of its size policy.
    template<typename SplitPolicy, typename Element, std::size_t Width, typename Quote, typename First, typename... Rest>
    bool write_position(output& result, First&& first, Rest&&... rest)
    {
      using size_policy_type = typename Element::size_policy_type;

      static_assert(traits::is_tuple<Element> || sizeof...(Rest) == 0, "writer: only a tuple takes several arguments");
      static_assert(std::is_void_v<Quote> || has_quote<size_policy_type, Quote>, "writer: the size policy of the element does not have these quotes");

      if constexpr (is_optional<std::remove_cvref_t<First>> && sizeof...(Rest) == 0)
      {
        static_assert(traits::is_split_policy_delimited<SplitPolicy>, "writer: only a position of a delimited container can be omitted");

        if constexpr (!std::same_as<std::remove_cvref_t<First>, std::nullopt_t>)
          if (first)
            return write_position<SplitPolicy, Element, Width, Quote>(result, *std::forward<First>(first));

        return false;
      }
      else
      {
        // The named quotes stand in place of the size policy.
        using policy_type = std::conditional_t<std::is_void_v<Quote>, size_policy_type, Quote>;

        const auto start = result.position();
        write_element<Width>(result, policy_type{}, Element{}, std::forward<First>(first), std::forward<Rest>(rest)...);

        // The element must use every byte of its slot.
        if constexpr (traits::is_split_policy_fixed<SplitPolicy>)
          if (result.position() - start != Width)
            result.fail(err::id::field_invalid_size);

        return true;
      }
    }

    // Writes one field of a container with the argument that gives it, and returns whether it was not omitted.
    template<typename SplitPolicy, typename Field, std::size_t Width, typename... Given>
    bool write_field(output& result, Given&... given)
    {
      constexpr auto position = find_given<Field, Given...>();
      static_assert(position != traits::npos, "writer: every field must be set exactly once");

      using given_type = std::tuple_element_t<position, std::tuple<Given...>>;
      static_assert(given_type::holds_value, "writer: only a field that the message sets is given without a value");

      return std::apply([&]<typename... Values>(Values&&... values) { return write_position<SplitPolicy, typename Field::element_type, Width, typename given_type::quote_type>(result, std::forward<Values>(values)...); }, std::move(std::get<position>(std::tie(given...)).values));
    }

    // Writes what stands before a position that is not the first one.
    template<typename SplitPolicy>
    void write_separator(output& result)
    {
      if constexpr (traits::is_split_policy_delimited<SplitPolicy>)
        result.copy(SplitPolicy::sequence);
    }

    template<typename Element>
    inline constexpr bool is_text_value = false;

    template<typename SizePolicy, typename Codec>
    inline constexpr bool is_text_value<value<std::string_view, SizePolicy, Codec>> = true;

    // The element that writes a content of this width. A value fills the width as if its size were fixed, if its codec can write that many bytes.
    template<typename Element, std::size_t Width>
    struct sized
    {
      using type = Element;
    };

    template<typename T, typename SizePolicy, typename Codec, std::size_t Width>
      requires (Width != check::unbounded) && requires { typename value<T, size::fixed<Width>, Codec>; }
    struct sized<value<T, SizePolicy, Codec>, Width>
    {
      using type = value<T, size::fixed<Width>, Codec>;
    };

    // Each write_content() overload writes what stands between the prefix or the markers of an element.
    // Width is the exact width of this content if the schema fixes it, or unbounded.
    template<std::size_t Width, typename Element, typename Value>
      requires (!concepts::is_divided<Element>)
    void write_content(output& result, const Element&, Value&& value)
    {
      // Unqualified, the call would also find a function of the application, in the namespace of the value.
      const auto converted = detail::convert<typename Element::value_type>(std::forward<Value>(value));
      if (!converted)
        return result.fail(converted.error());

      // In quotes with an escape, a known width is filled only behind the escapes, because they are content.
      if constexpr (is_text_value<Element>)
        if (result.has_escape())
        {
          using open_type = polyglot::value<std::string_view, size::to_region_end, typename Element::codec_type>;

          const auto start = result.position();
          result.write([&](std::span<std::uint8_t> room) { return open_type::encode(*converted, room); });
          result.escape(start);

          if constexpr (Width != check::unbounded)
            result.fill(start, Width);

          return;
        }

      result.write([&](std::span<std::uint8_t> room) { return sized<Element, Width>::type::encode(*converted, room); });
    }

    // The exact width of the position at Index in a content of this size, or unbounded.
    template<typename SplitPolicy, std::size_t Index, typename... Fields>
    consteval std::size_t position_width(std::size_t content)
    {
      // An only position has no separator beside it.
      if constexpr (traits::is_split_policy_delimited<SplitPolicy> && sizeof...(Fields) == 1)
        return content;
      else
        return check::member_width<SplitPolicy, Index, Fields...>(content);
    }

    template<std::size_t Width, typename SizePolicy, typename SplitPolicy, typename... Fields, typename... Given>
    void write_content(output& result, const tuple<SizePolicy, SplitPolicy, Fields...>&, Given&&... given)
    {
      validate_given<Given...>(std::type_identity<tuple<SizePolicy, SplitPolicy, Fields...>>{});

      auto write = [&]<std::size_t Index>()
      {
        if constexpr (Index > 0)
          write_separator<SplitPolicy>(result);

        using field_type = std::tuple_element_t<Index, std::tuple<Fields...>>;
        const bool holds_element = write_field<SplitPolicy, field_type, position_width<SplitPolicy, Index, Fields...>(Width)>(result, given...);

        // Empty content has no positions at all.
        if (sizeof...(Fields) == 1 && !holds_element)
          result.fail(err::id::container_invalid_count);
      };

      [&]<std::size_t... I>(std::index_sequence<I...>) { (write.template operator()<I>(), ...); }(std::index_sequence_for<Fields...>{});
    }

    // The exact width of every element of a list with a content of this size, or unbounded. Without slots, only a sole element can have one.
    template<typename List>
    consteval std::size_t element_width(std::size_t content)
    {
      if constexpr (traits::is_split_policy_fixed<typename List::split_policy_type> || List::max_num == 1)
        return position_width<typename List::split_policy_type, 0, typename List::element_type>(content);
      else
        return check::unbounded;
    }
  }

  // Appends the elements of a list, each behind the one before.
  // Width is the exact width of an element, or unbounded. It is not the default only for a sole element whose list gets its size from the container around it.
  template<typename List, std::size_t Width = detail::element_width<List>(check::content_width<typename List::size_policy_type>(check::unbounded))>
  class list_builder
  {
  public:
    explicit list_builder(detail::output& output)
      : m_output{output}
    {

    }

    list_builder(const list_builder&) = delete;
    list_builder& operator=(const list_builder&) = delete;

    // Takes the same arguments as set.
    template<typename Quote = void, typename... Values>
      requires (sizeof...(Values) > 0)
    void append(Values&&... values)
    {
      ++m_count;

      // The list has too many elements, and the frame will not be used.
      if (m_count > List::max_num)
        return;

      if (m_count > 1)
        detail::write_separator<split_policy_type>(m_output);

      m_is_omitted = !detail::write_position<split_policy_type, typename List::element_type, Width, Quote>(m_output, std::forward<Values>(values)...);
    }

    // The number of appended elements, including omitted ones.
    std::size_t size() const
    {
      return m_count;
    }

    // Can the list end here? Empty content has no positions, so an only element must not be omitted.
    bool is_valid() const
    {
      return m_count >= List::min_num && m_count <= List::max_num && !(m_count == 1 && m_is_omitted);
    }

  private:
    using split_policy_type = typename List::split_policy_type;

  private:
    detail::output& m_output;
    std::size_t     m_count      = 0;
    bool            m_is_omitted = false; // The last element
  };

  namespace detail
  {
    template<std::size_t Width, typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy, typename Source>
    void write_content(output& result, const list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>&, Source&& source)
    {
      using list_type = list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>;
      using builder_type = list_builder<list_type, element_width<list_type>(Width)>;

      builder_type builder{result};
      if constexpr (std::invocable<Source&, builder_type&>)
        static_cast<void>(std::invoke(source, builder));
      else
      {
        static_assert(std::ranges::input_range<Source>, "writer: a list takes a range, or a function that accepts its list_builder");
        static_assert(!(std::is_array_v<std::remove_reference_t<Source>> && std::convertible_to<Source, std::string_view>), "writer: a string literal is no list, because it ends with a zero");

        for (auto&& element : source)
        {
          builder.append(std::forward<decltype(element)>(element));

          // One element too many is enough to know that the range does not fit.
          if (builder.size() > MaxNum)
            break;
        }
      }

      if (!builder.is_valid())
        result.fail(err::id::container_invalid_count);
    }
  }
}
