#pragma once

#include <cstdint>
#include <cstddef>
#include <limits>
#include <utility>
#include <algorithm>
#include <array>
#include <span>
#include <expected>

#include <polyglot/error.hpp>

#include <polyglot/schema/concepts.hpp>


namespace polyglot
{
  namespace size
  {
    namespace detail
    {
      // Gives Write exactly N bytes of the output, and fills those that it does not write with zeros.
      template<std::size_t N, typename Write>
      constexpr std::expected<std::size_t, err::id> write_fixed(std::span<std::uint8_t> output, Write write)
      {
        if (output.size() < N)
          return std::unexpected(err::id::codec_value_out_of_range);

        const auto field = output.first(N);
        const auto written = write(field);
        if (!written)
          return written;

        std::ranges::fill(field.subspan(*written), std::uint8_t{0});

        return N;
      }

      // Writes the N bytes of a length or of a size prefix.
      template<std::size_t N, typename Codec>
      constexpr std::expected<std::size_t, err::id> encode_size(std::size_t value, std::span<std::uint8_t> output)
      {
        using size_type = typename Codec::value_type;

        return write_fixed<N>(output, [&](std::span<std::uint8_t> field) -> std::expected<std::size_t, err::id>
        {
          if (!std::in_range<size_type>(value))
            return std::unexpected(err::id::field_invalid_length);

          return Codec{}.encode(static_cast<size_type>(value), field).transform_error([](err::id) { return err::id::field_invalid_length; });
        });
      }
    }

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
      using codec_type = Codec;

      static constexpr std::size_t payload_size_field_size = N;

      // Both functions handle the prefix only.
      static constexpr std::expected<std::size_t, err::id> decode(std::span<const std::uint8_t> prefix)
      {
        const auto decoded = Codec{}.decode(prefix);

        // The prefix and the content must have a possible size together.
        if (!decoded || std::cmp_greater(*decoded, std::numeric_limits<std::size_t>::max() - N))
          return std::unexpected(err::id::field_invalid_length);

        return static_cast<std::size_t>(*decoded);
      }

      static constexpr std::expected<std::size_t, err::id> encode(std::size_t value, std::span<std::uint8_t> output)
      {
        return detail::encode_size<N, Codec>(value, output);
      }
    };
    // ===================

    // Terminated size policy
    template<auto... Bytes>
      requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
    struct terminated
    {
      static constexpr std::size_t terminator_size = sizeof...(Bytes);
      static constexpr std::array<std::uint8_t, sizeof...(Bytes)> terminator_sequence{Bytes...};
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
      static constexpr std::array<std::uint8_t, sizeof...(Bytes)> value{Bytes...};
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

      // The sequences that an escape makes content, in the order in which they are looked for.
      constexpr std::array<std::span<const std::uint8_t>, 2> escapable() const
      {
        return {escape, close};
      }
    };

    // Open starts an enclosure and Close ends it. Escape makes the Close or Escape after it content; without one, nothing does.
    template<typename Open, typename Close, typename Escape = sequence<>>
      requires detail::is_sequence<Open> && detail::is_sequence<Close> && detail::is_sequence<Escape>
    struct quote
    {
      static constexpr std::array<std::uint8_t, Open::value.size()>   open   = Open::value;
      static constexpr std::array<std::uint8_t, Close::value.size()>  close  = Close::value;
      static constexpr std::array<std::uint8_t, Escape::value.size()> escape = Escape::value;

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
  };
  // ==================
}
