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

#include <polyglot/schema/policy/split.hpp>

#include <polyglot/schema/traits/identity.hpp>
#include <polyglot/schema/traits/size_policy.hpp>
#include <polyglot/schema/traits/split_policy.hpp>


namespace polyglot::traits
{
  inline constexpr std::size_t unbounded = std::numeric_limits<std::size_t>::max();

  // The wire sizes an element can have, as far as the schema alone establishes them.
  struct WireSize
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
    consteval WireSize join(WireSize first, WireSize second)
    {
      return {add(first.minimum, second.minimum), add(first.maximum, second.maximum), first.exact && second.exact};
    }

    // The most bytes both markers of an optional enclosure can add to an element.
    template<typename Split>
    inline constexpr std::size_t enclosure_size = 0;

    template<typename Split, typename... Quotes>
    inline constexpr std::size_t enclosure_size<split::Quoted<Split, Quotes...>> = 2 * std::max({Quotes::marker.size()...});
  }

  // The largest size a codec can state in N bytes. Without max_value, only the codec's type limits it.
  template<std::size_t N, typename Codec>
  consteval std::size_t size_limit()
  {
    using T = typename Codec::ValueT;

    T limit = std::numeric_limits<T>::max();
    if constexpr (requires { typename std::integral_constant<T, Codec::max_value(N)>; })
      limit = Codec::max_value(N);

    return std::in_range<std::size_t>(limit) ? static_cast<std::size_t>(limit) : unbounded;
  }

  template<typename Split, typename Element>
  consteval WireSize wire_size();

  // The width of Contents depends on the received message, even if all its messages have the same one.
  template<typename Split, typename Element>
    requires is_contents<Element>
  consteval WireSize wire_size()
  {
    return {};
  }

  // The content an element allows between its own prefix or terminator: size() is the range of widths,
  // and accepts() tells whether one particular width is possible.
  template<typename Element>
  struct ContentSize;

  template<auto ID, typename Element>
  struct ContentSize<Field<ID, Element>> : ContentSize<Element> {};

  template<typename Policy>
  struct ContentSize<Bytes<Policy>>
  {
    static consteval WireSize size() { return {}; }
    static consteval bool accepts(std::size_t) { return true; }
  };

  template<typename T, typename Policy, typename Codec>
  struct ContentSize<Value<T, Policy, Codec>>
  {
    static consteval WireSize size()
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
  struct ContentSize<Enum<T, Policy, Cases...>>
  {
    static consteval WireSize size() { return {std::min({Cases::sequence.size()...}), std::max({Cases::sequence.size()...})}; }
    static consteval bool accepts(std::size_t width) { return ((Cases::sequence.size() == width) || ...); }
  };

  template<typename Policy, typename Split, typename... Fields>
  struct ContentSize<Tuple<Policy, Split, Fields...>>
  {
    static consteval WireSize size()
    {
      using Base = unquoted_split_policy_t<Split>;

      constexpr auto count = sizeof...(Fields);

      if constexpr (is_split_policy_fixed<Base>)
        return {detail::multiply(count, Base::size), detail::multiply(count, Base::size)};
      else
      {
        WireSize total{0, 0};
        ((total.minimum = detail::add(total.minimum, wire_size<Split, Fields>().minimum), total.maximum = detail::add(total.maximum, wire_size<Split, Fields>().maximum)), ...);

        if constexpr (is_split_policy_delimited<Base>)
        {
          constexpr auto separators = detail::multiply(count - 1, Base::sequence.size());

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
  struct ContentSize<List<Element, Min, Max, Policy, Split>>
  {
    static consteval WireSize size()
    {
      using Base = unquoted_split_policy_t<Split>;

      if constexpr (is_split_policy_fixed<Base>)
        return {detail::multiply(Min, Base::size), detail::multiply(Max, Base::size)};
      else
      {
        constexpr auto child = wire_size<Split, Element>();

        if constexpr (is_split_policy_delimited<Base>)
          return {Min == 0 ? 0 : std::max<std::size_t>(1, detail::multiply(Min - 1, Base::sequence.size())), detail::add(detail::multiply(Max, child.maximum), detail::multiply(Max - 1, Base::sequence.size()))};
        else
          return {detail::multiply(Min, child.minimum), detail::multiply(Max, child.maximum)};
      }
    }

    static consteval bool accepts(std::size_t width)
    {
      using Base = unquoted_split_policy_t<Split>;

      constexpr auto child = wire_size<Split, Element>();

      // Slots and elements of a known width leave no partial position.
      std::size_t position = 1;
      if constexpr (is_split_policy_fixed<Base>)
        position = Base::size;
      else if constexpr (is_split_policy_implicit<Base> && child.exact)
        position = child.minimum;

      return size().minimum <= width && width <= size().maximum && width % position == 0;
    }
  };

  // Every wire size of one element placed by the split policy, including an optional enclosure.
  template<typename Split, typename Element>
  consteval WireSize wire_size()
  {
    using Policy = typename Element::SizePolicyT;

    constexpr auto enclosure = detail::enclosure_size<Split>;

    if constexpr (is_size_policy_fixed<Policy>)
      return {Policy::size, detail::add(Policy::size, enclosure), enclosure == 0};
    else
    {
      constexpr auto content = ContentSize<Element>::size();

      std::size_t overhead = 0;
      std::size_t limit = content.maximum;

      if constexpr (is_size_policy_dynamic<Policy>)
      {
        overhead = Policy::payload_size_field_size;
        limit = std::min(limit, size_limit<Policy::payload_size_field_size, decltype(Policy::codec)>());
      }
      else if constexpr (is_size_policy_terminated<Policy>)
        overhead = Policy::terminator_size;

      return {detail::add(overhead, content.minimum), detail::add(detail::add(overhead, limit), enclosure)};
    }
  }

  // Accumulated wire size of the members in [begin, end).
  template<typename Split, typename... Fields>
  consteval WireSize wire_sizes(std::size_t begin, std::size_t end)
  {
    constexpr std::array<WireSize, sizeof...(Fields)> sizes{wire_size<Split, Fields>()...};

    if (begin > end || end > sizes.size())
      return {};

    WireSize total{0, 0, true};
    for (std::size_t i = begin; i < end; ++i)
      total = detail::join(total, sizes[i]);

    return total;
  }

  // Can the element fill a region of exactly this width?
  template<typename Element>
  consteval bool fits(std::size_t width)
  {
    using Policy = typename Element::SizePolicyT;

    if constexpr (is_size_policy_fixed<Policy>)
      return width == Policy::size;
    else if constexpr (is_size_policy_dynamic<Policy>)
    {
      constexpr auto prefix = Policy::payload_size_field_size;
      return width >= prefix && width - prefix <= size_limit<prefix, decltype(Policy::codec)>() && ContentSize<Element>::accepts(width - prefix);
    }
    else if constexpr (is_size_policy_terminated<Policy>)
      return width >= Policy::terminator_size && ContentSize<Element>::accepts(width - Policy::terminator_size);
    else
      return ContentSize<Element>::accepts(width);
  }

  template<typename Element, typename Split>
  consteval bool fits_fixed_slot(std::type_identity<Split>)
  {
    return fits<Element>(Split::size);
  }

  template<typename Element, typename Split, typename... Quotes>
  consteval bool fits_fixed_slot(std::type_identity<split::Quoted<Split, Quotes...>>)
  {
    return fits<Element>(Split::size) || ((2 * Quotes::marker.size() <= Split::size && fits<Element>(Split::size - 2 * Quotes::marker.size())) || ...);
  }

  // The bytes between two neighboring positions.
  template<typename Split>
  inline constexpr std::size_t separator_width = 0;

  template<auto... Bytes>
  inline constexpr std::size_t separator_width<split::Delimited<Bytes...>> = sizeof...(Bytes);

  template<typename Split, typename... Quotes>
  inline constexpr std::size_t separator_width<split::Quoted<Split, Quotes...>> = separator_width<Split>;

  // The width a ToRegionEnd member at Index must leave to the members after it.
  template<typename Split, std::size_t Index, typename... Fields>
  consteval std::size_t reserved_width()
  {
    using Policy = typename std::tuple_element_t<Index, std::tuple<Fields...>>::SizePolicyT;

    if constexpr (is_split_policy_implicit<unquoted_split_policy_t<Split>> && is_size_policy_to_region_end<Policy>)
      return wire_sizes<Split, Fields...>(Index + 1, sizeof...(Fields)).minimum;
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
      const auto before = wire_sizes<Split, Fields...>(0, Index);
      const auto after = wire_sizes<Split, Fields...>(Index + 1, sizeof...(Fields));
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
    std::size_t overhead = 0;

    if constexpr (is_size_policy_fixed<Policy>)
      return Policy::size;
    else if constexpr (is_size_policy_dynamic<Policy>)
      overhead = Policy::payload_size_field_size;
    else if constexpr (is_size_policy_terminated<Policy>)
      overhead = Policy::terminator_size;

    return width != unbounded && overhead <= width ? width - overhead : unbounded;
  }

  // Can a ToRegionEnd member at Index resolve its end inside this container?
  template<typename Split, std::size_t Index, typename... Fields>
  consteval bool independent_end()
  {
    using Base = unquoted_split_policy_t<Split>;

    if constexpr (is_split_policy_implicit<Base>)
      return wire_sizes<Split, Fields...>(Index + 1, sizeof...(Fields)).exact;
    else
      return true; // Fixed and Delimited give every position its own slot.
  }
}
