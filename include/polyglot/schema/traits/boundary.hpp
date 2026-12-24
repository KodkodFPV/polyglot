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
  // The terminal marker a root region end can be scanned for: Stop, or Delimiter when there is no Stop.
  template<typename T>
  inline constexpr std::size_t position_marker = npos;

  template<typename... Fields>
  inline constexpr std::size_t position_marker<Frame<Fields...>> = position_stop<Frame<Fields...>> != npos ? position_stop<Frame<Fields...>> : position_delimiter<Frame<Fields...>>;

  // How the region of a root field ends, as far as the schema establishes it.
  struct Boundary
  {
    std::size_t end_field = npos; // The Length or scanned marker that supplies the end; npos when the field ends itself.
    std::size_t reserved  = 0;    // Wire bytes before that end that belong to the following fields.
  };

  namespace detail
  {
    // One past the last field of a preceding Length range that covers the field at Index, or npos.
    template<std::size_t Index, typename... Fields>
    consteval std::size_t covering_length_end()
    {
      constexpr auto length = position_length<Frame<Fields...>>;

      if constexpr (length != npos && length < Index)
      {
        using Length = std::tuple_element_t<length, std::tuple<Fields...>>;

        if (Length::from <= Index && Index <= Length::to)
          return Length::to + 1;
      }

      return npos;
    }

    // The boundary of a field with this policy at the frame position Index. Within is what follows it there,
    // before the next frame field.
    template<typename Policy, std::size_t Index, typename... Fields>
    consteval Boundary boundary(WireSize within)
    {
      constexpr auto length = position_length<Frame<Fields...>>;
      constexpr auto marker = position_marker<Frame<Fields...>>;
      constexpr auto length_end = covering_length_end<Index, Fields...>();

      // Other policies find their own end; a covering Length only limits it.
      if constexpr (!is_size_policy_to_region_end<Policy>)
        return {length_end != npos ? length : npos, 0};

      // ToRegionEnd takes its end from the covering Length, then from the marker. The fields before that end
      // must have a known size, which is never the case for an npos end.
      if (const auto following = join(within, wire_sizes<split::Implicit, Fields...>(Index + 1, length_end)); following.exact)
        return {length, following.minimum};

      if (const auto following = join(within, wire_sizes<split::Implicit, Fields...>(Index + 1, marker)); following.exact)
        return {marker, following.minimum};

      return {};
    }
  }

  template<std::size_t Index, typename T>
  inline constexpr Boundary boundary{};

  // Contents has no boundary of its own, because each field of a message has one.
  template<std::size_t Index, typename... Fields>
    requires (Index != position_contents<Frame<Fields...>>)
  inline constexpr Boundary boundary<Index, Frame<Fields...>> = detail::boundary<typename std::tuple_element_t<Index, std::tuple<Fields...>>::SizePolicyT, Index, Fields...>({0, 0, true});

  // The same for the field at Index of a message, as if its fields stood in the frame in place of Contents.
  template<std::size_t Index, typename Message, typename T>
  inline constexpr Boundary message_boundary{};

  template<std::size_t Index, typename Policy, typename... Members, typename... Fields>
  inline constexpr Boundary message_boundary<Index, Content<Policy, Members...>, Frame<Fields...>> = detail::boundary<typename std::tuple_element_t<Index, std::tuple<Members...>>::SizePolicyT, position_contents<Frame<Fields...>>, Fields...>(wire_sizes<split::Implicit, Members...>(Index + 1, sizeof...(Members)));
}
