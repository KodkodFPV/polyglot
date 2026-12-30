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


namespace polyglot::check
{
  //! The size of something without a limit.
  inline constexpr std::size_t unbounded = std::numeric_limits<std::size_t>::max();

  //! The wire sizes an element can have, as far as the schema alone establishes them.
  struct wire_size
  {
    std::size_t minimum = 0;
    std::size_t maximum = unbounded;
  };

  namespace detail
  {
    // Saturating arithmetic
    //! The sum, or unbounded if it is too large.
    consteval std::size_t add(std::size_t first, std::size_t second)
    {
      return first > unbounded - second ? unbounded : first + second;
    }

    //! The product, or unbounded if it is too large.
    consteval std::size_t multiply(std::size_t first, std::size_t second)
    {
      return second != 0 && first > unbounded / second ? unbounded : first * second;
    }

    //! The wire size of two neighbors together.
    consteval wire_size join(wire_size first, wire_size second)
    {
      return {add(first.minimum, second.minimum), add(first.maximum, second.maximum)};
    }
  }

  //! The bytes both markers of an enclosure add to its interior.
  constexpr std::size_t marker_width(const size::active_quote& quote)
  {
    return quote.open.size() + quote.close.size();
  }

  //! The bytes the size policy adds to the content. The markers of an element with several quotes, or without a mandatory one, vary.
  template<typename Policy>
  consteval wire_size overhead_size()
  {
    if constexpr (traits::is_size_policy_dynamic<Policy>)
      return {Policy::payload_size_field_size, Policy::payload_size_field_size};
    else if constexpr (traits::is_size_policy_terminated<Policy>)
      return {Policy::terminator_size, Policy::terminator_size};
    else if constexpr (traits::is_size_policy_quoted<Policy> || traits::is_size_policy_quotable<Policy>)
    {
      const auto [smallest, largest] = std::ranges::minmax(Policy::quotes, {}, marker_width);
      return {traits::is_size_policy_quoted<Policy> ? marker_width(smallest) : 0, marker_width(largest)};
    }
    else
      return {0, 0};
  }

  //! The largest size a codec can state in N bytes. Without max_value, only the codec's type limits it.
  template<std::size_t N, typename Codec>
  consteval std::size_t size_limit()
  {
    using value_type = typename Codec::value_type;

    value_type limit = std::numeric_limits<value_type>::max();
    if constexpr (requires { typename std::integral_constant<value_type, Codec::max_value(N)>; })
      limit = Codec::max_value(N);

    return std::in_range<std::size_t>(limit) ? static_cast<std::size_t>(limit) : unbounded;
  }

  //! The wire sizes of one element, as far as the schema alone establishes them.
  template<typename Element>
  consteval wire_size measure_element();

  //! The width of contents depends on the received message, even if all its messages have the same one.
  template<typename Element>
    requires traits::is_contents<Element>
  consteval wire_size measure_element()
  {
    return {};
  }

  //! The sizes that the content of an element can have, without its prefix, terminator, or markers. Bytes can have any.
  template<typename Element>
  inline constexpr wire_size content_size{};

  //! A field has the sizes of its element.
  template<auto Id, typename Element>
  inline constexpr wire_size content_size<field<Id, Element>> = content_size<Element>;

  //! A value has at least the smallest size that its codec accepts.
  template<typename T, typename Policy, typename Codec>
  inline constexpr wire_size content_size<value<T, Policy, Codec>> = []() consteval
  {
    wire_size result;

    // A codec only answers for one width at a time. Ending the search early understates the minimum, which is safe.
    if constexpr (requires { typename std::bool_constant<Codec::accepts_size(std::size_t{1})>; })
      while (result.minimum < 128 && !Codec::accepts_size(result.minimum))
        ++result.minimum;

    return result;
  }();

  //! An enumeration has the sizes of its shortest and its longest case.
  template<typename T, typename Policy, typename... Cases>
  inline constexpr wire_size content_size<enumeration<T, Policy, Cases...>>{std::min({Cases::sequence.size()...}), std::max({Cases::sequence.size()...})};

  //! A tuple has the sizes of its members and separators together.
  template<typename Policy, typename Split, typename... Fields>
  inline constexpr wire_size content_size<tuple<Policy, Split, Fields...>> = []() consteval
  {
    constexpr auto count = sizeof...(Fields);

    wire_size total{0, 0};
    ((total = detail::join(total, measure_element<typename Fields::element_type>())), ...);

    if constexpr (traits::is_split_policy_delimited<Split>)
    {
      constexpr auto required = traits::required_count<Fields...>;
      constexpr auto separator = Split::sequence.size();

      // Any position can be omitted except a single one, because empty content has no positions.
      if constexpr (required == 1)
      {
        const auto single = std::max<std::size_t>(1, measure_element<typename std::tuple_element_t<0, std::tuple<Fields...>>::element_type>().minimum);

        // With another position behind it, the first one can be omitted as well.
        total.minimum = count == 1 ? single : std::min(single, separator);
      }
      else
        total.minimum = required == 0 ? 0 : detail::multiply(required - 1, separator);

      total.maximum = detail::add(total.maximum, detail::multiply(count - 1, separator));
    }

    return total;
  }();

  //! A list has the sizes of its fewest and its most elements, with their separators.
  template<typename Element, std::size_t Min, std::size_t Max, typename Policy, typename Split>
  inline constexpr wire_size content_size<list<Element, Min, Max, Policy, Split>> = []() consteval -> wire_size
  {
    constexpr auto child = measure_element<Element>();

    if constexpr (traits::is_split_policy_delimited<Split>)
      return {Min == 0 ? 0 : std::max<std::size_t>(1, detail::multiply(Min - 1, Split::sequence.size())), detail::add(detail::multiply(Max, child.maximum), detail::multiply(Max - 1, Split::sequence.size()))};
    else
      return {detail::multiply(Min, child.minimum), detail::multiply(Max, child.maximum)};
  }();

  //! Every wire size of one element as far as the schema alone establishes them.
  template<typename Element>
  consteval wire_size measure_element()
  {
    using policy_type = typename Element::size_policy_type;

    if constexpr (traits::is_size_policy_fixed<policy_type>)
      return {policy_type::size, policy_type::size};
    else
    {
      constexpr auto content = content_size<Element>;
      constexpr auto overhead = overhead_size<policy_type>();

      std::size_t limit = content.maximum;
      if constexpr (traits::is_size_policy_dynamic<policy_type>)
        limit = std::min(limit, size_limit<policy_type::payload_size_field_size, typename policy_type::codec_type>());

      return {detail::add(overhead.minimum, content.minimum), detail::add(overhead.maximum, limit)};
    }
  }

  //! Accumulated wire size of the members in [begin, end).
  template<typename... Fields>
  consteval wire_size measure_fields(std::size_t begin, std::size_t end)
  {
    constexpr std::array<wire_size, sizeof...(Fields)> sizes{measure_element<Fields>()...};

    if (begin > end || end > sizes.size())
      return {};

    wire_size total{0, 0};
    for (std::size_t i = begin; i < end; ++i)
      total = detail::join(total, sizes[i]);

    return total;
  }
}
