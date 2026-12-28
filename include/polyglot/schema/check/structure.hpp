#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <concepts>
#include <algorithm>
#include <ranges>
#include <span>
#include <tuple>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/fields/elements.hpp>
#include <polyglot/schema/fields/framing.hpp>
#include <polyglot/schema/frame.hpp>

#include <polyglot/schema/policy/match.hpp>
#include <polyglot/schema/policy/size.hpp>
#include <polyglot/schema/policy/split.hpp>

#include <polyglot/schema/traits/first_members.hpp>
#include <polyglot/schema/traits/identity.hpp>
#include <polyglot/schema/traits/openings.hpp>
#include <polyglot/schema/traits/position.hpp>
#include <polyglot/schema/traits/range.hpp>
#include <polyglot/schema/traits/size_policy.hpp>
#include <polyglot/schema/traits/split_policy.hpp>
#include <polyglot/schema/traits/suffix_width.hpp>

#include "wire_size.hpp"


namespace polyglot::check
{
  namespace detail
  {
    // Endings section
    // A sequence that may end an element, and how many reserved bytes stand between the element and the sequence.
    template<auto Sequence, std::size_t Reserved>
    struct ending
    {
      static constexpr auto        sequence = Sequence;
      static constexpr std::size_t reserved = Reserved;

      // Does the whole sequence stand in these bytes, at any offset from first to last?
      static consteval bool stands(std::span<const std::uint8_t> bytes, std::size_t first, std::size_t last)
      {
        for (std::size_t offset = first; offset <= last && offset + Sequence.size() <= bytes.size(); ++offset)
          if (std::ranges::equal(bytes.subspan(offset, Sequence.size()), Sequence))
            return true;

        return false;
      }

      // Does the sequence start with these bytes and one of the opening markers behind them?
      static consteval bool starts_with(std::span<const std::uint8_t> before, std::span<const std::span<const std::uint8_t>> openings)
      {
        const std::span<const std::uint8_t> bytes{Sequence};

        for (const auto open : openings)
          if (bytes.size() >= before.size() + open.size() && std::ranges::equal(bytes.first(before.size()), before) && std::ranges::equal(bytes.subspan(before.size(), open.size()), open))
            return true;

        return false;
      }
    };

    // The same endings that the parser passes to an element.
    template<typename... Endings>
    struct endings {};

    // The endings of the content of an element. An end that is known hides those from outside, and so may an enclosure.
    template<typename Policy, typename... Endings>
    consteval auto content_endings(endings<Endings...> outer)
    {
      if constexpr (traits::is_size_policy_terminated<Policy>)
        return endings<ending<Policy::terminator_sequence, 0>>{};
      else if constexpr (traits::is_size_policy_to_region_end<Policy>)
        return outer;
      else
        return endings<>{};
    }

    // The endings that a container tests for where one of its positions starts.
    template<typename Split, typename... Endings>
    consteval auto position_endings(endings<Endings...> content)
    {
      if constexpr (traits::is_split_policy_delimited<Split>)
        return endings<Endings..., ending<Split::sequence, 0>>{};
      else
        return content;
    }

    // The endings of an element with this many reserved bytes behind it. A slot has a known end.
    template<typename Split, std::size_t Reserved, typename... Endings>
    consteval auto element_endings(endings<Endings...>)
    {
      if constexpr (traits::is_split_policy_fixed<Split>)
        return endings<>{};
      else
        return endings<ending<Endings::sequence, Endings::reserved + Reserved>...>{};
    }

    // The end of the container is tested where its separator starts. Behind reserved bytes, it is also found before that place.
    template<typename Split, typename... Endings>
    consteval bool separator_conflicts(endings<Endings...>)
    {
      return (Endings::stands(Split::sequence, 0, Endings::reserved) || ...);
    }

    // An element without an end of its own stops at the first ending, which may stand inside a case.
    template<typename Element, typename... Endings>
    consteval bool cases_contain(endings<Endings...>)
    {
      for (const auto& entry : Element::entries)
        if ((Endings::stands(entry.sequence, 0, entry.sequence.size()) || ...))
          return true;

      return false;
    }

    // Does a position that holds a case look omitted, or like the end of its container? A prefix or a marker stands before the case.
    template<typename Element, typename... Endings>
    consteval bool cases_start_with(endings<Endings...> tested)
    {
      using policy_type = typename Element::size_policy_type;

      if constexpr (traits::is_size_policy_dynamic<policy_type> || traits::is_size_policy_quoted<policy_type> || traits::is_size_policy_quotable<policy_type>)
        return false;
      else if constexpr (traits::is_enum<Element>)
      {
        for (const auto& entry : Element::entries)
          if ((Endings::stands(entry.sequence, Endings::reserved, Endings::reserved) || ...))
            return true;

        return false;
      }
      else
        return [&]<typename... Members>(std::type_identity<std::tuple<Members...>>) { return (cases_start_with<Members>(tested) || ...); }(std::type_identity<traits::first_members<Element>>{});
    }

    // Does an ending start with these bytes and an opening marker behind them? Where the element starts, the two cannot be told apart.
    template<typename Element, typename... Endings>
    consteval bool markers_start(endings<Endings...>, [[maybe_unused]] std::span<const std::uint8_t> before = {})
    {
      return ((Endings::reserved == 0 && Endings::starts_with(before, traits::openings<Element>)) || ...);
    }

    template<typename Element, typename Endings>
    consteval void check_position(Endings)
    {
      static_assert(!markers_start<Element>(Endings{}), "quote: separator or terminator must not start with an opening marker");
      static_assert(!cases_start_with<Element>(Endings{}), "enumeration: case must not look like an omitted position or the end of a container");
    }

    // The separator is also tested together with the opening marker behind it, before the end of the container.
    template<typename Split, typename Element, typename Endings>
    consteval void check_separated(Endings)
    {
      static_assert(!markers_start<Element>(Endings{}, Split::sequence), "quote: terminator must not start with a separator and an opening marker");
    }
    // =================

    // Traversal section
    // Width and Size are the exact wire and content widths when the schema alone establishes them, or unbounded.
    template<bool IndependentEnd, std::size_t Width, typename Element, typename Endings>
    consteval void check_element(std::type_identity<Element>, Endings);

    template<std::size_t Size, typename Policy, typename Split, typename... Fields, typename Endings>
    consteval void check_children(std::type_identity<tuple<Policy, Split, Fields...>>, Endings)
    {
      using position_type = decltype(position_endings<Split>(Endings{}));

      if constexpr (traits::is_split_policy_fixed<Split>)
        static_assert((fits<Fields>(Split::size) && ...), "Split fixed: child wire size must fit a complete slot");

      // Without a separator, a tuple tests for its end only after its last member.
      if constexpr (traits::is_split_policy_delimited<Split>)
      {
        (check_position<typename Fields::element_type>(position_type{}), ...);

        [&]<std::size_t... I>(std::index_sequence<I...>)
        {
          (check_separated<Split, typename std::tuple_element_t<I + 1, std::tuple<Fields...>>::element_type>(Endings{}), ...);
        }(std::make_index_sequence<sizeof...(Fields) - 1>{});
      }

      []<std::size_t... I>(std::index_sequence<I...>)
      {
        (check_element<traits::member_suffix_width<Split, I, Fields...>().has_value(), member_width<Split, I, Fields...>(Size)>(std::type_identity<typename Fields::element_type>{}, element_endings<Split, traits::member_suffix_width<Split, I, Fields...>().value_or(0)>(position_type{})), ...);
      }(std::index_sequence_for<Fields...>{});
    }

    template<std::size_t Size, typename Element, std::size_t Min, std::size_t Max, typename Policy, typename Split, typename Endings>
    consteval void check_children(std::type_identity<list<Element, Min, Max, Policy, Split>>, Endings)
    {
      using position_type = decltype(position_endings<Split>(Endings{}));

      if constexpr (traits::is_split_policy_fixed<Split>)
        static_assert(fits<Element>(Split::size), "Split fixed: child wire size must fit a complete slot");

      check_position<Element>(position_type{});

      if constexpr (traits::is_split_policy_delimited<Split> && Max > 1)
        check_separated<Split, Element>(Endings{});

      // Without slots, only a sole element can take the whole content.
      constexpr bool end = !traits::is_split_policy_implicit<Split> || Max == 1;
      constexpr bool known = traits::is_split_policy_fixed<Split> || (Max == 1 && Size != 0);

      check_element<end, known ? member_width<Split, 0, Element>(Size) : unbounded>(std::type_identity<Element>{}, element_endings<Split, 0>(position_type{}));
    }

    // Can the container hold more than one position, so that its separator must occur?
    template<typename Policy, typename Split, typename... Fields>
    consteval bool separates(std::type_identity<tuple<Policy, Split, Fields...>>)
    {
      return sizeof...(Fields) > 1;
    }

    template<typename Element, std::size_t Min, std::size_t Max, typename Policy, typename Split>
    consteval bool separates(std::type_identity<list<Element, Min, Max, Policy, Split>>)
    {
      return Max > 1;
    }

    template<bool IndependentEnd, std::size_t Width, typename Element, typename Endings>
    consteval void check_element(std::type_identity<Element> element, Endings)
    {
      using policy_type = typename Element::size_policy_type;

      // Size policy
      static_assert(IndependentEnd || !traits::is_size_policy_to_region_end<policy_type>, "to_region_end: requires an independent end and a fixed wire suffix");
      static_assert(IndependentEnd || !traits::is_size_policy_quotable<policy_type>, "quotable: requires an independent end and a fixed wire suffix");
      static_assert(Width == unbounded || fits<Element>(Width), "Element: must be able to fill the width its container leaves");
      static_assert(Width == unbounded || !traits::is_size_policy_to_region_end<policy_type>, "to_region_end: the schema fixes the width here, so the element must state it with size::fixed");

      if constexpr (traits::is_size_policy_dynamic<policy_type>)
        static_assert(content_size<Element>::size().minimum <= size_limit<policy_type::payload_size_field_size, typename policy_type::codec_type>(), "dynamic: prefix must be able to state the smallest content size");

      if constexpr (traits::is_enum<Element> && traits::is_size_policy_to_region_end<policy_type>)
        static_assert(!cases_contain<Element>(Endings{}), "enumeration: case must not contain a sequence that may end it");

      if constexpr (traits::is_tuple<Element> || traits::is_list<Element>)
      {
        using split_type = typename Element::split_policy_type;
        using content_type = decltype(content_endings<policy_type>(Endings{}));

        constexpr auto size = content_width<policy_type>(Width);
        static_assert(size == unbounded || content_size<Element>::accepts(size), "Container: elements must be able to fill the known content size");

        // A single position never needs its separator.
        if constexpr (traits::is_split_policy_delimited<split_type> && separates(std::type_identity<Element>{}))
          static_assert(!separator_conflicts<split_type>(content_type{}), "delimited: separator must not hold a sequence where it may end the container");

        check_children<size>(element, content_type{});
      }
    }

    // The marker ends a root field only if the parser searches for it there.
    template<std::size_t Index, typename Frame>
    consteval auto root_endings()
    {
      using fields_type = typename Frame::fields_type;

      constexpr auto suffix = traits::suffix_width<Index, Frame>;

      if constexpr (traits::is_open_ended<std::tuple_element_t<Index, fields_type>> && !traits::is_covered<Index, Frame> && suffix.has_value())
        return endings<ending<std::tuple_element_t<traits::position_marker<Frame>, fields_type>::sequence, *suffix>>{};
      else
        return endings<>{};
    }

    template<typename... Fields>
    consteval void check_frame_elements(std::type_identity<frame<Fields...>>)
    {
      [&]<std::size_t... I>(std::index_sequence<I...>)
      {
        ([&]
        {
          if constexpr (traits::is_field<Fields>)
            check_element<traits::suffix_width<I, frame<Fields...>>.has_value(), unbounded>(std::type_identity<typename Fields::element_type>{}, root_endings<I, frame<Fields...>>());
        }(), ...);
      }(std::index_sequence_for<Fields...>{});
    }
    // =================

    // Messages section
    template<typename T, auto Value>
    concept holds = std::convertible_to<decltype(Value), T> && requires { typename std::integral_constant<T, T{Value}>; };

    // Can the parsed field ever have this value?
    template<auto Value, typename T, typename Policy, typename Codec>
    consteval bool can_hold(std::type_identity<value<T, Policy, Codec>>)
    {
      return holds<T, Value>;
    }

    template<auto Value, typename T, typename Policy, typename... Cases>
    consteval bool can_hold(std::type_identity<enumeration<T, Policy, Cases...>>)
    {
      if constexpr (holds<T, Value>)
        return ((Cases::value == T{Value}) || ...);
      else
        return false;
    }

    template<typename... Fields, auto Id, auto Value>
    consteval void check_match(std::type_identity<frame<Fields...>>, std::type_identity<match::equals<Id, Value>>)
    {
      constexpr auto key = traits::position_id<Id, frame<Fields...>>;

      static_assert(key != traits::npos, "equals: must name a field of the frame");

      if constexpr (key != traits::npos)
      {
        using element_type = typename std::tuple_element_t<key, std::tuple<Fields...>>::element_type;

        static_assert(key < traits::position_contents<frame<Fields...>>, "equals: field must precede contents");
        static_assert(traits::is_value<element_type> || traits::is_enum<element_type>, "equals: field must be a value or an enumeration");

        if constexpr (traits::is_value<element_type> || traits::is_enum<element_type>)
        {
          static_assert(std::integral<typename element_type::value_type> || std::is_enum_v<typename element_type::value_type>, "equals: field must have an integral or enumeration type");
          static_assert(can_hold<Value>(std::type_identity<element_type>{}), "equals: field can never hold this value");
        }
      }
    }

    template<typename... Fields, typename... Conditions>
    consteval void check_match(std::type_identity<frame<Fields...>> root, std::type_identity<match::all<Conditions...>>)
    {
      (check_match(root, std::type_identity<Conditions>{}), ...);
    }

    template<typename... Fields>
    consteval void check_match(std::type_identity<frame<Fields...>>, std::type_identity<match::always>)
    {

    }

    // The parser reads a message like an implicit tuple in the region of contents.
    template<typename... Fields, typename Policy, typename... Members>
    consteval void check_message_elements(std::type_identity<frame<Fields...>>, std::type_identity<content<Policy, Members...>>)
    {
      constexpr auto contents = traits::position_contents<frame<Fields...>>;

      using endings_type = decltype(root_endings<contents, frame<Fields...>>());

      [&]<std::size_t... I>(std::index_sequence<I...>)
      {
        (check_element<traits::suffix_width<contents, frame<Fields...>>.has_value() && traits::member_suffix_width<split::implicit, I, Members...>().has_value(), unbounded>(std::type_identity<typename Members::element_type>{}, element_endings<split::implicit, traits::member_suffix_width<split::implicit, I, Members...>().value_or(0)>(endings_type{})), ...);
      }(std::index_sequence_for<Members...>{});
    }

    template<typename... Fields, typename Policy, typename... Members>
    consteval void check_message_length(std::type_identity<frame<Fields...>>, std::type_identity<content<Policy, Members...>>)
    {
      constexpr auto length = traits::position_length<frame<Fields...>>;
      constexpr auto contents = traits::position_contents<frame<Fields...>>;

      if constexpr (length != traits::npos)
      {
        using length_type = std::tuple_element_t<length, std::tuple<Fields...>>;

        if constexpr (length_type::from <= contents && contents <= length_type::to)
          static_assert(join(measure_fields<Fields...>(length_type::from, length_type::to + 1), measure_fields<Members...>(0, sizeof...(Members))).minimum <= size_limit<length_type::size_policy_type::size, typename length_type::codec_type>(), "field length: codec must be able to state the smallest range size");
      }
    }

    template<typename... Fields, typename Policy, typename... Members>
    consteval void check_message(std::type_identity<frame<Fields...>> root, std::type_identity<content<Policy, Members...>> message)
    {
      constexpr auto frame_size = measure_fields<Fields...>(0, sizeof...(Fields));
      constexpr auto message_size = measure_fields<Members...>(0, sizeof...(Members));

      static_assert(frame_size.minimum > 0 || message_size.minimum > 0,        "frame: must occupy at least one byte");
      static_assert(polyglot::detail::has_unique_ids<Fields..., Members...>(), "contents: message field IDs must differ from those of the frame");

      check_match(root, std::type_identity<Policy>{});
      check_message_elements(root, message);
      check_message_length(root, message);
    }

    template<typename... Fields, typename... Messages>
    consteval void check_messages(std::type_identity<frame<Fields...>> root, std::type_identity<contents<Messages...>>)
    {
      (check_message(root, std::type_identity<Messages>{}), ...);
    }
    // ================
  }

  template<typename... Fields>
  consteval void validate_structure(std::type_identity<frame<Fields...>>)
  {
    using frame_type = frame<Fields...>;
    (void)sizeof(frame_type);

    // Frame fields
    constexpr std::size_t top_field_count = sizeof...(Fields);

    static_assert(top_field_count > 0,  "frame: must contain at least one field");

    constexpr auto count_start     = (std::size_t{0} + ... + static_cast<std::size_t>(traits::is_start<Fields>));
    constexpr auto count_stop      = (std::size_t{0} + ... + static_cast<std::size_t>(traits::is_stop<Fields>));
    constexpr auto count_delimiter = (std::size_t{0} + ... + static_cast<std::size_t>(traits::is_delimiter<Fields>));
    constexpr auto count_length    = (std::size_t{0} + ... + static_cast<std::size_t>(traits::is_length<Fields>));
    constexpr auto count_checksum  = (std::size_t{0} + ... + static_cast<std::size_t>(traits::is_checksum<Fields>));
    constexpr auto count_contents  = (std::size_t{0} + ... + static_cast<std::size_t>(traits::is_contents<Fields>));

    static_assert(count_start <= 1,     "frame: at most one start field is allowed");
    static_assert(count_stop <= 1,      "frame: at most one stop field is allowed");
    static_assert(count_delimiter <= 1, "frame: at most one delimiter field is allowed");
    static_assert(count_length <= 1,    "frame: at most one length field is allowed");
    static_assert(count_checksum <= 1,  "frame: at most one checksum field is allowed");
    static_assert(count_contents <= 1,  "frame: at most one contents is allowed");

    // Field IDs
    static_assert(polyglot::detail::has_unique_ids<Fields...>(), "frame: field IDs must be unique");

    if constexpr (top_field_count > 0 && ((traits::is_field<Fields> || traits::is_contents<Fields> || traits::is_framing<Fields>) && ...))
    {
      // Marker order
      constexpr auto pos_start     = traits::position_start<frame_type>;
      constexpr auto pos_stop      = traits::position_stop<frame_type>;
      constexpr auto pos_delimiter = traits::position_delimiter<frame_type>;

      static_assert(count_start == 0 || pos_start == 0,                                   "frame: start must be first");
      static_assert(count_delimiter == 0 || pos_delimiter + 1 == top_field_count,         "frame: delimiter must be last");
      static_assert(count_stop == 0 || pos_stop + 1 + count_delimiter == top_field_count, "frame: stop must be last before an optional delimiter");

      // Length and checksum ranges
      if constexpr (count_length == 1)
      {
        constexpr auto pos_length = traits::position_length<frame_type>;
        constexpr auto length_range = traits::range<pos_length, Fields...>();

        static_assert(length_range.first < top_field_count,  "field length: from must refer to an existing zero-based field position");
        static_assert(length_range.second < top_field_count, "field length: to must refer to an existing zero-based field position");

        using length_type = std::tuple_element_t<pos_length, std::tuple<Fields...>>;
        static_assert(measure_fields<Fields...>(length_type::from, length_type::to + 1).minimum <= size_limit<length_type::size_policy_type::size, typename length_type::codec_type>(), "field length: codec must be able to state the smallest range size");
      }

      if constexpr (count_checksum == 1)
      {
        constexpr auto pos_checksum = traits::position_checksum<frame_type>;
        constexpr auto checksum_range = traits::range<pos_checksum, Fields...>();

        static_assert(checksum_range.first < top_field_count,                                           "field checksum: from must refer to an existing zero-based field position");
        static_assert(checksum_range.second < top_field_count,                                          "field checksum: to must refer to an existing zero-based field position");
        static_assert(!(checksum_range.first <= pos_checksum && pos_checksum <= checksum_range.second), "field checksum: range must not include the checksum field");
      }

      // Field boundaries and nested elements
      detail::check_frame_elements(std::type_identity<frame_type>{});

      // The width of contents is unknown here, so each message is checked together with the frame.
      static_assert(count_contents > 0 || measure_fields<Fields...>(0, top_field_count).minimum > 0, "frame: must occupy at least one byte");

      // Messages
      if constexpr (count_contents == 1)
        detail::check_messages(std::type_identity<frame_type>{}, std::type_identity<std::tuple_element_t<traits::position_contents<frame_type>, std::tuple<Fields...>>>{});
    }
  }
}
