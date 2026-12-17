#pragma once

#include <cstddef>
#include <type_traits>
#include <utility>
#include <algorithm>
#include <array>
#include <tuple>

#include <polyglot/schema/fields.hpp>
#include <polyglot/schema/traits.hpp>


namespace polyglot::schema::check
{
  namespace detail
  {
    template<typename A, typename B>
    inline constexpr bool same_id = false;

    template<auto ID, typename PolicyA, typename PolicyB>
    inline constexpr bool same_id<field::Bytes<ID, PolicyA>, field::Bytes<ID, PolicyB>> = true;

    template<auto ID, typename ValueA, typename PolicyA, typename CodecA, typename ValueB, typename PolicyB, typename CodecB>
    inline constexpr bool same_id<field::Value<ValueA, ID, PolicyA, CodecA>, field::Value<ValueB, ID, PolicyB, CodecB>> = true;

    template<auto ID, typename ValueA, typename SizePolicyA, typename... CasesA, typename ValueB, typename SizePolicyB, typename... CasesB>
    inline constexpr bool same_id<field::Enum<ValueA, ID, SizePolicyA, CasesA...>, field::Enum<ValueB, ID, SizePolicyB, CasesB...>> = true;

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
    constexpr std::size_t field_count = sizeof...(Fields);
    constexpr bool fields_supported = ((traits::is_start<Fields>     || traits::is_stop<Fields>         ||
                                        traits::is_delimiter<Fields> || traits::is_length_field<Fields> ||
                                        traits::is_checksum<Fields>  || traits::is_bytes<Fields>        ||
                                        traits::is_value<Fields>     || traits::is_enum<Fields>) && ...);

    static_assert(field_count > 0,  "Frame: must contain at least one field");
    static_assert(fields_supported, "Frame: contains an unsupported field type");

    if constexpr (field_count > 0 && fields_supported)
    {
      static_assert(([]
      {
        if constexpr (traits::is_size_policy_fixed<typename Fields::SizePolicy>)
          return Fields::SizePolicy::size != 0;
        else
          return true;
      }() || ...), "Frame: wire size must not be zero");

      constexpr auto count_start          = (std::size_t{0} + ... + static_cast<std::size_t>(traits::is_start<Fields>));
      constexpr auto count_stop           = (std::size_t{0} + ... + static_cast<std::size_t>(traits::is_stop<Fields>));
      constexpr auto count_delimiter      = (std::size_t{0} + ... + static_cast<std::size_t>(traits::is_delimiter<Fields>));
      constexpr auto count_length         = (std::size_t{0} + ... + static_cast<std::size_t>(traits::is_length_field<Fields>));
      constexpr auto count_checksum       = (std::size_t{0} + ... + static_cast<std::size_t>(traits::is_checksum<Fields>));
      constexpr auto count_size_remaining = (std::size_t{0} + ... + static_cast<std::size_t>(traits::is_size_policy_remaining<typename Fields::SizePolicy>));

      static_assert(count_start <= 1,                               "Frame: at most one Start field is allowed");
      static_assert(count_stop <= 1,                                "Frame: at most one Stop field is allowed");
      static_assert(count_delimiter <= 1,                           "Frame: at most one Delimiter field is allowed");
      static_assert(count_length <= 1,                              "Frame: at most one Length field is allowed");
      static_assert(count_checksum <= 1,                            "Frame: at most one Checksum field is allowed");
      static_assert(detail::unique_bytes_ids<Fields...>,            "Frame: Bytes field IDs must be unique");
      static_assert(detail::unique_value_ids<Fields...>,            "Frame: Value field IDs must be unique");
      static_assert(detail::unique_enum_ids<Fields...>,             "Frame: Enum field IDs must be unique");
      static_assert((detail::enum_entries_fit<Fields>() && ...),    "Field Enum: sequence exceeds fixed size");
      static_assert((detail::unique_enum_entries<Fields>() && ...), "Field Enum: values and sequences must be unique");
      static_assert(count_size_remaining <= 1,                      "Frame: at most one field with size policy Remaining is allowed");

      using FrameType = Frame<Fields...>;
      constexpr auto pos_start           = traits::position_start<FrameType>;
      constexpr auto pos_stop            = traits::position_stop<FrameType>;
      constexpr auto pos_delimiter       = traits::position_delimiter<FrameType>;
      constexpr auto pos_length          = traits::position_length<FrameType>;
      constexpr auto pos_checksum        = traits::position_checksum<FrameType>;
      constexpr auto pos_first_remaining = traits::position(std::array<bool, sizeof...(Fields)>{traits::is_size_policy_remaining<typename Fields::SizePolicy>...});

      static_assert(count_start == 0 || pos_start == 0,                               "Frame: Start must be first");
      static_assert(count_delimiter == 0 || pos_delimiter + 1 == field_count,         "Frame: Delimiter must be last");
      static_assert(count_stop == 0 || pos_stop + 1 + count_delimiter == field_count, "Frame: Stop must be last before an optional Delimiter");

      constexpr auto length_range = traits::range<pos_length, Fields...>();

      static_assert(count_length == 0 || length_range.first < field_count,          "Field Length: from must refer to an existing zero-based field position");
      static_assert(count_length == 0 || length_range.second < field_count,         "Field Length: to must refer to an existing zero-based field position");
      static_assert(count_length == 0 || length_range.first <= length_range.second, "Field Length: from must not follow to");

      constexpr auto checksum_range = traits::range<pos_checksum, Fields...>();

      static_assert(count_checksum == 0 || checksum_range.first < field_count,                                               "Field Checksum: from must refer to an existing zero-based field position");
      static_assert(count_checksum == 0 || checksum_range.second < field_count,                                              "Field Checksum: to must refer to an existing zero-based field position");
      static_assert(count_checksum == 0 || checksum_range.first <= checksum_range.second,                                    "Field Checksum: from must not follow to");
      static_assert(count_checksum == 0 || !(checksum_range.first <= pos_checksum && pos_checksum <= checksum_range.second), "Field Checksum: range must not include the Checksum field");

      constexpr std::array<bool, field_count> is_fixed{traits::is_size_policy_fixed<typename Fields::SizePolicy>...};
      if constexpr (pos_first_remaining != traits::npos)
      {
        static_assert(detail::all_fixed_after(is_fixed, pos_first_remaining), "Frame: only Fixed fields may follow Remaining");

        if constexpr (count_stop == 0 && count_delimiter == 0)
        {
          static_assert(count_length == 1, "Frame: Remaining without Stop or Delimiter requires Length");

          if constexpr (count_length == 1)
          {
            static_assert(pos_length < pos_first_remaining,                                                        "Field Length: must precede Remaining when defining its boundary");
            static_assert(length_range.first <= pos_first_remaining && pos_first_remaining <= length_range.second, "Field Length: range must include Remaining when defining its boundary");
          }
        }
      }
    }
  }
}
