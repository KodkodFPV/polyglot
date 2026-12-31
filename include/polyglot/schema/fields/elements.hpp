#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <concepts>
#include <algorithm>
#include <array>
#include <span>
#include <expected>

#include <polyglot/error.hpp>
#include <polyglot/schema/error.hpp>

#include <polyglot/schema/policy/size.hpp>

#include <polyglot/schema/traits/size_policy.hpp>

#include <polyglot/schema/concepts.hpp>


namespace polyglot
{
  //! @addtogroup elements
  //! @{

  namespace concepts
  {
    //! Is the type a size policy that every element accepts?
    template<typename T>
    concept size_policy = traits::is_size_policy<T>;
  }

  // The fields without members convert between their value and its bytes, without prefixes, terminators, enclosures, and escapes.
  // decode() expects the whole width of a fixed size.
  // encode() writes at the start of the output and returns the number of bytes, which is always the whole width of a fixed size.
  namespace detail
  {
    //! Copies the bytes to the start of the output, if it has room for them.
    constexpr std::expected<std::size_t, field_error> copy_bytes(std::span<const std::uint8_t> bytes, std::span<std::uint8_t> output)
    {
      if (bytes.size() > output.size())
        return std::unexpected(err::field::output_buffer_too_small);

      std::ranges::copy(bytes, output.begin());

      return bytes.size();
    }

    //! A field of a fixed size writes its whole width.
    template<typename Policy, typename Write>
    constexpr auto write_field(std::span<std::uint8_t> output, Write write) -> std::invoke_result_t<Write&, std::span<std::uint8_t>>
    {
      if constexpr (traits::is_size_policy_fixed<Policy>)
        return size::detail::write_fixed<Policy::size>(output, write);
      else
        return write(output);
    }
  }

  // Raw bytes field
  /**
   * Raw bytes. The callback of the decoder gets them as a span into the received data.
   *
   * `bytes<size::fixed<2>>`
   *
   * @tparam Policy  Where the bytes end, see polyglot::size.
   */
  template<concepts::size_policy Policy>
  struct bytes : size_policy<Policy>
  {
    using value_type = std::span<const std::uint8_t>;

    //! Returns the bytes as they are.
    static constexpr std::expected<std::span<const std::uint8_t>, field_error> decode(std::span<const std::uint8_t> input)
    {
      return input;
    }

    //! Copies the value to the start of the output, and returns its size. Under size::fixed, the value must have this size.
    static constexpr std::expected<std::size_t, field_error> encode(std::span<const std::uint8_t> value, std::span<std::uint8_t> output)
    {
      // Nothing could tell padding from content.
      if constexpr (traits::is_size_policy_fixed<Policy>)
        if (value.size() != Policy::size)
          return std::unexpected(err::field::invalid_size);

      return detail::copy_bytes(value, output);
    }
  };
  // ===============

  // Decoded value field
  namespace concepts
  {
    //! Does the codec accept the width of a fixed size?
    template<typename Codec, typename Policy>
    concept codec_fits = []
    {
      if constexpr (traits::is_size_policy_fixed<Policy>)
        return Codec::accepts_size(Policy::size);
      else
        return true;
    }();
  }

  /**
   * A value that a codec converts to and from its bytes.
   *
   * `value<std::uint16_t, size::fixed<2>, polyglot::codec::bin::integer_le<std::uint16_t>>`
   *
   * @tparam Value   The C++ type of the value. With `std::string_view`, it is a text: frame_data copies it without its escapes.
   * @tparam Policy  Where the bytes of the value end, see polyglot::size.
   * @tparam Codec   A type of polyglot::codec, or one that satisfies concepts::codec_value.
   */
  template<typename Value, concepts::size_policy Policy, concepts::codec_value<Value> Codec>
    requires concepts::codec_fits<Codec, Policy>
  struct value : size_policy<Policy>
  {
    using value_type = Value;
    using codec_type = Codec;

    //! Decodes the value with the codec.
    static constexpr std::expected<Value, error> decode(std::span<const std::uint8_t> input)
    {
      return Codec{}.decode(input);
    }

    //! Writes the value at the start of the output with the codec, and returns the number of bytes.
    static constexpr std::expected<std::size_t, error> encode(Value value, std::span<std::uint8_t> output)
    {
      auto write = [&](std::span<std::uint8_t> field) -> std::expected<std::size_t, error> { return Codec{}.encode(value, field); };

      // Otherwise the room in the output would decide how wide a binary value is.
      if constexpr (!traits::is_size_policy_fixed<Policy> && requires { Codec::encoded_size; })
        return size::detail::write_fixed<Codec::encoded_size>(output, write);
      else
        return detail::write_field<Policy>(output, write);
    }
  };
  // ===================

  // Enumeration field
  namespace detail
  {
    //! The characters of a string literal, as a template argument.
    template<std::size_t N>
    struct literal
    {
      char data[N]{};

      //! Copies the literal with its final zero.
      constexpr literal(const char (&text)[N])
      {
        std::copy_n(text, N, data);
      }
    };

    //! Do the values of all cases differ?
    template<typename Entry, std::size_t N>
    consteval bool has_unique_values(const std::array<Entry, N>& entries)
    {
      for (std::size_t i = 0; i < N; ++i)
        for (std::size_t j = i + 1; j < N; ++j)
          if (entries[i].value == entries[j].value)
            return false;

      return true;
    }

    //! Do the bytes of all cases differ? Under a fixed size, zeros at the end do not count.
    template<typename SizePolicy, typename Entry, std::size_t N>
    consteval bool has_unique_sequences(const std::array<Entry, N>& entries)
    {
      auto trim = [](std::span<const std::uint8_t> bytes)
      {
        auto end = std::find_if(bytes.rbegin(), bytes.rend(), [](std::uint8_t byte) { return byte != 0; }).base();
        return bytes.first(static_cast<std::size_t>(end - bytes.begin()));
      };

      for (auto left = entries.begin(); left != entries.end(); ++left)
      {
        for (auto right = left + 1; right != entries.end(); ++right)
        {
          auto first = left->sequence;
          auto second = right->sequence;

          if constexpr (traits::is_size_policy_fixed<SizePolicy>)
          {
            first = trim(first);
            second = trim(second);
          }

          if (std::ranges::equal(first, second))
            return false;
        }
      }

      return true;
    }

    //! Does every case fit a fixed size?
    template<typename SizePolicy, typename Entry, std::size_t N>
    consteval bool sequences_fit(const std::array<Entry, N>& entries)
    {
      if constexpr (traits::is_size_policy_fixed<SizePolicy>)
        for (const auto& entry : entries)
          if (entry.sequence.size() > SizePolicy::size)
            return false;

      return true;
    }

    //! The first terminator on the wire must be the one after the sequence, including a match across their join.
    template<typename SizePolicy, typename Entry, std::size_t N>
    consteval bool sequences_terminate(const std::array<Entry, N>& entries)
    {
      if constexpr (traits::is_size_policy_terminated<SizePolicy>)
      {
        constexpr auto terminator = SizePolicy::terminator_sequence;

        for (const auto& entry : entries)
        {
          const auto size = entry.sequence.size();

          for (std::size_t start = 0; start < size; ++start)
          {
            std::size_t matched = 0;
            while (matched < terminator.size() && terminator[matched] == (start + matched < size ? entry.sequence[start + matched] : terminator[start + matched - size]))
              ++matched;

            if (matched == terminator.size())
              return false;
          }
        }
      }

      return true;
    }
  }

  namespace concepts
  {
    //! Is the type a case with a value of this type?
    template<typename Case, typename Value>
    concept case_of = std::same_as<Value, std::remove_cv_t<decltype(Case::value)>> && requires
    {
      std::span<const std::uint8_t>{Case::sequence};
    };
  }

  /**
   * A case of an enumeration that is given by its bytes.
   *
   * `case_byte<1, 'O', 'N'>`
   *
   * @tparam Value  The value of the case.
   * @tparam Bytes  The bytes on the wire. The empty case has none.
   */
  template<auto Value, auto... Bytes>
    requires concepts::byte_sequence<Bytes...>
  struct case_byte
  {
    static constexpr auto value = Value;
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};
  };

  /**
   * A case of an enumeration that is given as a string literal.
   *
   * `case_str<reply::ok, "OK">`
   *
   * @tparam Value  The value of the case.
   * @tparam Text   The characters on the wire. The final zero is not one of them.
   */
  template<auto Value, detail::literal Text>
  struct case_str
  {
    static constexpr auto value = Value;
    static constexpr auto sequence = []
    {
      std::array<std::uint8_t, sizeof(Text.data) - 1> result{};

      std::copy_n(Text.data, result.size(), result.begin());

      return result;
    }();
  };

  /**
   * Maps a fixed set of byte sequences to values. Other bytes are an error.
   *
   * `enumeration<reply, size::terminated<'\n'>, case_str<reply::ok, "OK">, case_str<reply::error, "ERR">>`
   *
   * @tparam Value   The type of the values. It need not be an enumeration of C++.
   * @tparam Policy  Where the bytes end, see polyglot::size. Only an enumeration accepts size::matched.
   * @tparam Cases   case_byte and case_str, at least one. Their values and their bytes differ.
   */
  template<typename Value, typename Policy, concepts::case_of<Value>... Cases>
    requires (concepts::size_policy<Policy> || traits::is_size_policy_matched<Policy>) && (sizeof...(Cases) > 0)
  struct enumeration : size_policy<Policy>
  {
    using value_type = Value;

    //! A case without its type.
    struct entry
    {
      Value value;
      std::span<const std::uint8_t> sequence;
    };

    static constexpr std::array<entry, sizeof...(Cases)> entries{entry{Cases::value, Cases::sequence}...};

    static_assert(detail::has_unique_values(entries), "enumeration: case values must be unique");
    static_assert(detail::has_unique_sequences<Policy>(entries), "enumeration: wire sequences must be unique");
    static_assert(detail::sequences_fit<Policy>(entries), "enumeration: sequence exceeds fixed size");
    static_assert(detail::sequences_terminate<Policy>(entries), "enumeration: sequence must not complete the terminator early");

    //! Returns the value of the case that has these bytes.
    static constexpr std::expected<Value, field_error> decode(std::span<const std::uint8_t> input)
    {
      for (const auto& entry : entries)
      {
        if constexpr (traits::is_size_policy_fixed<Policy>)
        {
          // A fixed representation is the case sequence padded with zero bytes through its width.
          if (!std::ranges::equal(input.first(entry.sequence.size()), entry.sequence))
            continue;
          if (!std::ranges::all_of(input.subspan(entry.sequence.size()), [](std::uint8_t byte) { return byte == 0; }))
            continue;
        }
        else if (!std::ranges::equal(input, entry.sequence))
          continue;

        return entry.value;
      }

      return std::unexpected(err::field::invalid_enum);
    }

    //! Writes the bytes of the case that has this value, and returns their number.
    static constexpr std::expected<std::size_t, field_error> encode(Value value, std::span<std::uint8_t> output)
    {
      for (const auto& entry : entries)
        if (entry.value == value)
          return detail::write_field<Policy>(output, [&](std::span<std::uint8_t> field) { return detail::copy_bytes(entry.sequence, field); });

      return std::unexpected(err::field::invalid_enum);
    }
  };
  // ==========

  //! @}
}
