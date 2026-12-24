#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <concepts>
#include <algorithm>
#include <array>
#include <span>
#include <optional>

#include <polyglot/schema/policy/size.hpp>

#include <polyglot/schema/traits/size_policy.hpp>

#include <polyglot/schema/concepts.hpp>


namespace polyglot
{
  namespace concepts
  {
    template<typename T>
    concept SizePolicy = traits::is_size_policy<T>;
  }

  // Raw bytes field
  template<concepts::SizePolicy Policy>
  struct Bytes : Size<Policy>
  {
    using Storage = std::span<const std::uint8_t>;

    std::optional<Storage> value;
  };
  // ===============

  // Decoded value field
  namespace concepts
  {
    template<typename Codec, typename Policy>
    concept CodecFits = []
    {
      if constexpr (traits::is_size_policy_fixed<Policy>)
        return Codec::accepts_size(Policy::size);
      else
        return true;
    }();
  }

  template<typename Element, concepts::SizePolicy Policy, concepts::CodecValue<Element> Codec>
    requires concepts::CodecFits<Codec, Policy>
  struct Value : Size<Policy>
  {
    using ElementT = Element;

    Codec                  codec{};
    std::optional<Element> value;
  };
  // ===================

  // Enum field
  namespace detail
  {
    template<std::size_t N>
    struct Literal
    {
      char data[N]{};

      constexpr Literal(const char (&text)[N])
      {
        std::copy_n(text, N, data);
      }
    };

    template<typename Entry, std::size_t N>
    consteval bool unique_values(const std::array<Entry, N>& entries)
    {
      for (std::size_t i = 0; i < N; ++i)
        for (std::size_t j = i + 1; j < N; ++j)
          if (entries[i].value == entries[j].value)
            return false;

      return true;
    }

    template<typename SizePolicy, typename Entry, std::size_t N>
    consteval bool unique_sequences(const std::array<Entry, N>& entries)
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
    template<typename Case, typename Element>
    concept CaseOf = std::same_as<Element, std::remove_cv_t<decltype(Case::value)>> && requires
    {
      std::span<const std::uint8_t>{Case::sequence};
    };
  }

  template<auto Element, auto... Bytes>
    requires concepts::ByteSequence<Bytes...>
  struct CaseByte
  {
    using ElementT = decltype(Element);
    using Storage = std::array<std::uint8_t, sizeof...(Bytes)>;

    static constexpr auto    value = Element;
    static constexpr Storage sequence{Bytes...};
  };

  template<auto Element, detail::Literal Text>
  struct CaseStr
  {
    using ElementT = decltype(Element);
    using Storage = std::array<std::uint8_t, sizeof(Text.data) - 1>;

    static constexpr auto    value = Element;
    static constexpr Storage sequence = []
    {
      Storage result{};

      std::copy_n(Text.data, result.size(), result.begin());

      return result;
    }();
  };

  template<typename Element, typename Policy, concepts::CaseOf<Element>... Cases>
    requires (concepts::SizePolicy<Policy> || traits::is_size_policy_matched<Policy>) && (sizeof...(Cases) > 0)
  struct Enum : Size<Policy>
  {
    using ElementT = Element;

    struct Entry
    {
      using Storage = std::span<const std::uint8_t>;

      Element value;
      Storage sequence;
    };

    static constexpr std::array<Entry, sizeof...(Cases)> entries{Entry{Cases::value, Cases::sequence}...};

    std::optional<Element> value;

    static_assert(detail::unique_values(entries), "Enum: case values must be unique");
    static_assert(detail::unique_sequences<Policy>(entries), "Enum: wire sequences must be unique");
    static_assert(detail::sequences_fit<Policy>(entries), "Enum: sequence exceeds fixed size");
    static_assert(detail::sequences_terminate<Policy>(entries), "Enum: sequence must not complete the terminator early");
  };
  // ==========
}
