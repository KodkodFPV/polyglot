#pragma once

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <array>
#include <tuple>

#include <polyglot/schema/policy/size.hpp>

#include <polyglot/schema/concepts.hpp>


namespace polyglot::split
{
  // Implicit split policy
  struct implicit {};
  // =====================

  // Fixed split policy
  template<std::size_t N>
    requires (N > 0)
  struct fixed
  {
    static constexpr std::size_t size = N;
  };
  // ==================

  // Delimited split policy
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
  struct delimited
  {
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};
  };
  // ======================

  // Quoted split policy
  using size::sequence;
  using size::quote;

  namespace detail
  {
    template<typename T>
    inline constexpr bool is_base_split = false;

    template<>
    inline constexpr bool is_base_split<implicit> = true;

    template<std::size_t N>
    inline constexpr bool is_base_split<fixed<N>> = true;

    template<auto... Bytes>
    inline constexpr bool is_base_split<delimited<Bytes...>> = true;

    template<typename SplitPolicy, typename... Quotes>
    consteval bool separator_differs_from_opens()
    {
      if constexpr (requires { SplitPolicy::sequence; })
        return (!std::ranges::equal(SplitPolicy::sequence, Quotes::open) && ...);
      else
        return true;
    }
  }

  template<typename SplitPolicy, typename... Quotes>
    requires (sizeof...(Quotes) > 0) && detail::is_base_split<SplitPolicy> && (size::detail::is_quote<Quotes> && ...)
  struct quoted
  {
    using split_policy_type = SplitPolicy;
    using storage_type = std::tuple<Quotes...>;

    [[no_unique_address]] SplitPolicy split_policy{};

    storage_type quotes{};

    static_assert(size::detail::has_unique_opens<Quotes...>(),                    "quoted: opening markers must be unique");
    static_assert(detail::separator_differs_from_opens<SplitPolicy, Quotes...>(), "quoted: separator must differ from every opening marker");
  };
  // ===================
}
