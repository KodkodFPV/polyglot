#pragma once

#include <cstddef>
#include <limits>
#include <type_traits>
#include <utility>
#include <algorithm>
#include <array>
#include <tuple>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>

#include <polyglot/schema/policy/size.hpp>
#include <polyglot/schema/policy/split.hpp>

#include <polyglot/schema/traits/identity.hpp>
#include <polyglot/schema/traits/size_policy.hpp>
#include <polyglot/schema/traits/split_policy.hpp>


namespace polyglot::traits
{
  inline constexpr std::size_t unbounded = std::numeric_limits<std::size_t>::max();

  // The wire sizes an element can have, as far as the schema alone establishes them.
  struct wire_size
  {
    std::size_t minimum = 0;
    std::size_t maximum = unbounded;
    bool        exact   = false; // The size policy itself states the width.
  };

  namespace detail
  {
    // Saturating arithmetic
    consteval std::size_t add(std::size_t first, std::size_t second)
    {
      return first > unbounded - second ? unbounded : first + second;
    }

    consteval std::size_t multiply(std::size_t first, std::size_t second)
    {
      return second != 0 && first > unbounded / second ? unbounded : first * second;
    }

    // The wire size of two neighbors together.
    consteval wire_size join(wire_size first, wire_size second)
    {
      return {add(first.minimum, second.minimum), add(first.maximum, second.maximum), first.exact && second.exact};
    }

    // The most bytes both markers of an optional enclosure can add to an element.
    template<typename Split>
    inline constexpr std::size_t enclosure_size = 0;

    template<typename Split, typename... Quotes>
    inline constexpr std::size_t enclosure_size<split::quoted<Split, Quotes...>> = std::max({Quotes::open.size() + Quotes::close.size()...});
  }

  // The bytes both markers of an enclosure add to its interior.
  constexpr std::size_t marker_width(const size::active_quote& quote)
  {
    return quote.open.size() + quote.close.size();
  }

  // The bytes the size policy adds to the content. The markers of an element with several quotes, or without a mandatory one, vary.
  template<typename Policy>
  consteval wire_size overhead_size()
  {
    if constexpr (is_size_policy_dynamic<Policy>)
      return {Policy::payload_size_field_size, Policy::payload_size_field_size};
    else if constexpr (is_size_policy_terminated<Policy>)
      return {Policy::terminator_size, Policy::terminator_size};
    else if constexpr (is_size_policy_quoted<Policy> || is_size_policy_quotable<Policy>)
    {
      const auto [smallest, largest] = std::ranges::minmax(Policy::quotes, {}, marker_width);
      return {is_size_policy_quoted<Policy> ? marker_width(smallest) : 0, marker_width(largest)};
    }
    else
      return {0, 0};
  }

  // The largest size a codec can state in N bytes. Without max_value, only the codec's type limits it.
  template<std::size_t N, typename Codec>
  consteval std::size_t size_limit()
  {
    using value_type = typename Codec::value_type;

    value_type limit = std::numeric_limits<value_type>::max();
    if constexpr (requires { typename std::integral_constant<value_type, Codec::max_value(N)>; })
      limit = Codec::max_value(N);

    return std::in_range<std::size_t>(limit) ? static_cast<std::size_t>(limit) : unbounded;
  }

  template<typename Split, typename Element>
  consteval wire_size measure_element();

  // The width of contents depends on the received message, even if all its messages have the same one.
  template<typename Split, typename Element>
    requires is_contents<Element>
  consteval wire_size measure_element()
  {
    return {};
  }

  // The content an element allows between its own prefix or terminator: size() is the range of widths,
  // and accepts() tells whether one particular width is possible.
  template<typename Element>
  struct content_size;

  template<auto Id, typename Element>
  struct content_size<field<Id, Element>> : content_size<Element> {};

  template<typename Policy>
  struct content_size<bytes<Policy>>
  {
    static consteval wire_size size() { return {}; }
    static consteval bool accepts(std::size_t) { return true; }
  };

  template<typename T, typename Policy, typename Codec>
  struct content_size<value<T, Policy, Codec>>
  {
    static consteval wire_size size()
    {
      // A codec only answers for one width at a time. Ending the search early understates the minimum, which is safe.
      std::size_t minimum = 0;
      while (minimum < 128 && !accepts(minimum))
        ++minimum;

      return {minimum, unbounded};
    }

    static consteval bool accepts(std::size_t width)
    {
      if constexpr (requires { typename std::bool_constant<Codec::accepts_size(std::size_t{1})>; })
        return Codec::accepts_size(width);
      else
        return true;
    }
  };

  template<typename T, typename Policy, typename... Cases>
  struct content_size<enumeration<T, Policy, Cases...>>
  {
    static consteval wire_size size() { return {std::min({Cases::sequence.size()...}), std::max({Cases::sequence.size()...})}; }
    static consteval bool accepts(std::size_t width) { return ((Cases::sequence.size() == width) || ...); }
  };

  template<typename Policy, typename Split, typename... Fields>
  struct content_size<tuple<Policy, Split, Fields...>>
  {
    static consteval wire_size size()
    {
      using base_type = unquoted_split_policy_t<Split>;

      constexpr auto count = sizeof...(Fields);

      if constexpr (is_split_policy_fixed<base_type>)
        return {detail::multiply(count, base_type::size), detail::multiply(count, base_type::size)};
      else
      {
        wire_size total{0, 0};
        ((total.minimum = detail::add(total.minimum, measure_element<Split, Fields>().minimum), total.maximum = detail::add(total.maximum, measure_element<Split, Fields>().maximum)), ...);

        if constexpr (is_split_policy_delimited<base_type>)
        {
          constexpr auto separators = detail::multiply(count - 1, base_type::sequence.size());

          // Any position can be omitted except a single one, because empty content has no positions.
          total.minimum = count == 1 ? std::max<std::size_t>(1, total.minimum) : separators;
          total.maximum = detail::add(total.maximum, separators);
        }

        return total;
      }
    }

    static consteval bool accepts(std::size_t width) { return size().minimum <= width && width <= size().maximum; }
  };

  template<typename Element, std::size_t Min, std::size_t Max, typename Policy, typename Split>
  struct content_size<list<Element, Min, Max, Policy, Split>>
  {
    static consteval wire_size size()
    {
      using base_type = unquoted_split_policy_t<Split>;

      if constexpr (is_split_policy_fixed<base_type>)
        return {detail::multiply(Min, base_type::size), detail::multiply(Max, base_type::size)};
      else
      {
        constexpr auto child = measure_element<Split, Element>();

        if constexpr (is_split_policy_delimited<base_type>)
          return {Min == 0 ? 0 : std::max<std::size_t>(1, detail::multiply(Min - 1, base_type::sequence.size())), detail::add(detail::multiply(Max, child.maximum), detail::multiply(Max - 1, base_type::sequence.size()))};
        else
          return {detail::multiply(Min, child.minimum), detail::multiply(Max, child.maximum)};
      }
    }

    static consteval bool accepts(std::size_t width)
    {
      using base_type = unquoted_split_policy_t<Split>;

      constexpr auto child = measure_element<Split, Element>();

      // Slots and elements of a known width leave no partial position.
      std::size_t position = 1;
      if constexpr (is_split_policy_fixed<base_type>)
        position = base_type::size;
      else if constexpr (is_split_policy_implicit<base_type> && child.exact)
        position = child.minimum;

      return size().minimum <= width && width <= size().maximum && width % position == 0;
    }
  };

  // Every wire size of one element placed by the split policy, including an optional enclosure.
  template<typename Split, typename Element>
  consteval wire_size measure_element()
  {
    using policy_type = typename Element::size_policy_type;

    constexpr auto enclosure = detail::enclosure_size<Split>;

    if constexpr (is_size_policy_fixed<policy_type>)
      return {policy_type::size, detail::add(policy_type::size, enclosure), enclosure == 0};
    else
    {
      constexpr auto content = content_size<Element>::size();
      constexpr auto overhead = overhead_size<policy_type>();

      std::size_t limit = content.maximum;
      if constexpr (is_size_policy_dynamic<policy_type>)
        limit = std::min(limit, size_limit<policy_type::payload_size_field_size, decltype(policy_type::codec)>());

      return {detail::add(overhead.minimum, content.minimum), detail::add(detail::add(overhead.maximum, limit), enclosure)};
    }
  }

  // Accumulated wire size of the members in [begin, end).
  template<typename Split, typename... Fields>
  consteval wire_size measure_fields(std::size_t begin, std::size_t end)
  {
    constexpr std::array<wire_size, sizeof...(Fields)> sizes{measure_element<Split, Fields>()...};

    if (begin > end || end > sizes.size())
      return {};

    wire_size total{0, 0, true};
    for (std::size_t i = begin; i < end; ++i)
      total = detail::join(total, sizes[i]);

    return total;
  }

  // Can the element fill a region of exactly this width?
  template<typename Element>
  consteval bool fits(std::size_t width)
  {
    using policy_type = typename Element::size_policy_type;

    if constexpr (is_size_policy_fixed<policy_type>)
      return width == policy_type::size;
    else if constexpr (is_size_policy_dynamic<policy_type>)
    {
      constexpr auto prefix = policy_type::payload_size_field_size;
      return width >= prefix && width - prefix <= size_limit<prefix, decltype(policy_type::codec)>() && content_size<Element>::accepts(width - prefix);
    }
    else if constexpr (is_size_policy_terminated<policy_type>)
      return width >= policy_type::terminator_size && content_size<Element>::accepts(width - policy_type::terminator_size);
    else if constexpr (is_size_policy_quoted<policy_type> || is_size_policy_quotable<policy_type>)
    {
      for (const auto& quote : policy_type::quotes)
        if (marker_width(quote) <= width && content_size<Element>::accepts(width - marker_width(quote)))
          return true;

      return is_size_policy_quotable<policy_type> && content_size<Element>::accepts(width);
    }
    else
      return content_size<Element>::accepts(width);
  }

  template<typename Element, typename Split>
  consteval bool fits_fixed_slot(std::type_identity<Split>)
  {
    return fits<Element>(Split::size);
  }

  template<typename Element, typename Split, typename... Quotes>
  consteval bool fits_fixed_slot(std::type_identity<split::quoted<Split, Quotes...>>)
  {
    return fits<Element>(Split::size) || ((Quotes::open.size() + Quotes::close.size() <= Split::size && fits<Element>(Split::size - Quotes::open.size() - Quotes::close.size())) || ...);
  }

  // The bytes between two neighboring positions.
  template<typename Split>
  inline constexpr std::size_t separator_width = 0;

  template<auto... Bytes>
  inline constexpr std::size_t separator_width<split::delimited<Bytes...>> = sizeof...(Bytes);

  template<typename Split, typename... Quotes>
  inline constexpr std::size_t separator_width<split::quoted<Split, Quotes...>> = separator_width<Split>;

  // The width an open-ended member at Index must leave to the members after it.
  template<typename Split, std::size_t Index, typename... Fields>
  consteval std::size_t reserved_width()
  {
    using policy_type = typename std::tuple_element_t<Index, std::tuple<Fields...>>::size_policy_type;

    if constexpr (is_split_policy_implicit<unquoted_split_policy_t<Split>> && is_size_policy_open_ended<policy_type>)
      return measure_fields<Split, Fields...>(Index + 1, sizeof...(Fields)).minimum;
    else
      return 0;
  }

  // The exact wire width a container with this much content leaves for the member at Index, or unbounded.
  template<typename Split, std::size_t Index, typename... Fields>
  consteval std::size_t member_width(std::size_t content)
  {
    // An optional enclosure takes an unknown part of the width.
    if constexpr (is_split_policy_fixed<Split>)
      return Split::size;
    else if constexpr (is_split_policy_implicit<Split>)
    {
      const auto before = measure_fields<Split, Fields...>(0, Index);
      const auto after = measure_fields<Split, Fields...>(Index + 1, sizeof...(Fields));
      const auto others = detail::add(before.minimum, after.minimum);

      if (content != unbounded && before.exact && after.exact && others <= content)
        return content - others;
    }

    return unbounded;
  }

  // The exact content width of an element with this wire width, or unbounded.
  template<typename Policy>
  consteval std::size_t content_width(std::size_t width)
  {
    if constexpr (is_size_policy_fixed<Policy>)
      return Policy::size;

    constexpr auto overhead = overhead_size<Policy>();

    return width != unbounded && overhead.minimum == overhead.maximum && overhead.minimum <= width ? width - overhead.minimum : unbounded;
  }

  // Can an open-ended member at Index resolve its end inside this container?
  template<typename Split, std::size_t Index, typename... Fields>
  consteval bool independent_end()
  {
    using base_type = unquoted_split_policy_t<Split>;

    if constexpr (is_split_policy_implicit<base_type>)
      return measure_fields<Split, Fields...>(Index + 1, sizeof...(Fields)).exact;
    else
      return true; // Fixed and delimited give every position its own slot.
  }
}
