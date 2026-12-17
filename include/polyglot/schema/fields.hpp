#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <algorithm>
#include <array>
#include <span>
#include <optional>

#include "size.hpp"
#include "traits/size_policy.hpp"


namespace polyglot::schema::field
{
  // Start field
  template<auto... Bytes>
  struct Start : Size<size::Fixed<sizeof...(Bytes)>>
  {
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};

    static_assert(!sequence.empty(), "Field Start: sequence must not be empty");
  };
  // ===========

  // Stop field
  template<auto... Bytes>
  struct Stop : Size<size::Fixed<sizeof...(Bytes)>>
  {
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};

    static_assert(!sequence.empty(), "Field Stop: sequence must not be empty");
  };
  // ===========

  // Delimetr field
  template<auto... Bytes>
  struct Delimiter : Size<size::Fixed<sizeof...(Bytes)>>
  {
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};

    static_assert(!sequence.empty(), "Field Delimiter: sequence must not be empty");
  };
  // ==============

  // Length field
  template<std::size_t From, std::size_t To, std::size_t N, typename Codec>
  struct Length : Size<size::Fixed<N>>
  {
    static_assert(N > 0, "Field Length: width must be positive");

    static constexpr std::size_t from = From;
    static constexpr std::size_t to = To;

    Codec codec{};

    std::optional<std::size_t> value;
  };
  // ============

  // Checksum field
  template<std::size_t From, std::size_t To, std::size_t N, typename Value, typename Codec, auto Calculate>
  struct Checksum : Size<size::Fixed<N>>
  {
    static_assert(N > 0, "Field Checksum: width must be positive");

    using ValueT = Value;
    using DecodeResult = decltype(std::declval<const Codec&>().decode(std::span<const std::uint8_t>{}));
    using Bytes = std::span<const std::uint8_t>;

    static_assert(std::is_same_v<typename DecodeResult::value_type, Value>, "Field Checksum: codec must decode to Value");
    static_assert(std::is_same_v<std::invoke_result_t<decltype(Calculate), Bytes>, Value>, "Field Checksum: calculation must return Value");

    static constexpr std::size_t from = From;
    static constexpr std::size_t to = To;
    static constexpr auto        calculate = Calculate;

    Codec codec{};

    std::optional<Value> value;
  };
  // ==============

  // Raw bytes field
  template<auto ID, typename SizePolicy>
  struct Bytes : Size<SizePolicy>
  {
    static_assert(traits::is_size_policy<SizePolicy>, "Field Bytes: unknown size policy");
    static_assert(!std::is_same_v<SizePolicy, size::ShortestMatch> && !std::is_same_v<SizePolicy, size::LongestMatch>, "Field Bytes: unsupported size policy");

    static constexpr auto id = ID;

    std::optional<std::span<const std::uint8_t>> bytes;
  };
  // ===============

  // Decoded value field
  template<typename T, auto ID, typename SizePolicy, typename Codec>
  struct Value : Size<SizePolicy>
  {
    static_assert(traits::is_size_policy<SizePolicy>, "Field Value: unknown size policy");
    static_assert(!std::is_same_v<SizePolicy, size::ShortestMatch> && !std::is_same_v<SizePolicy, size::LongestMatch>, "Field Value: unsupported size policy");

    static constexpr auto id = ID;

    static_assert(std::is_same_v<T, typename Codec::ValueT>, "Field Value: T must match codec ValueT");

    Codec codec{};

    std::optional<T> value;
  };
  // ===================

  // Enum field
  template<auto V, auto... Bytes>
  struct Case
  {
    static constexpr auto value = V;
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};
  };

  template<typename T, auto ID, typename SizePolicy, typename... Cases>
  struct Enum : Size<SizePolicy>
  {
    static_assert(traits::is_size_policy<SizePolicy>, "Field Enum: unknown size policy");
    static_assert(sizeof...(Cases) > 0, "Field Enum: at least one case is required");
    static_assert((std::is_same_v<T, std::remove_cv_t<decltype(Cases::value)>> && ...), "Field Enum: all case values must have type T");

    using ValueT = T;

    static constexpr auto id = ID;

    struct Entry
    {
      T value;
      std::span<const std::uint8_t> sequence;
    };

    static constexpr auto entries = []
    {
      std::array<Entry, sizeof...(Cases)> result{Entry{Cases::value, Cases::sequence}...};

      if constexpr (traits::is_size_policy_shortest_match<SizePolicy> || traits::is_size_policy_longest_match<SizePolicy>)
        std::sort(result.begin(), result.end(), [](const Entry& left, const Entry& right) { return left.sequence.size() < right.sequence.size(); });

      return result;
    }();

    std::optional<T> value;
  };
  // ==========
}
