#pragma once

#include <cstdint>
#include <cstddef>
#include <array>
#include <optional>

#include <polyglot/schema/concepts.hpp>


namespace polyglot
{
  namespace size
  {
    // Fixed size policy
    template<std::size_t N>
      requires (N > 0)
    struct Fixed
    {
      static constexpr std::size_t size = N;
    };
    // =================

    // Dynamic size policy
    template<std::size_t N, concepts::CodecLength Codec>
      requires (N > 0) && (Codec::accepts_size(N))
    struct Dynamic
    {
      static constexpr std::size_t payload_size_field_size = N;

      Codec                      codec{};
      std::optional<std::size_t> size;
    };
    // ===================

    // Terminated size policy
    template<auto... Bytes>
      requires (sizeof...(Bytes) > 0) && concepts::ByteSequence<Bytes...>
    struct Terminated
    {
      using Size = std::size_t;
      using Data = std::array<std::uint8_t, sizeof...(Bytes)>;

      static constexpr Size terminator_size = sizeof...(Bytes);
      static constexpr Data terminator_sequence{Bytes...};

      std::optional<std::size_t> size;
    };
    // ======================

    // ToRegionEnd size policy
    struct ToRegionEnd
    {
      std::optional<std::size_t> size;
    };
    // =====================

    // Shortest match size policy
    struct ShortestMatch
    {
      std::optional<std::size_t> size;
    };
    // ==========================

    // Longest match size policy
    struct LongestMatch
    {
      std::optional<std::size_t> size;
    };
    // =========================
  }

  // Size policy holder
  template<typename SizePolicy>
  struct Size
  {
    using SizePolicyT = SizePolicy;

    [[no_unique_address]] SizePolicy policy_size{};
  };
  // ==================
}
