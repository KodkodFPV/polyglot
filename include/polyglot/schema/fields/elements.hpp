#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <concepts>
#include <algorithm>
#include <array>
#include <span>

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

  // Raw bytes field
  template<concepts::size_policy Policy>
  struct bytes : size_policy<Policy> {};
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
  };
  // ==========
}
