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
  struct Implicit {};
  // =====================

  // Fixed split policy
  template<std::size_t N>
    requires (N > 0)
  struct Fixed
  {
    static constexpr std::size_t size = N;
  };
  // ==================

  // Delimited split policy
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::ByteSequence<Bytes...>
  struct Delimited
  {
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};
  };
  // ======================

  // Quoted split policy
  template<auto... Bytes>
    requires concepts::ByteSequence<Bytes...>
  struct Sequence
  {
    using Storage = std::array<std::uint8_t, sizeof...(Bytes)>;

    static constexpr Storage sequence{Bytes...};
  };

  namespace detail
  {
    template<typename T>
    inline constexpr bool is_sequence = false;

    template<auto... Bytes>
    inline constexpr bool is_sequence<Sequence<Bytes...>> = true;
  }

  template<typename Marker, typename Escape = Sequence<>>
    requires detail::is_sequence<Marker> && detail::is_sequence<Escape>
  struct Quote
  {
    using MarkerT = Marker;
    using EscapeT = Escape;
    template<std::size_t N>
    using Storage = std::array<std::uint8_t, N>;

    static constexpr Storage<Marker::sequence.size()> marker = Marker::sequence;
    static constexpr Storage<Escape::sequence.size()> escape = Escape::sequence;

    static_assert(!Marker::sequence.empty(), "Quote: marker must not be empty");
  };

  namespace detail
  {
    template<typename T>
    inline constexpr bool is_base_split = false;

    template<>
    inline constexpr bool is_base_split<Implicit> = true;

    template<std::size_t N>
    inline constexpr bool is_base_split<Fixed<N>> = true;

    template<auto... Bytes>
    inline constexpr bool is_base_split<Delimited<Bytes...>> = true;

    template<typename T>
    inline constexpr bool is_quote = false;

    template<typename Marker, typename Escape>
    inline constexpr bool is_quote<Quote<Marker, Escape>> = true;

    template<typename... Quotes>
    consteval bool unique_markers()
    {
      constexpr std::array<std::span<const std::uint8_t>, sizeof...(Quotes)> markers{Quotes::marker...};

      for (std::size_t i = 0; i < markers.size(); ++i)
        for (std::size_t j = i + 1; j < markers.size(); ++j)
          if (std::ranges::equal(markers[i], markers[j]))
            return false;

      return true;
    }

    template<typename SplitPolicy, typename... Quotes>
    consteval bool separator_differs_from_markers()
    {
      if constexpr (requires { SplitPolicy::sequence; })
        return (!std::ranges::equal(SplitPolicy::sequence, Quotes::marker) && ...);
      else
        return true;
    }
  }

  template<typename SplitPolicy, typename... Quotes>
    requires (sizeof...(Quotes) > 0) && detail::is_base_split<SplitPolicy> && (detail::is_quote<Quotes> && ...)
  struct Quoted
  {
    using SplitPolicyT = SplitPolicy;
    using Storage = std::tuple<Quotes...>;

    [[no_unique_address]] SplitPolicy split_policy{};

    Storage quotes{};

    static_assert(detail::unique_markers<Quotes...>(),                              "Quoted: marker sequences must be unique");
    static_assert(detail::separator_differs_from_markers<SplitPolicy, Quotes...>(), "Quoted: separator must differ from every opening marker");
  };
  // ===================
}
