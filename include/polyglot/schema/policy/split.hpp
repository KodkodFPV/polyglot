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

    template<typename Marker, typename Escape>
    consteval bool starts_with_doubled_escape()
    {
      constexpr std::span<const std::uint8_t> marker{Marker::value};
      constexpr std::span<const std::uint8_t> escape{Escape::value};

      if (escape.empty() || marker.size() < 2 * escape.size())
        return false;

      return std::ranges::equal(marker.first(escape.size()), escape) && std::ranges::equal(marker.subspan(escape.size(), escape.size()), escape);
    }
  }

  template<typename Marker, typename Escape = sequence<>>
    requires detail::is_sequence<Marker> && detail::is_sequence<Escape>
  struct quote
  {
    using marker_type = Marker;
    using escape_type = Escape;
    template<std::size_t N>
    using storage_type = std::array<std::uint8_t, N>;

    static constexpr storage_type<Marker::value.size()> marker = Marker::value;
    static constexpr storage_type<Escape::value.size()> escape = Escape::value;

    static_assert(!Marker::value.empty(),                                "quote: marker must not be empty");
    static_assert(!detail::starts_with_doubled_escape<Marker, Escape>(), "quote: marker must not start with its doubled escape");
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

    template<typename Marker, typename Escape>
    inline constexpr bool is_quote<quote<Marker, Escape>> = true;

    template<typename... Quotes>
    consteval bool has_unique_markers()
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
  struct quoted
  {
    using split_policy_type = SplitPolicy;
    using storage_type = std::tuple<Quotes...>;

    [[no_unique_address]] SplitPolicy split_policy{};

    storage_type quotes{};

    static_assert(detail::has_unique_markers<Quotes...>(),                          "quoted: marker sequences must be unique");
    static_assert(detail::separator_differs_from_markers<SplitPolicy, Quotes...>(), "quoted: separator must differ from every opening marker");
  };
  // ===================
}
