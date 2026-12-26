#pragma once

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <array>
#include <span>
#include <tuple>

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
  template<auto... Bytes>
    requires concepts::byte_sequence<Bytes...>
  struct sequence
  {
    using storage_type = std::array<std::uint8_t, sizeof...(Bytes)>;

    static constexpr storage_type value{Bytes...};
  };

  namespace detail
  {
    template<typename T>
    inline constexpr bool is_sequence = false;

    template<auto... Bytes>
    inline constexpr bool is_sequence<sequence<Bytes...>> = true;

    template<typename Close, typename Escape>
    consteval bool starts_with_doubled_escape()
    {
      constexpr std::span<const std::uint8_t> close{Close::value};
      constexpr std::span<const std::uint8_t> escape{Escape::value};

      if (escape.empty() || close.size() < 2 * escape.size())
        return false;

      return std::ranges::equal(close.first(escape.size()), escape) && std::ranges::equal(close.subspan(escape.size(), escape.size()), escape);
    }
  }

  // The sequences of a quote without its type.
  struct active_quote
  {
    std::span<const std::uint8_t> open;
    std::span<const std::uint8_t> close;
    std::span<const std::uint8_t> escape;
  };

  // Open starts an enclosure and Close ends it. Escape makes the Close or Escape after it content; without one, nothing does.
  template<typename Open, typename Close, typename Escape = sequence<>>
    requires detail::is_sequence<Open> && detail::is_sequence<Close> && detail::is_sequence<Escape>
  struct quote
  {
    template<std::size_t N>
    using storage_type = std::array<std::uint8_t, N>;

    static constexpr storage_type<Open::value.size()>   open   = Open::value;
    static constexpr storage_type<Close::value.size()>  close  = Close::value;
    static constexpr storage_type<Escape::value.size()> escape = Escape::value;

    static constexpr active_quote active{open, close, escape};

    static_assert(!Open::value.empty(),                                 "quote: opening marker must not be empty");
    static_assert(!Close::value.empty(),                                "quote: closing marker must not be empty");
    static_assert(!detail::starts_with_doubled_escape<Close, Escape>(), "quote: closing marker must not start with its doubled escape");
  };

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

    template<typename T>
    inline constexpr bool is_quote = false;

    template<typename Open, typename Close, typename Escape>
    inline constexpr bool is_quote<quote<Open, Close, Escape>> = true;

    template<typename... Quotes>
    consteval bool has_unique_opens()
    {
      constexpr std::array<std::span<const std::uint8_t>, sizeof...(Quotes)> opens{Quotes::open...};

      for (std::size_t i = 0; i < opens.size(); ++i)
        for (std::size_t j = i + 1; j < opens.size(); ++j)
          if (std::ranges::equal(opens[i], opens[j]))
            return false;

      return true;
    }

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
    requires (sizeof...(Quotes) > 0) && detail::is_base_split<SplitPolicy> && (detail::is_quote<Quotes> && ...)
  struct quoted
  {
    using split_policy_type = SplitPolicy;
    using storage_type = std::tuple<Quotes...>;

    [[no_unique_address]] SplitPolicy split_policy{};

    storage_type quotes{};

    static_assert(detail::has_unique_opens<Quotes...>(),                          "quoted: opening markers must be unique");
    static_assert(detail::separator_differs_from_opens<SplitPolicy, Quotes...>(), "quoted: separator must differ from every opening marker");
  };
  // ===================
}
