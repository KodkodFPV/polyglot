#pragma once

#include <cstddef>
#include <tuple>

#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/frame.hpp>

#include <polyglot/schema/traits/identity.hpp>
#include <polyglot/schema/traits/position.hpp>
#include <polyglot/schema/traits/size_policy.hpp>
#include <polyglot/schema/traits/wire_size.hpp>


namespace polyglot::traits
{
  // The terminal marker a root region end can be scanned for: stop, or delimiter when there is no stop.
  template<typename T>
  inline constexpr std::size_t position_marker = npos;

  template<typename... Fields>
  inline constexpr std::size_t position_marker<frame<Fields...>> = position_stop<frame<Fields...>> != npos ? position_stop<frame<Fields...>> : position_delimiter<frame<Fields...>>;

  // How the region of a root field ends, as far as the schema establishes it.
  struct boundary
  {
    std::size_t end_field = npos; // The length or scanned marker that supplies the end; npos when the field ends itself.
    std::size_t reserved  = 0;    // Wire bytes before that end that belong to the following fields.
  };

  namespace detail
  {
    // One past the last field of a preceding length range that covers the field at Index, or npos.
    template<std::size_t Index, typename... Fields>
    consteval std::size_t find_length_end()
    {
      constexpr auto length = position_length<frame<Fields...>>;

      if constexpr (length != npos && length < Index)
      {
        using length_type = std::tuple_element_t<length, std::tuple<Fields...>>;

        if (length_type::from <= Index && Index <= length_type::to)
          return length_type::to + 1;
      }

      return npos;
    }

    // The boundary of a field with this policy at the frame position Index. Within is what follows it there,
    // before the next frame field.
    template<typename Policy, std::size_t Index, typename... Fields>
    consteval boundary find_boundary(wire_size within)
    {
      constexpr auto length = position_length<frame<Fields...>>;
      constexpr auto marker = position_marker<frame<Fields...>>;
      constexpr auto length_end = find_length_end<Index, Fields...>();

      // Other policies find their own end; a covering length only limits it.
      if constexpr (!is_size_policy_open_ended<Policy>)
        return {length_end != npos ? length : npos, 0};

      // An open-ended field takes its end from the covering length, then from the marker. The fields before that end
      // must have a known size, which is never the case for an npos end.
      if (const auto following = join(within, measure_fields<split::implicit, Fields...>(Index + 1, length_end)); following.exact)
        return {length, following.minimum};

      if (const auto following = join(within, measure_fields<split::implicit, Fields...>(Index + 1, marker)); following.exact)
        return {marker, following.minimum};

      return {};
    }
  }

  template<std::size_t Index, typename T>
  inline constexpr boundary field_boundary{};

  // Contents has no boundary of its own, because each field of a message has one.
  template<std::size_t Index, typename... Fields>
    requires (Index != position_contents<frame<Fields...>>)
  inline constexpr boundary field_boundary<Index, frame<Fields...>> = detail::find_boundary<typename std::tuple_element_t<Index, std::tuple<Fields...>>::size_policy_type, Index, Fields...>({0, 0, true});

  // The same for the field at Index of a message, as if its fields stood in the frame in place of contents.
  template<std::size_t Index, typename Message, typename T>
  inline constexpr boundary message_boundary{};

  template<std::size_t Index, typename Policy, typename... Members, typename... Fields>
  inline constexpr boundary message_boundary<Index, content<Policy, Members...>, frame<Fields...>> = detail::find_boundary<typename std::tuple_element_t<Index, std::tuple<Members...>>::size_policy_type, position_contents<frame<Fields...>>, Fields...>(measure_fields<split::implicit, Members...>(Index + 1, sizeof...(Members)));
}
