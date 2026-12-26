#pragma once

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <array>
#include <span>

#include <polyglot/schema/concepts.hpp>


namespace polyglot
{
  namespace size
  {
    // Fixed size policy
    template<std::size_t N>
      requires (N > 0)
    struct fixed
    {
      static constexpr std::size_t size = N;
    };
    // =================

    // Dynamic size policy
    template<std::size_t N, concepts::codec_length Codec>
      requires (N > 0) && (Codec::accepts_size(N))
    struct dynamic
    {
      static constexpr std::size_t payload_size_field_size = N;

      Codec codec{};
    };
    // ===================

    // Terminated size policy
    template<auto... Bytes>
      requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
    struct terminated
    {
      using data_type = std::array<std::uint8_t, sizeof...(Bytes)>;

      static constexpr std::size_t terminator_size = sizeof...(Bytes);
      static constexpr data_type   terminator_sequence{Bytes...};
    };
    // ======================

    // to_region_end size policy
    struct to_region_end
    {

    };
    // =====================

    // Matched size policy
    struct matched
    {

    };
    // ===================

    // Quotes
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
    }
    // ======

    // Quoted size policy
    template<typename... Quotes>
      requires (sizeof...(Quotes) > 0) && (detail::is_quote<Quotes> && ...)
    struct quoted
    {
      static constexpr std::array<active_quote, sizeof...(Quotes)> quotes{Quotes::active...};

      static_assert(detail::has_unique_opens<Quotes...>(), "quote: opening markers must be unique");
    };
    // ==================

    // Quotable size policy
    template<typename... Quotes>
      requires (sizeof...(Quotes) > 0) && (detail::is_quote<Quotes> && ...)
    struct quotable
    {
      static constexpr std::array<active_quote, sizeof...(Quotes)> quotes{Quotes::active...};

      static_assert(detail::has_unique_opens<Quotes...>(), "quote: opening markers must be unique");
    };
    // ====================
  }

  // Size policy holder
  template<typename SizePolicy>
  struct size_policy
  {
    using size_policy_type = SizePolicy;

    [[no_unique_address]] SizePolicy policy_size{};
  };
  // ==================
}
