#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <algorithm>
#include <array>
#include <span>
#include <tuple>

#include <polyglot/schema/policy/size.hpp>

#include "first_members.hpp"
#include "size_policy.hpp"


namespace polyglot::traits
{
  namespace detail
  {
    using byte_view = std::span<const std::uint8_t>;

    template<std::size_t... Sizes>
    consteval auto concat(const std::array<byte_view, Sizes>&... parts)
    {
      std::array<byte_view, (std::size_t{0} + ... + Sizes)> result{};

      [[maybe_unused]] auto end = result.begin();
      ((end = std::ranges::copy(parts, end).out), ...);

      return result;
    }

    template<typename Element>
    consteval auto find_openings()
    {
      using policy_type = typename Element::size_policy_type;

      const auto inner = []<typename... Members>(std::type_identity<std::tuple<Members...>>) { return concat(find_openings<Members>()...); }(std::type_identity<traits::first_members<Element>>{});

      if constexpr (is_size_policy_quoted<policy_type> || is_size_policy_quotable<policy_type>)
      {
        std::array<byte_view, policy_type::quotes.size()> own{};
        std::ranges::transform(policy_type::quotes, own.begin(), &size::active_quote::open);

        return concat(own, inner);
      }
      else
        return inner;
    }
  }

  // The markers that may open an enclosure where the element starts: its own and those of its first members.
  template<typename Element>
  inline constexpr auto openings = detail::find_openings<Element>();
}
