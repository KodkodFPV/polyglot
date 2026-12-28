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

#include <polyglot/schema/policy/size.hpp>

#include <polyglot/schema/traits/size_policy.hpp>

#include <polyglot/schema/concepts.hpp>


namespace polyglot
{
  namespace concepts
  {
    template<typename T>
    concept size_policy = traits::is_size_policy<T>;
  }

  // The fields without members convert between their value and its bytes, without prefixes, terminators, enclosures, and escapes.
  // decode() expects the whole width of a fixed size.
  // encode() writes at the start of the output and returns the number of bytes, which is always the whole width of a fixed size.
  namespace detail
  {
    constexpr std::expected<std::size_t, err::id> copy_bytes(std::span<const std::uint8_t> bytes, std::span<std::uint8_t> output)
    {
      if (bytes.size() > output.size())
        return std::unexpected(err::id::codec_value_out_of_range);

      std::ranges::copy(bytes, output.begin());

      return bytes.size();
    }

    // A field of a fixed size writes its whole width.
    template<typename Policy, typename Write>
    constexpr std::expected<std::size_t, err::id> write_field(std::span<std::uint8_t> output, Write write)
    {
      if constexpr (traits::is_size_policy_fixed<Policy>)
        return size::detail::write_fixed<Policy::size>(output, write);
      else
        return write(output);
    }
  }

  // Raw bytes field
  template<concepts::size_policy Policy>
  struct bytes : size_policy<Policy>
  {
    using value_type = std::span<const std::uint8_t>;

    static constexpr std::expected<std::span<const std::uint8_t>, err::id> decode(std::span<const std::uint8_t> input)
    {
      return input;
    }

    static constexpr std::expected<std::size_t, err::id> encode(std::span<const std::uint8_t> value, std::span<std::uint8_t> output)
    {
      // Nothing could tell padding from content.
      if constexpr (traits::is_size_policy_fixed<Policy>)
        if (value.size() != Policy::size)
          return std::unexpected(err::id::field_invalid_size);

      return detail::copy_bytes(value, output);
    }
  };
  // ===============

  // Decoded value field
  namespace concepts
  {
    template<typename Codec, typename Policy>
    concept codec_fits = []
    {
      if constexpr (traits::is_size_policy_fixed<Policy>)
        return Codec::accepts_size(Policy::size);
      else
        return true;
    }();
  }

  template<typename Value, concepts::size_policy Policy, concepts::codec_value<Value> Codec>
    requires concepts::codec_fits<Codec, Policy>
  struct value : size_policy<Policy>
  {
    using value_type = Value;
    using codec_type = Codec;

    static constexpr std::expected<Value, err::id> decode(std::span<const std::uint8_t> input)
    {
      return Codec{}.decode(input);
    }

    static constexpr std::expected<std::size_t, err::id> encode(Value value, std::span<std::uint8_t> output)
    {
      auto write = [&](std::span<std::uint8_t> field) { return Codec{}.encode(value, field); };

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
    template<std::size_t N>
    struct literal
    {
      char data[N]{};

      constexpr literal(const char (&text)[N])
      {
        std::copy_n(text, N, data);
      }
    };

    template<typename Entry, std::size_t N>
    consteval bool has_unique_values(const std::array<Entry, N>& entries)
    {
      for (std::size_t i = 0; i < N; ++i)
        for (std::size_t j = i + 1; j < N; ++j)
          if (entries[i].value == entries[j].value)
            return false;

      return true;
    }

    template<typename SizePolicy, typename Entry, std::size_t N>
    consteval bool has_unique_sequences(const std::array<Entry, N>& entries)
    {
      auto trim = [](std::span<const std::uint8_t> bytes)
      {
        auto end = std::find_if(bytes.rbegin(), bytes.rend(), [](std::uint8_t byte) { return byte != 0; }).base();
        return bytes.first(end - bytes.begin());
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

    template<typename SizePolicy, typename Entry, std::size_t N>
    consteval bool sequences_fit(const std::array<Entry, N>& entries)
    {
      if constexpr (traits::is_size_policy_fixed<SizePolicy>)
        for (const auto& entry : entries)
          if (entry.sequence.size() > SizePolicy::size)
            return false;

      return true;
    }

    // The first terminator on the wire must be the one after the sequence, including a match across their join.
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
    template<typename Case, typename Value>
    concept case_of = std::same_as<Value, std::remove_cv_t<decltype(Case::value)>> && requires
    {
      std::span<const std::uint8_t>{Case::sequence};
    };
  }

  template<auto Value, auto... Bytes>
    requires concepts::byte_sequence<Bytes...>
  struct case_byte
  {
    static constexpr auto value = Value;
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};
  };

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

  template<typename Value, typename Policy, concepts::case_of<Value>... Cases>
    requires (concepts::size_policy<Policy> || traits::is_size_policy_matched<Policy>) && (sizeof...(Cases) > 0)
  struct enumeration : size_policy<Policy>
  {
    using value_type = Value;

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

    static constexpr std::expected<Value, err::id> decode(std::span<const std::uint8_t> input)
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

      return std::unexpected(err::id::field_invalid_enum);
    }

    static constexpr std::expected<std::size_t, err::id> encode(Value value, std::span<std::uint8_t> output)
    {
      for (const auto& entry : entries)
        if (entry.value == value)
          return detail::write_field<Policy>(output, [&](std::span<std::uint8_t> field) { return detail::copy_bytes(entry.sequence, field); });

      return std::unexpected(err::id::field_invalid_enum);
    }
  };
  // ==========
}
