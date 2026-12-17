#pragma once

#include <cstdint>
#include <cstddef>
#include <array>
#include <optional>


namespace polyglot::schema
{
  namespace size
  {
    template<std::size_t N>
    struct Fixed
    {
      static constexpr std::size_t size = N;
    };

    template<std::size_t N, typename Codec>
    struct Dynamic
    {
      static_assert(N > 0, "Size Dynamic: length width must be positive");

      static constexpr std::size_t size_field_size = N;

      Codec size_field_codec{};

      std::optional<std::size_t> payload_size;
    };

    template<auto... Bytes>
    struct Terminated
    {
      using Size = std::size_t;
      using Data = std::array<std::uint8_t, sizeof...(Bytes)>;

      static constexpr Size terminator_size = sizeof...(Bytes);
      static constexpr Data terminator_sequence{Bytes...};

      std::optional<std::size_t> payload_size;

      static_assert(!terminator_sequence.empty(), "Size Terminated: terminator sequence must not be empty");
    };

    struct Remaining
    {
      std::optional<std::size_t> payload_size;
    };

    struct ShortestMatch
    {
      std::optional<std::size_t> payload_size;
    };

    struct LongestMatch
    {
      std::optional<std::size_t> payload_size;
    };
  }

  template<typename SizePolicyT>
  struct Size
  {
    using SizePolicy = SizePolicyT;

    [[no_unique_address]] SizePolicyT size_policy{};
  };
}
