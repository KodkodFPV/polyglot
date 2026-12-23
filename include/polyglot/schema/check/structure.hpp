
#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <algorithm>
#include <array>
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
    template<auto Haystack, auto Needle>
    consteval bool sequence_contains()
    {
      if constexpr (Needle.empty() || Needle.size() > Haystack.size())
        return false;
      else
        return std::search(Haystack.begin(), Haystack.end(), Needle.begin(), Needle.end()) != Haystack.end();
    }

    template<auto... Values>
    struct Sequences {};

    template<typename List, auto Sequence>
    struct push;

    template<auto... Values, auto Sequence>
    struct push<Sequences<Values...>, Sequence> { using type = Sequences<Values..., Sequence>; };

    template<typename List, auto Sequence>
    using push_t = typename push<List, Sequence>::type;

    template<auto Sequence, auto... Values>
    consteval bool conflicts(std::type_identity<Sequences<Values...>>)
    {
      return (sequence_contains<Sequence, Values>() || ...);
    }

    // The sequences searched for in the raw bytes around a nested element: the framing marker that ends its
    // root region, and the terminators and separators of its enclosing containers.
    template<typename Marker, typename Terminators = Sequences<>, typename Separators = Sequences<>>
    struct Scans
    {
      using MarkerT      = Marker;
      using TerminatorsT = Terminators;
      using SeparatorsT  = Separators;
    };

    template<typename Scan, typename Policy>
    consteval auto with_terminator()
    {
      if constexpr (traits::is_size_policy_terminated<Policy>)
        return Scans<typename Scan::MarkerT, push_t<typename Scan::TerminatorsT, Policy::terminator_sequence>, typename Scan::SeparatorsT>{};
      else
        return Scan{};
    }

    // An enclosure hides an element from the separator scan of its own Quoted container.
    template<typename Scan, typename Split>
    consteval auto with_separator()
    {
      if constexpr (traits::is_split_policy_delimited<Split>)
        return Scans<typename Scan::MarkerT, typename Scan::TerminatorsT, push_t<typename Scan::SeparatorsT, Split::sequence>>{};
      else
        return Scan{};
    }
    // =================

    // Traversal section
    // Width and Size are the exact wire and content widths when the schema alone establishes them, or unbounded.
    template<typename Scan, bool IndependentEnd, std::size_t Width, typename Element>
    consteval void check_element(std::type_identity<Element>);

    template<typename Scan, std::size_t Size, typename Policy, typename Split, typename... Fields>
    consteval void check_children(std::type_identity<Tuple<Policy, Split, Fields...>>)
    {
      using Base = traits::unquoted_split_policy_t<Split>;

      // Known sizes
      if constexpr (Size != traits::unbounded)
      {
        if constexpr (traits::is_split_policy_fixed<Base>)
        {
          static_assert(Size % Base::size == 0, "Container: fixed size must contain complete slots");
          static_assert(Size / Base::size == sizeof...(Fields), "Tuple: fixed size must match the slot count");
        }
        else
        {
          if constexpr (traits::is_split_policy_delimited<Base>)
            static_assert(sizeof...(Fields) - 1 <= Size / Base::sequence.size(), "Tuple: separators must fit the fixed content size");

          static_assert(traits::Content<Tuple<Policy, Split, Fields...>>::accepts(Size), "Tuple: child wire sizes must fit the fixed content size");
        }
      }

      // Element boundaries and nested elements
      [&]<std::size_t... I>(std::index_sequence<I...>)
      {
        ([]<std::size_t Index, typename Child>()
        {
          constexpr auto width = traits::member_width<Split, Index, Fields...>(Size);

          if constexpr (traits::is_split_policy_fixed<Base>)
            static_assert(traits::fits_fixed_slot<Child>(std::type_identity<Split>{}), "Split Fixed: child wire size must fit a complete slot");
          else if constexpr (width != traits::unbounded)
            static_assert(traits::fits<Child>(width), "Tuple: child wire sizes must fit the fixed content size");

          constexpr bool end = traits::is_size_policy_to_region_end<typename Child::SizePolicyT> && traits::independent_end<Split, Index, Fields...>();
          check_element<Scan, end, width>(std::type_identity<typename Child::ElementT>{});
        }.template operator()<I, Fields>(), ...);
      }(std::index_sequence_for<Fields...>{});
    }

    template<typename Scan, std::size_t Size, typename Element, std::size_t Min, std::size_t Max, typename Policy, typename Split>
    consteval void check_children(std::type_identity<List<Element, Min, Max, Policy, Split>>)
    {
      using Base = traits::unquoted_split_policy_t<Split>;

      // Element boundaries
      if constexpr (traits::is_split_policy_implicit<Base> && traits::is_size_policy_to_region_end<typename Element::SizePolicyT>)
        static_assert(Max <= 1, "List: implicit ToRegionEnd element requires MaxNum <= 1");

      // Known sizes
      if constexpr (traits::is_split_policy_fixed<Base>)
        static_assert(traits::fits_fixed_slot<Element>(std::type_identity<Split>{}), "Split Fixed: child wire size must fit a complete slot");

      if constexpr (Size != traits::unbounded)
      {
        if constexpr (traits::is_split_policy_fixed<Base>)
        {
          static_assert(Size % Base::size == 0, "Container: fixed size must contain complete slots");
          static_assert(Min <= Size / Base::size && Size / Base::size <= Max, "List: fixed size must match the element count range");
        }
        else
        {
          constexpr auto child = traits::wire_size<Split, Element>();

          if constexpr (traits::is_split_policy_delimited<Base>)
            static_assert(Min == 0 || Min - 1 <= Size / Base::sequence.size(), "List: separators must fit the fixed content size");
          else if constexpr (child.minimum > 0)
          {
            static_assert(Min <= Size / child.minimum, "List: minimum element count must fit the fixed content size");

            if constexpr (child.exact)
            {
              static_assert(Size % child.minimum == 0, "List: fixed size must contain complete elements");
              static_assert(Min <= Size / child.minimum && Size / child.minimum <= Max, "List: fixed size must match the element count range");
            }
          }

          static_assert(traits::Content<List<Element, Min, Max, Policy, Split>>::accepts(Size), "List: elements must be able to fill the fixed content size");
        }
      }

      // Nested elements: the bounded list region supplies every repetition's end.
      constexpr bool single = Max == 1 && Size != 0;
      constexpr auto width = single || traits::is_split_policy_fixed<Split> ? traits::member_width<Split, 0, Element>(Size) : traits::unbounded;

      if constexpr (traits::is_split_policy_implicit<Split> && width != traits::unbounded)
        static_assert(traits::fits<Element>(width), "List: elements must be able to fill the fixed content size");

      check_element<Scan, true, width>(std::type_identity<Element>{});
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

    template<typename Scan, bool IndependentEnd, std::size_t Width, typename Element>
    consteval void check_element(std::type_identity<Element>)
    {
      using Policy = typename Element::SizePolicyT;
      using Markers = std::type_identity<typename Scan::MarkerT>;
      using Terminators = std::type_identity<typename Scan::TerminatorsT>;
      using Separators = std::type_identity<typename Scan::SeparatorsT>;

      // Size policy
      static_assert(IndependentEnd || !traits::is_size_policy_to_region_end<Policy>, "ToRegionEnd: requires an independent end and a fixed wire suffix");

      if constexpr (traits::is_size_policy_dynamic<Policy>)
        static_assert(traits::Content<Element>::size().minimum <= traits::size_limit<Policy::payload_size_field_size, decltype(Policy::codec)>(), "Dynamic: prefix must be able to state the smallest content size");

      // Terminator conflicts
      if constexpr (traits::is_size_policy_terminated<Policy>)
      {
        static_assert(!conflicts<Policy::terminator_sequence>(Terminators{}), "Terminated: terminator conflicts with an enclosing container terminator");
        static_assert(!conflicts<Policy::terminator_sequence>(Separators{}),  "Terminated: terminator conflicts with an enclosing container separator");
        static_assert(!conflicts<Policy::terminator_sequence>(Markers{}),     "Terminated: terminator conflicts with a scanned framing marker");
      }

      if constexpr (traits::is_tuple<Element> || traits::is_list<Element>)
      {
        using Split = typename Element::SplitPolicyT;
        using Base = traits::unquoted_split_policy_t<Split>;
        using Content = decltype(with_terminator<Scan, Policy>());

        // Split policy
        if constexpr (traits::is_split_policy_delimited<Base>)
        {
          if constexpr (traits::is_size_policy_terminated<Policy>)
            static_assert(!std::ranges::equal(Policy::terminator_sequence, Base::sequence), "Terminated: terminator must differ from its container separator");

          if constexpr (separates(std::type_identity<Element>{}))
          {
            static_assert(!conflicts<Base::sequence>(std::type_identity<typename Content::TerminatorsT>{}), "Delimited: separator conflicts with a container terminator");
            static_assert(!conflicts<Base::sequence>(Separators{}),                                         "Delimited: separator conflicts with an enclosing container separator");
            static_assert(!conflicts<Base::sequence>(Markers{}),                                            "Delimited: separator conflicts with a scanned framing marker");
          }
        }

        // Nested elements retain every enclosing raw scan.
        check_children<decltype(with_separator<Content, Split>()), traits::content_width<Policy>(Width)>(std::type_identity<Element>{});
      }
    }

    template<std::size_t Index, std::size_t MarkerPos, std::size_t ScannedFrom, bool IndependentEnd, typename... Fields>
    consteval void check_frame_element()
    {
      using Field = std::tuple_element_t<Index, std::tuple<Fields...>>;
      if constexpr (traits::is_field<Field>)
      {
        if constexpr (ScannedFrom != traits::npos && ScannedFrom <= Index && Index < MarkerPos)
        {
          using Marker = std::tuple_element_t<MarkerPos, std::tuple<Fields...>>;
          check_element<Scans<Sequences<Marker::sequence>>, IndependentEnd, traits::unbounded>(std::type_identity<typename Field::ElementT>{});
        }
        else
          check_element<Scans<Sequences<>>, IndependentEnd, traits::unbounded>(std::type_identity<typename Field::ElementT>{});
      }
    }

    template<typename... Fields, std::size_t... I>
    consteval void check_frame_elements(std::type_identity<Frame<Fields...>>, std::index_sequence<I...>)
    {
      using FrameType = Frame<Fields...>;
      constexpr auto marker = traits::position_marker<FrameType>;
      constexpr std::array<std::size_t, sizeof...(Fields)> end_fields{traits::boundary<I, FrameType>.end_field...};
      constexpr auto scanned_from = traits::position(std::array<bool, sizeof...(Fields)>{(marker != traits::npos && end_fields[I] == marker)...});
      (check_frame_element<I, marker, scanned_from, end_fields[I] != traits::npos, Fields...>(), ...);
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
      detail::check_frame_elements(std::type_identity<FrameType>{}, std::index_sequence_for<Fields...>{});
    }
  }
}
