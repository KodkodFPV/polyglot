
#pragma once

#include <cstddef>
#include <type_traits>
#include <utility>
#include <algorithm>
#include <ranges>
#include <tuple>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>
#include <polyglot/schema/fields/framing.hpp>
#include <polyglot/schema/frame.hpp>

#include <polyglot/schema/policy/split.hpp>

#include <polyglot/schema/traits/identity.hpp>
#include <polyglot/schema/traits/position.hpp>
#include <polyglot/schema/traits/range.hpp>
#include <polyglot/schema/traits/size_policy.hpp>
#include <polyglot/schema/traits/split_policy.hpp>
#include <polyglot/schema/traits/wire_size.hpp>
#include <polyglot/schema/traits/boundary.hpp>


namespace polyglot::check
{
  namespace detail
  {
    // Sequences section
    // The sequences searched for in the raw bytes around a nested element: the framing marker that ends its
    // root region, and the terminators and separators of its enclosing containers.
    template<auto... Sequences>
    struct Scans {};

    template<auto Sequence, auto... Sequences>
    consteval bool conflicts(Scans<Sequences...>)
    {
      return (!std::ranges::search(Sequence, Sequences).empty() || ...);
    }

    template<typename Policy, auto... Sequences>
    consteval auto with_terminator(Scans<Sequences...>)
    {
      if constexpr (traits::is_size_policy_terminated<Policy>)
        return Scans<Sequences..., Policy::terminator_sequence>{};
      else
        return Scans<Sequences...>{};
    }

    // An enclosure hides an element from the separator scan of its own Quoted container.
    template<typename Split, auto... Sequences>
    consteval auto with_separator(Scans<Sequences...>)
    {
      if constexpr (traits::is_split_policy_delimited<Split>)
        return Scans<Sequences..., Split::sequence>{};
      else
        return Scans<Sequences...>{};
    }
    // =================

    // Traversal section
    // Width and Size are the exact wire and content widths when the schema alone establishes them, or unbounded.
    template<bool IndependentEnd, std::size_t Width, typename Element, typename Scan>
    consteval void check_element(std::type_identity<Element>, Scan);

    template<std::size_t Size, typename Policy, typename Split, typename... Fields, typename Scan>
    consteval void check_children(std::type_identity<Tuple<Policy, Split, Fields...>>, Scan)
    {
      if constexpr (traits::is_split_policy_fixed<traits::unquoted_split_policy_t<Split>>)
        static_assert((traits::fits_fixed_slot<Fields>(std::type_identity<Split>{}) && ...), "Split Fixed: child wire size must fit a complete slot");

      []<std::size_t... I>(std::index_sequence<I...>)
      {
        (check_element<traits::independent_end<Split, I, Fields...>(), traits::member_width<Split, I, Fields...>(Size)>(std::type_identity<typename Fields::ElementT>{}, Scan{}), ...);
      }(std::index_sequence_for<Fields...>{});
    }

    template<std::size_t Size, typename Element, std::size_t Min, std::size_t Max, typename Policy, typename Split, typename Scan>
    consteval void check_children(std::type_identity<List<Element, Min, Max, Policy, Split>>, Scan)
    {
      using Base = traits::unquoted_split_policy_t<Split>;

      if constexpr (traits::is_split_policy_fixed<Base>)
        static_assert(traits::fits_fixed_slot<Element>(std::type_identity<Split>{}), "Split Fixed: child wire size must fit a complete slot");

      // Without slots, only a sole element can take the whole content.
      constexpr bool end = !traits::is_split_policy_implicit<Base> || Max == 1;
      constexpr bool known = traits::is_split_policy_fixed<Split> || (Max == 1 && Size != 0);

      check_element<end, known ? traits::member_width<Split, 0, Element>(Size) : traits::unbounded>(std::type_identity<Element>{}, Scan{});
    }

    // Can the container hold more than one position, so that its separator must occur?
    template<typename Policy, typename Split, typename... Fields>
    consteval bool separates(std::type_identity<Tuple<Policy, Split, Fields...>>)
    {
      return sizeof...(Fields) > 1;
    }

    template<typename Element, std::size_t Min, std::size_t Max, typename Policy, typename Split>
    consteval bool separates(std::type_identity<List<Element, Min, Max, Policy, Split>>)
    {
      return Max > 1;
    }

    template<bool IndependentEnd, std::size_t Width, typename Element, typename Scan>
    consteval void check_element(std::type_identity<Element> element, Scan)
    {
      using Policy = typename Element::SizePolicyT;

      // Size policy
      static_assert(IndependentEnd || !traits::is_size_policy_to_region_end<Policy>, "ToRegionEnd: requires an independent end and a fixed wire suffix");
      static_assert(Width == traits::unbounded || traits::fits<Element>(Width), "Element: must be able to fill the width its container leaves");

      if constexpr (traits::is_size_policy_dynamic<Policy>)
        static_assert(traits::ContentSize<Element>::size().minimum <= traits::size_limit<Policy::payload_size_field_size, decltype(Policy::codec)>(), "Dynamic: prefix must be able to state the smallest content size");

      if constexpr (traits::is_size_policy_terminated<Policy>)
        static_assert(!conflicts<Policy::terminator_sequence>(Scan{}), "Terminated: terminator conflicts with a sequence scanned around it");

      if constexpr (traits::is_tuple<Element> || traits::is_list<Element>)
      {
        using Split = typename Element::SplitPolicyT;
        using Base = traits::unquoted_split_policy_t<Split>;
        using Content = decltype(with_terminator<Policy>(Scan{}));

        constexpr auto size = traits::content_width<Policy>(Width);
        static_assert(size == traits::unbounded || traits::ContentSize<Element>::accepts(size), "Container: elements must be able to fill the known content size");

        // A single position never needs its separator.
        if constexpr (traits::is_split_policy_delimited<Base> && separates(std::type_identity<Element>{}))
          static_assert(!conflicts<Base::sequence>(Content{}), "Delimited: separator conflicts with a sequence scanned around it");

        // Nested elements retain every enclosing raw scan.
        check_children<size>(element, with_separator<Split>(Content{}));
      }
    }

    // The marker scan starts at the first field it ends and passes over every field before the marker.
    template<std::size_t Index, typename... Fields>
    consteval auto frame_scans(std::type_identity<Frame<Fields...>>)
    {
      constexpr auto marker = traits::position_marker<Frame<Fields...>>;
      constexpr auto scanned = []<std::size_t... I>(std::index_sequence<I...>) { return ((I <= Index && marker != traits::npos && traits::boundary<I, Frame<Fields...>>.end_field == marker) || ...); }(std::index_sequence_for<Fields...>{});

      if constexpr (scanned && Index < marker)
        return Scans<std::tuple_element_t<marker, std::tuple<Fields...>>::sequence>{};
      else
        return Scans<>{};
    }

    template<typename... Fields>
    consteval void check_frame_elements(std::type_identity<Frame<Fields...>> frame)
    {
      [&]<std::size_t... I>(std::index_sequence<I...>)
      {
        ([&]
        {
          if constexpr (traits::is_field<Fields>)
            check_element<traits::boundary<I, Frame<Fields...>>.end_field != traits::npos, traits::unbounded>(std::type_identity<typename Fields::ElementT>{}, frame_scans<I>(frame));
        }(), ...);
      }(std::index_sequence_for<Fields...>{});
    }
    // =================
  }

  template<typename... Fields>
  consteval void validate_structure(std::type_identity<Frame<Fields...>>)
  {
    using FrameType = Frame<Fields...>;
    (void)sizeof(FrameType);

    // Frame fields
    constexpr std::size_t top_field_count = sizeof...(Fields);

    static_assert(top_field_count > 0,  "Frame: must contain at least one field");

    constexpr auto count_start     = (std::size_t{0} + ... + static_cast<std::size_t>(traits::is_start<Fields>));
    constexpr auto count_stop      = (std::size_t{0} + ... + static_cast<std::size_t>(traits::is_stop<Fields>));
    constexpr auto count_delimiter = (std::size_t{0} + ... + static_cast<std::size_t>(traits::is_delimiter<Fields>));
    constexpr auto count_length    = (std::size_t{0} + ... + static_cast<std::size_t>(traits::is_length<Fields>));
    constexpr auto count_checksum  = (std::size_t{0} + ... + static_cast<std::size_t>(traits::is_checksum<Fields>));

    static_assert(count_start <= 1,     "Frame: at most one Start field is allowed");
    static_assert(count_stop <= 1,      "Frame: at most one Stop field is allowed");
    static_assert(count_delimiter <= 1, "Frame: at most one Delimiter field is allowed");
    static_assert(count_length <= 1,    "Frame: at most one Length field is allowed");
    static_assert(count_checksum <= 1,  "Frame: at most one Checksum field is allowed");

    // Field IDs
    static_assert(polyglot::detail::unique_ids<Fields...>(), "Frame: field IDs must be unique");

    if constexpr (top_field_count > 0 && ((traits::is_field<Fields> || traits::is_framing<Fields>) && ...))
    {
      // Marker order
      constexpr auto pos_start     = traits::position_start<FrameType>;
      constexpr auto pos_stop      = traits::position_stop<FrameType>;
      constexpr auto pos_delimiter = traits::position_delimiter<FrameType>;

      static_assert(count_start == 0 || pos_start == 0,                                   "Frame: Start must be first");
      static_assert(count_delimiter == 0 || pos_delimiter + 1 == top_field_count,         "Frame: Delimiter must be last");
      static_assert(count_stop == 0 || pos_stop + 1 + count_delimiter == top_field_count, "Frame: Stop must be last before an optional Delimiter");

      // Length and Checksum ranges
      if constexpr (count_length == 1)
      {
        constexpr auto pos_length = traits::position_length<FrameType>;
        constexpr auto length_range = traits::range<pos_length, Fields...>();

        static_assert(length_range.first < top_field_count,  "Field Length: from must refer to an existing zero-based field position");
        static_assert(length_range.second < top_field_count, "Field Length: to must refer to an existing zero-based field position");

        using Length = std::tuple_element_t<pos_length, std::tuple<Fields...>>;
        static_assert(traits::wire_sizes<split::Implicit, Fields...>(Length::from, Length::to + 1).minimum <= traits::size_limit<Length::SizePolicyT::size, decltype(Length::codec)>(), "Field Length: codec must be able to state the smallest range size");
      }

      if constexpr (count_checksum == 1)
      {
        constexpr auto pos_checksum = traits::position_checksum<FrameType>;
        constexpr auto checksum_range = traits::range<pos_checksum, Fields...>();

        static_assert(checksum_range.first < top_field_count,                                           "Field Checksum: from must refer to an existing zero-based field position");
        static_assert(checksum_range.second < top_field_count,                                          "Field Checksum: to must refer to an existing zero-based field position");
        static_assert(!(checksum_range.first <= pos_checksum && pos_checksum <= checksum_range.second), "Field Checksum: range must not include the Checksum field");
      }

      // Field boundaries and nested elements
      detail::check_frame_elements(std::type_identity<FrameType>{});
    }
  }
}
