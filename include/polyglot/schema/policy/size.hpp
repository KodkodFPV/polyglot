#pragma once

#include <cstdint>
#include <cstddef>
#include <limits>
#include <type_traits>
#include <utility>
#include <algorithm>
#include <array>
#include <span>
#include <expected>

#include <polyglot/error.hpp>
#include <polyglot/schema/error.hpp>

#include <polyglot/schema/concepts.hpp>


namespace polyglot
{
  //! Where an element ends.
  namespace size
  {
    //! @addtogroup sizes
    //! @{

    namespace detail
    {
      //! Gives Write exactly N bytes of the output, and fills those that it does not write with zeros. The error type is that of Write.
      template<std::size_t N, typename Write>
      constexpr auto write_fixed(std::span<std::uint8_t> output, Write write) -> std::invoke_result_t<Write&, std::span<std::uint8_t>>
      {
        if (output.size() < N)
          return std::unexpected(err::field::output_buffer_too_small);

        const auto field = output.first(N);
        const auto written = write(field);
        if (!written)
          return written;

        std::ranges::fill(field.subspan(*written), std::uint8_t{0});

        return N;
      }

      //! Writes the N bytes of a length or of a size prefix.
      template<std::size_t N, typename Codec>
      constexpr std::expected<std::size_t, error> encode_size(std::size_t value, std::span<std::uint8_t> output)
      {
        using size_type = typename Codec::value_type;

        return write_fixed<N>(output, [&](std::span<std::uint8_t> field) -> std::expected<std::size_t, error>
        {
          if (!std::in_range<size_type>(value))
            return std::unexpected(err::field::invalid_length);

          return Codec{}.encode(static_cast<size_type>(value), field);
        });
      }
    }

    // Fixed size policy
    /**
     * The element has exactly N bytes. A value or a case with fewer bytes is filled with zeros.
     *
     * @tparam N  The number of bytes, at least one.
     */
    template<std::size_t N>
      requires (N > 0)
    struct fixed
    {
      static constexpr std::size_t size = N;
    };
    // =================

    // Dynamic size policy
    /**
     * A prefix states the number of bytes that follow it.
     *
     * `bytes<size::dynamic<1, u8>>` reads `02 41 42` as `41 42`.
     *
     * @tparam N      The number of bytes of the prefix.
     * @tparam Codec  Converts the number. Its type is unsigned.
     */
    template<std::size_t N, concepts::codec_length Codec>
      requires (N > 0) && (Codec::accepts_size(N))
    struct dynamic
    {
      using codec_type = Codec;

      static constexpr std::size_t payload_size_field_size = N;

      //! Returns the number that the prefix states.
      static constexpr std::expected<std::size_t, error> decode(std::span<const std::uint8_t> prefix)
      {
        const auto decoded = Codec{}.decode(prefix);
        if (!decoded)
          return std::unexpected(decoded.error());

        // The prefix and the content must have a possible size together.
        if (std::cmp_greater(*decoded, std::numeric_limits<std::size_t>::max() - N))
          return std::unexpected(err::field::invalid_length);

        return static_cast<std::size_t>(*decoded);
      }

      //! Writes the prefix, and returns N.
      static constexpr std::expected<std::size_t, error> encode(std::size_t value, std::span<std::uint8_t> output)
      {
        return detail::encode_size<N, Codec>(value, output);
      }
    };
    // ===================

    // Terminated size policy
    /**
     * The element ends in front of these bytes, which are consumed.
     *
     * `bytes<size::terminated<','>>` reads `41 42 2C` as `41 42`.
     *
     * @tparam Bytes  The terminator, at least one byte.
     */
    template<auto... Bytes>
      requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
    struct terminated
    {
      static constexpr std::size_t terminator_size = sizeof...(Bytes);
      static constexpr std::array<std::uint8_t, sizeof...(Bytes)> terminator_sequence{Bytes...};
    };
    // ======================

    // Implicit size policy
    /**
     * Nothing on the wire states the size.
     *
     * - A single value ends at the nearest separator, terminator, or marker around it, or with a content whose end is known. Fields of a known width behind it keep their bytes, so it ends in front of them.
     * - A tuple, or a list with equal `MinNum` and `MaxNum`, ends behind its last element if every element finds its own end and nothing separates them.
     * - Every other container ends like a single value.
     */
    struct implicit
    {

    };
    // =====================

    // Matched size policy
    //! The element ends behind the longest case that matches. Only an enumeration accepts it.
    struct matched
    {

    };
    // ===================

    // Quotes
    /**
     * The bytes of an opening marker, a closing marker, or an escape.
     *
     * @tparam Bytes  The bytes. An escape may have none.
     */
    template<auto... Bytes>
      requires concepts::byte_sequence<Bytes...>
    struct sequence
    {
      static constexpr std::array<std::uint8_t, sizeof...(Bytes)> value{Bytes...};
    };

    namespace detail
    {
      //! Is the type a size::sequence?
      template<typename T>
      inline constexpr bool is_sequence = false;

      //! True for every size::sequence.
      template<auto... Bytes>
      inline constexpr bool is_sequence<sequence<Bytes...>> = true;

      //! Does the closing marker start with two escapes?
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

    //! The sequences of a quote without its type.
    struct active_quote
    {
      std::span<const std::uint8_t> open;
      std::span<const std::uint8_t> close;
      std::span<const std::uint8_t> escape;

      //! The sequences that an escape makes content, in the order in which they are looked for.
      constexpr std::array<std::span<const std::uint8_t>, 2> escapable() const
      {
        return {escape, close};
      }
    };

    /**
     * Describes one kind of quotes, for size::quoted and size::quotable.
     *
     * `size::quote<size::sequence<'"'>, size::sequence<'"'>, size::sequence<'\\'>>`
     *
     * @tparam Open    The opening marker.
     * @tparam Close   The closing marker. It may equal the opening one.
     * @tparam Escape  Makes the Close or the Escape behind it content. Without one, nothing does.
     */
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
      //! Is the type a size::quote?
      template<typename T>
      inline constexpr bool is_quote = false;

      //! True for every size::quote.
      template<typename Open, typename Close, typename Escape>
      inline constexpr bool is_quote<quote<Open, Close, Escape>> = true;

      //! Do the opening markers of all quotes differ?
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
    /**
     * The element stands in quotes.
     *
     * `bytes<size::quoted<double_quote>>` reads `"a,b"` as `a,b`.
     *
     * @tparam Quotes  size::quote, at least one. The opening marker tells which one is used.
     */
    template<typename... Quotes>
      requires (sizeof...(Quotes) > 0) && (detail::is_quote<Quotes> && ...)
    struct quoted
    {
      static constexpr std::array<active_quote, sizeof...(Quotes)> quotes{Quotes::active...};

      static_assert(detail::has_unique_opens<Quotes...>(), "quote: opening markers must be unique");
    };
    // ==================

    // Quotable size policy
    /**
     * The element may stand in quotes. Without them, it ends as under size::implicit, but a list never ends by its count.
     *
     * @tparam Quotes  size::quote, at least one. The opening marker tells which one is used.
     */
    template<typename... Quotes>
      requires (sizeof...(Quotes) > 0) && (detail::is_quote<Quotes> && ...)
    struct quotable
    {
      static constexpr std::array<active_quote, sizeof...(Quotes)> quotes{Quotes::active...};

      static_assert(detail::has_unique_opens<Quotes...>(), "quote: opening markers must be unique");
    };
    // ====================

    //! @}
  }

  // Size policy holder
  /**
   * Names the size policy of the type that is derived from it.
   *
   * @tparam SizePolicy  The size policy.
   */
  template<typename SizePolicy>
  struct size_policy
  {
    using size_policy_type = SizePolicy;
  };
  // ==================
}
