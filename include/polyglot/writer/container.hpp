#pragma once

#include <cstddef>
#include <type_traits>
#include <utility>
#include <concepts>
#include <algorithm>
#include <ranges>
#include <array>
#include <optional>
#include <functional>
#include <tuple>

#include <polyglot/error.hpp>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/contents.hpp>

#include <polyglot/schema/policy/size.hpp>
#include <polyglot/schema/policy/split.hpp>

#include <polyglot/schema/check/wire_size.hpp>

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
      static constexpr auto id          = Id;
      static constexpr bool holds_value = sizeof...(Values) > 0;

      using quote_type = Quote;

      std::tuple<Values...> values;
    };

    template<typename T>
    inline constexpr bool is_given_field = false;

    template<auto Id, typename Quote, typename... Values>
    inline constexpr bool is_given_field<given_field<Id, Quote, Values...>> = true;

    template<auto Id, typename... Containers>
    inline constexpr bool is_declared = ((traits::position_id<Id, Containers> != traits::npos) || ...);

    // Checks the arguments that give the fields of the containers.
    template<typename... Given, typename... Containers>
    consteval void validate_given(std::type_identity<Containers>...)
    {
      static_assert((is_given_field<std::remove_cvref_t<Given>> && ...), "writer: fields are given as set<Id>(value)");
      static_assert((!std::is_lvalue_reference_v<Given> && ...), "writer: the result of set must be passed on directly, because it refers to its values");
      static_assert((is_declared<std::remove_cvref_t<Given>::id, Containers...> && ...), "writer: no field has this ID");
    }

    // Returns the position of the argument that names this field, or npos.
    template<typename Field, typename... Given>
    consteval std::size_t find_given()
    {
      constexpr std::array<bool, sizeof...(Given)> found{traits::detail::is_same_id<Field::id, Given::id>()...};
      static_assert(std::ranges::count(found, true) <= 1, "writer: every field must be set exactly once");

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

    // Writes one position of a container, and returns whether it holds an element. An omitted one holds no bytes, not even those of its size policy.
    template<std::size_t Width, typename Quote, typename SplitPolicy, typename Element, typename First, typename... Rest>
    bool write_position(output& result, const SplitPolicy& split_policy, const Element& element, First&& first, Rest&&... rest)
    {
      using size_policy_type = typename Element::size_policy_type;

      static_assert(traits::is_tuple<Element> || sizeof...(Rest) == 0, "writer: only a tuple takes several arguments");
      static_assert(std::is_void_v<Quote> || has_quote<size_policy_type, Quote>, "writer: the size policy of the element does not have these quotes");

      if constexpr (is_optional<std::remove_cvref_t<First>> && sizeof...(Rest) == 0)
      {
        static_assert(traits::is_split_policy_delimited<SplitPolicy>, "writer: only a position of a delimited container can be omitted");

        if constexpr (!std::same_as<std::remove_cvref_t<First>, std::nullopt_t>)
          if (first)
            return write_position<Width, Quote>(result, split_policy, element, *std::forward<First>(first));

        return false;
      }
      else
      {
        // The named quotes stand in place of the size policy.
        using policy_type = std::conditional_t<std::is_void_v<Quote>, size_policy_type, Quote>;

        const auto start = result.position();
        write_element<Width>(result, policy_type{}, element, std::forward<First>(first), std::forward<Rest>(rest)...);

        // The element must use every byte of its slot.
        if constexpr (traits::is_split_policy_fixed<SplitPolicy>)
          if (result.position() - start != Width)
            result.fail(err::id::field_invalid_size);

        return true;
      }
    }

    // Writes one field of a container with the argument that gives it, and returns whether it was not omitted.
    template<std::size_t Width, typename SplitPolicy, typename Field, typename... Given>
    bool write_field(output& result, const SplitPolicy& split_policy, const Field&, Given&... given)
    {
      constexpr auto position = find_given<Field, Given...>();
      static_assert(position != traits::npos, "writer: every field must be set exactly once");

      using given_type = std::tuple_element_t<position, std::tuple<Given...>>;
      static_assert(given_type::holds_value, "writer: only a field that the message sets is given without a value");

      return std::apply([&]<typename... Values>(Values&&... values) { return write_position<Width, typename given_type::quote_type>(result, split_policy, typename Field::element_type{}, std::forward<Values>(values)...); }, std::move(std::get<position>(std::tie(given...)).values));
    }

    // Writes what stands before a position that is not the first one.
    template<typename SplitPolicy>
    void write_separator(output& result, const SplitPolicy&)
    {
      if constexpr (traits::is_split_policy_delimited<SplitPolicy>)
        result.copy(SplitPolicy::sequence);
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
          write_separator(result, SplitPolicy{});

        const bool holds_element = write_field<position_width<SplitPolicy, Index, Fields...>(Width)>(result, SplitPolicy{}, std::tuple_element_t<Index, std::tuple<Fields...>>{}, given...);

        // Empty content has no positions at all.
        if (sizeof...(Fields) == 1 && !holds_element)
          result.fail(err::id::container_invalid_count);
      };

      [&]<std::size_t... I>(std::index_sequence<I...>) { (write.template operator()<I>(), ...); }(std::index_sequence_for<Fields...>{});
    }

    // The fields of a message stand next to each other, like the members of an implicit tuple.
    template<typename MatchPolicy, typename... Fields, typename... Given>
    void write_message(output& result, const content<MatchPolicy, Fields...>&, Given&... given)
    {
      (write_field<check::unbounded>(result, split::implicit{}, Fields{}, given...), ...);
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

      m_output.start_element();

      if (m_count > 1)
        detail::write_separator(m_output, split_policy_type{});

      m_is_omitted = !detail::write_position<Width, Quote>(m_output, split_policy_type{}, typename List::element_type{}, std::forward<Values>(values)...);

      m_output.finish();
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

  // Names a field and gives its value, the fields of its tuple, or the source of its list. Quote names the quotes around it, one of those in the schema.
  // Without a value, it only names the quotes of a field that the message sets. Pass the result on directly: it refers to its arguments.
  template<auto Id, typename Quote = void, typename... Values>
    requires (sizeof...(Values) > 0 || !std::is_void_v<Quote>)
  [[nodiscard]] constexpr detail::given_field<Id, Quote, Values&&...> set(Values&&... values)
  {
    return {std::forward_as_tuple(std::forward<Values>(values)...)};
  }
}
