#pragma once

#include <cstddef>
#include <type_traits>
#include <utility>
#include <concepts>
#include <algorithm>
#include <ranges>
#include <tuple>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/fields/elements.hpp>
#include <polyglot/schema/fields/framing.hpp>
#include <polyglot/schema/frame.hpp>

#include <polyglot/schema/policy/match.hpp>
#include <polyglot/schema/policy/size.hpp>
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
    struct scans {};

    template<auto... Sequences>
    consteval bool conflicts(const auto& sequence, scans<Sequences...>)
    {
      return (!std::ranges::search(sequence, Sequences).empty() || ...);
    }

    // Does any case of the enumeration contain a sequence that ends its region too early?
    template<typename Element, typename Scan>
    consteval bool cases_conflict(Scan scans)
    {
      for (const auto& entry : Element::entries)
        if (conflicts(entry.sequence, scans))
          return true;

      return false;
    }

    // An enclosure hides the content of an element from every sequence around it.
    template<typename Policy, auto... Sequences>
    consteval auto around_content(scans<Sequences...>)
    {
      if constexpr (traits::is_size_policy_quoted<Policy> || traits::is_size_policy_quotable<Policy>)
        return scans<>{};
      else
        return scans<Sequences...>{};
    }

    template<typename Policy, auto... Sequences>
    consteval auto with_terminator(scans<Sequences...>)
    {
      if constexpr (traits::is_size_policy_terminated<Policy>)
        return scans<Sequences..., Policy::terminator_sequence>{};
      else
        return scans<Sequences...>{};
    }

    template<typename Split, auto... Sequences>
    consteval auto with_separator(scans<Sequences...>)
    {
      if constexpr (traits::is_split_policy_delimited<Split>)
        return scans<Sequences..., Split::sequence>{};
      else
        return scans<Sequences...>{};
    }

    // An opening marker is tested first, so it hides a sequence that starts with it where the element starts.
    template<typename Element>
    consteval bool opens_with(const auto& sequence)
    {
      using policy_type = typename Element::size_policy_type;

      if constexpr (traits::is_size_policy_quoted<policy_type> || traits::is_size_policy_quotable<policy_type>)
        return std::ranges::any_of(policy_type::quotes, [&](const size::active_quote& quote) { return std::ranges::mismatch(quote.open, sequence).in1 == quote.open.end(); });
      else
        return false;
    }

    // The sequences that the container itself tests for where one of its elements starts.
    template<typename Element, typename Policy, typename Split, bool TestsEnd, bool Separates>
    consteval void check_opening_markers()
    {
      if constexpr (Separates && traits::is_split_policy_delimited<Split>)
        static_assert(!opens_with<Element>(Split::sequence), "quote: separator or terminator must not start with an opening marker");

      if constexpr (TestsEnd && traits::is_size_policy_terminated<Policy>)
        static_assert(!opens_with<Element>(Policy::terminator_sequence), "quote: separator or terminator must not start with an opening marker");
    }
    // =================

    // Traversal section
    // Width and Size are the exact wire and content widths when the schema alone establishes them, or unbounded.
    template<bool IndependentEnd, std::size_t Width, typename Element, typename Scan>
    consteval void check_element(std::type_identity<Element>, Scan);

    template<std::size_t Size, typename Policy, typename Split, typename... Fields, typename Scan>
    consteval void check_children(std::type_identity<tuple<Policy, Split, Fields...>>, Scan)
    {
      if constexpr (traits::is_split_policy_fixed<Split>)
        static_assert((traits::fits<Fields>(Split::size) && ...), "Split fixed: child wire size must fit a complete slot");

      // Without a separator, a tuple tests for its end only after its last member.
      (check_opening_markers<Fields, Policy, Split, traits::is_split_policy_delimited<Split>, (sizeof...(Fields) > 1)>(), ...);

      []<std::size_t... I>(std::index_sequence<I...>)
      {
        (check_element<traits::independent_end<Split, I, Fields...>(), traits::member_width<Split, I, Fields...>(Size)>(std::type_identity<typename Fields::element_type>{}, Scan{}), ...);
      }(std::index_sequence_for<Fields...>{});
    }

    template<std::size_t Size, typename Element, std::size_t Min, std::size_t Max, typename Policy, typename Split, typename Scan>
    consteval void check_children(std::type_identity<list<Element, Min, Max, Policy, Split>>, Scan)
    {
      if constexpr (traits::is_split_policy_fixed<Split>)
        static_assert(traits::fits<Element>(Split::size), "Split fixed: child wire size must fit a complete slot");

      check_opening_markers<Element, Policy, Split, true, (Max > 1)>();

      // Without slots, only a sole element can take the whole content.
      constexpr bool end = !traits::is_split_policy_implicit<Split> || Max == 1;
      constexpr bool known = traits::is_split_policy_fixed<Split> || (Max == 1 && Size != 0);

      check_element<end, known ? traits::member_width<Split, 0, Element>(Size) : traits::unbounded>(std::type_identity<Element>{}, Scan{});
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

    template<bool IndependentEnd, std::size_t Width, typename Element, typename Scan>
    consteval void check_element(std::type_identity<Element> element, Scan)
    {
      using policy_type = typename Element::size_policy_type;
      using around_type = decltype(around_content<policy_type>(Scan{}));

      // Size policy
      static_assert(IndependentEnd || !traits::is_size_policy_to_region_end<policy_type>, "to_region_end: requires an independent end and a fixed wire suffix");
      static_assert(IndependentEnd || !traits::is_size_policy_quotable<policy_type>, "quotable: requires an independent end and a fixed wire suffix");
      static_assert(Width == traits::unbounded || traits::fits<Element>(Width), "Element: must be able to fill the width its container leaves");

      if constexpr (traits::is_size_policy_dynamic<policy_type>)
        static_assert(traits::content_size<Element>::size().minimum <= traits::size_limit<policy_type::payload_size_field_size, decltype(policy_type::codec)>(), "dynamic: prefix must be able to state the smallest content size");

      if constexpr (traits::is_size_policy_terminated<policy_type>)
        static_assert(!conflicts(policy_type::terminator_sequence, Scan{}), "terminated: terminator conflicts with a sequence scanned around it");

      if constexpr (traits::is_enum<Element>)
        static_assert(!cases_conflict<Element>(around_type{}), "enumeration: case conflicts with a sequence scanned around it");

      if constexpr (traits::is_tuple<Element> || traits::is_list<Element>)
      {
        using split_type = typename Element::split_policy_type;
        using content_type = decltype(with_terminator<policy_type>(around_type{}));

        constexpr auto size = traits::content_width<policy_type>(Width);
        static_assert(size == traits::unbounded || traits::content_size<Element>::accepts(size), "Container: elements must be able to fill the known content size");

        // A single position never needs its separator.
        if constexpr (traits::is_split_policy_delimited<split_type> && separates(std::type_identity<Element>{}))
          static_assert(!conflicts(split_type::sequence, content_type{}), "delimited: separator conflicts with a sequence scanned around it");

        // Nested elements retain every enclosing raw scan.
        check_children<size>(element, with_separator<split_type>(content_type{}));
      }
    }

    // The marker scan starts at the first field it ends and passes over every field before the marker.
    template<std::size_t Index, typename... Fields>
    consteval auto collect_frame_scans(std::type_identity<frame<Fields...>>)
    {
      constexpr auto marker = traits::position_marker<frame<Fields...>>;
      constexpr auto scanned = []<std::size_t... I>(std::index_sequence<I...>) { return ((I <= Index && marker != traits::npos && traits::field_boundary<I, frame<Fields...>>.end_field == marker) || ...); }(std::index_sequence_for<Fields...>{});

      if constexpr (scanned && Index < marker)
        return scans<std::tuple_element_t<marker, std::tuple<Fields...>>::sequence>{};
      else
        return scans<>{};
    }

    template<typename... Fields>
    consteval void check_frame_elements(std::type_identity<frame<Fields...>> root)
    {
      [&]<std::size_t... I>(std::index_sequence<I...>)
      {
        ([&]
        {
          if constexpr (traits::is_field<Fields>)
            check_element<traits::field_boundary<I, frame<Fields...>>.end_field != traits::npos, traits::unbounded>(std::type_identity<typename Fields::element_type>{}, collect_frame_scans<I>(root));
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
          static_assert(std::integral<typename element_type::element_type> || std::is_enum_v<typename element_type::element_type>, "equals: field must have an integral or enumeration type");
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

    // A marker scan that starts in one of the first Count fields of a message passes over everything before the marker.
    template<std::size_t Count, typename Message, typename... Fields>
    consteval auto collect_message_scans(std::type_identity<frame<Fields...>>)
    {
      constexpr auto marker = traits::position_marker<frame<Fields...>>;
      constexpr auto scanned = []<std::size_t... I>(std::index_sequence<I...>) { return ((marker != traits::npos && traits::message_boundary<I, Message, frame<Fields...>>.end_field == marker) || ...); }(std::make_index_sequence<Count>{});

      if constexpr (scanned)
        return scans<std::tuple_element_t<marker, std::tuple<Fields...>>::sequence>{};
      else
        return scans<>{};
    }

    template<typename... Fields, typename Policy, typename... Members>
    consteval void check_message_elements(std::type_identity<frame<Fields...>> root, std::type_identity<content<Policy, Members...>>)
    {
      using frame_type = frame<Fields...>;
      using message_type = content<Policy, Members...>;

      [&]<std::size_t... I>(std::index_sequence<I...>)
      {
        (check_element<traits::message_boundary<I, message_type, frame_type>.end_field != traits::npos, traits::unbounded>(std::type_identity<typename Members::element_type>{}, collect_message_scans<I + 1, message_type>(root)), ...);
      }(std::index_sequence_for<Members...>{});

      // The frame fields between contents and the marker lie behind the same scan.
      [&]<std::size_t... I>(std::index_sequence<I...>)
      {
        ([&]
        {
          if constexpr (traits::is_field<Fields> && I > traits::position_contents<frame_type>)
            check_element<traits::field_boundary<I, frame_type>.end_field != traits::npos, traits::unbounded>(std::type_identity<typename Fields::element_type>{}, collect_message_scans<sizeof...(Members), message_type>(root));
        }(), ...);
      }(std::index_sequence_for<Fields...>{});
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
          static_assert(traits::detail::join(traits::measure_fields<Fields...>(length_type::from, length_type::to + 1), traits::measure_fields<Members...>(0, sizeof...(Members))).minimum <= traits::size_limit<length_type::size_policy_type::size, decltype(length_type::codec)>(), "field length: codec must be able to state the smallest range size");
      }
    }

    template<typename... Fields, typename Policy, typename... Members>
    consteval void check_message(std::type_identity<frame<Fields...>> root, std::type_identity<content<Policy, Members...>> message)
    {
      constexpr auto frame_size = traits::measure_fields<Fields...>(0, sizeof...(Fields));
      constexpr auto message_size = traits::measure_fields<Members...>(0, sizeof...(Members));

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
        static_assert(traits::measure_fields<Fields...>(length_type::from, length_type::to + 1).minimum <= traits::size_limit<length_type::size_policy_type::size, decltype(length_type::codec)>(), "field length: codec must be able to state the smallest range size");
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
      static_assert(count_contents > 0 || traits::measure_fields<Fields...>(0, top_field_count).minimum > 0, "frame: must occupy at least one byte");

      // Messages
      if constexpr (count_contents == 1)
        detail::check_messages(std::type_identity<frame_type>{}, std::type_identity<std::tuple_element_t<traits::position_contents<frame_type>, std::tuple<Fields...>>>{});
    }
  }
}
