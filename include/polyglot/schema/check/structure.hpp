
#pragma once

#include <cstddef>
#include <type_traits>
#include <utility>
#include <algorithm>
#include <array>
#include <tuple>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/elements.hpp>
#include <polyglot/schema/fields/framing.hpp>
#include <polyglot/schema/traits/size_policy.hpp>
#include <polyglot/schema/traits/position.hpp>
#include <polyglot/schema/traits/range.hpp>


namespace polyglot::check
{
  namespace detail
  {
    template<typename A, typename B>
    consteval bool same_field_id()
    {
      if constexpr (traits::is_field<A> && traits::is_field<B>)
        return polyglot::detail::same_id<A::id, B::id>();
      else
        return false;
    }

    template<typename... Fields>
    consteval bool unique_frame_ids()
    {
      return ([]<typename Field>()
      {
        return (std::size_t{0} + ... + static_cast<std::size_t>(same_field_id<Field, Fields>())) <= 1;
      }.template operator()<Fields>() && ...);
    }

    template<typename A, typename B>
    inline constexpr bool same_id = false;

    template<auto ID, typename PolicyA, typename PolicyB>
    inline constexpr bool same_id<Field<ID, Bytes<PolicyA>>, Field<ID, Bytes<PolicyB>>> = true;

    template<auto ID, typename ValueA, typename PolicyA, typename CodecA, typename ValueB, typename PolicyB, typename CodecB>
    inline constexpr bool same_id<Field<ID, Value<ValueA, PolicyA, CodecA>>, Field<ID, Value<ValueB, PolicyB, CodecB>>> = true;

    template<auto ID, typename ValueA, typename SizePolicyA, typename... CasesA, typename ValueB, typename SizePolicyB, typename... CasesB>
    inline constexpr bool same_id<Field<ID, Enum<ValueA, SizePolicyA, CasesA...>>, Field<ID, Enum<ValueB, SizePolicyB, CasesB...>>> = true;

    template<typename Field, typename... Fields>
    inline constexpr std::size_t id_occurrences = (std::size_t{0} + ... + static_cast<std::size_t>(same_id<Field, Fields>));

    template<typename... Fields>
    inline constexpr bool unique_bytes_ids = ((!traits::is_bytes<Fields> || id_occurrences<Fields, Fields...> <= 1) && ...);

    template<typename... Fields>
    inline constexpr bool unique_value_ids = ((!traits::is_value<Fields> || id_occurrences<Fields, Fields...> <= 1) && ...);

    template<typename... Fields>
    inline constexpr bool unique_enum_ids = ((!traits::is_enum<Fields> || id_occurrences<Fields, Fields...> <= 1) && ...);

    template<typename Field>
    consteval bool enum_entries_fit()
    {
      if constexpr (traits::is_enum<Field>)
      {
        if constexpr (traits::is_size_policy_fixed<typename Field::SizePolicy>)
        {
          for (const auto& entry : Field::entries)
            if (entry.sequence.size() > Field::SizePolicy::size)
              return false;
        }
      }

      return true;
    }

    template<typename Field>
    consteval bool unique_enum_entries()
    {
      if constexpr (traits::is_enum<Field>)
      {
        for (std::size_t i = 0; i < Field::entries.size(); ++i)
        {
          for (std::size_t j = i + 1; j < Field::entries.size(); ++j)
          {
            if (Field::entries[i].value == Field::entries[j].value)
              return false;

            auto first = Field::entries[i].sequence;
            auto second = Field::entries[j].sequence;

            if constexpr (traits::is_size_policy_fixed<typename Field::SizePolicy>)
            {
              while (!first.empty() && first.back() == 0)
                first = first.first(first.size() - 1);
              while (!second.empty() && second.back() == 0)
                second = second.first(second.size() - 1);
            }

            if (std::ranges::equal(first, second))
              return false;
          }
        }
      }

      return true;
    }

    template<std::size_t N>
    consteval bool all_fixed_after(const std::array<bool, N>& is_fixed, std::size_t pos)
    {
      for (std::size_t i = pos + 1; i < N; ++i)
        if (!is_fixed[i])
          return false;

      return true;
    }
  }

  template<typename... Fields>
  consteval void validate_structure(std::type_identity<Frame<Fields...>>)
  {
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
    static_assert(detail::unique_frame_ids<Fields...>(), "Frame: field IDs must be unique");

    // Marker order
    using FrameType = Frame<Fields...>;
    constexpr auto pos_start     = traits::position_start<FrameType>;
    constexpr auto pos_stop      = traits::position_stop<FrameType>;
    constexpr auto pos_delimiter = traits::position_delimiter<FrameType>;

    static_assert(count_start == 0 || pos_start == 0,                                   "Frame: Start must be first");
    static_assert(count_delimiter == 0 || pos_delimiter + 1 == top_field_count,         "Frame: Delimiter must be last");
    static_assert(count_stop == 0 || pos_stop + 1 + count_delimiter == top_field_count, "Frame: Stop must be last before an optional Delimiter");

    // ToRegionEnd size policy
    constexpr auto count_size_to_region_end = (std::size_t{0} + ... + static_cast<std::size_t>(traits::is_size_policy_to_region_end<typename Fields::SizePolicyT>));
    constexpr auto pos_first_to_region_end = traits::position(std::array<bool, sizeof...(Fields)>{traits::is_size_policy_to_region_end<typename Fields::SizePolicyT>...});

    static_assert(count_size_to_region_end <= 1, "Frame: at most one field with size policy ToRegionEnd is allowed on one level");

    if constexpr (pos_first_to_region_end != traits::npos && count_stop == 0 && count_delimiter == 0)
    {
      static_assert(count_length == 1, "Frame: ToRegionEnd without Stop or Delimiter requires Length");

      if constexpr (count_length == 1)
      {
        constexpr auto pos_length = traits::position_length<FrameType>;
        constexpr auto length_range = traits::range<pos_length, Fields...>();

        static_assert(pos_length < pos_first_to_region_end,                                                        "Field Length: must precede ToRegionEnd when defining its boundary");
        static_assert(length_range.first <= pos_first_to_region_end && pos_first_to_region_end <= length_range.second, "Field Length: range must include ToRegionEnd when defining its boundary");
      }
    }

    if constexpr (pos_first_to_region_end != traits::npos)
    {
      constexpr std::array<bool, sizeof...(Fields)> is_fixed{traits::is_size_policy_fixed<typename Fields::SizePolicyT>...};

      static_assert(detail::all_fixed_after(is_fixed, pos_first_to_region_end), "Frame: only Fixed fields may follow ToRegionEnd");
    }

    // Length and Checksum ranges
    if constexpr (count_length == 1)
    {
      constexpr auto pos_length = traits::position_length<FrameType>;
      constexpr auto length_range = traits::range<pos_length, Fields...>();

      static_assert(length_range.first < top_field_count,  "Field Length: from must refer to an existing zero-based field position");
      static_assert(length_range.second < top_field_count, "Field Length: to must refer to an existing zero-based field position");
    }

    if constexpr (count_checksum == 1)
    {
      constexpr auto pos_checksum = traits::position_checksum<FrameType>;
      constexpr auto checksum_range = traits::range<pos_checksum, Fields...>();

      static_assert(checksum_range.first < top_field_count,                                           "Field Checksum: from must refer to an existing zero-based field position");
      static_assert(checksum_range.second < top_field_count,                                          "Field Checksum: to must refer to an existing zero-based field position");
      static_assert(!(checksum_range.first <= pos_checksum && pos_checksum <= checksum_range.second), "Field Checksum: range must not include the Checksum field");
    }
  }
}
