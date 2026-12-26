#pragma once

#include <cstdint>
#include <type_traits>
#include <algorithm>
#include <array>
#include <span>

#include <polyglot/schema/policy/size.hpp>

#include "first_member.hpp"
#include "size_policy.hpp"


namespace polyglot::traits
{
  namespace detail
  {
    template<typename Element>
    consteval auto find_openings()
    {
      using storage_type = std::span<const std::uint8_t>;

      if constexpr (std::is_void_v<Element>)
        return std::array<storage_type, 0>{};
      else
      {
        using policy_type = typename Element::size_policy_type;

        constexpr auto inner = find_openings<traits::first_member<Element>>();

        if constexpr (is_size_policy_quoted<policy_type> || is_size_policy_quotable<policy_type>)
        {
          std::array<storage_type, policy_type::quotes.size() + inner.size()> result{};

          const auto rest = std::ranges::transform(policy_type::quotes, result.begin(), &size::active_quote::open).out;
          std::ranges::copy(inner, rest);

          return result;
        }
        else
          return inner;
      }
    }
  }

  // The markers that may open an enclosure where the element starts: its own and those of its first members.
  template<typename Element>
  inline constexpr auto openings = detail::find_openings<Element>();
}
