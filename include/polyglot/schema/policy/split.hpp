#pragma once

#include <cstdint>
#include <cstddef>
#include <array>

#include <polyglot/schema/concepts.hpp>


namespace polyglot::split
{
  // Implicit split policy
  struct implicit {};
  // =====================

  // Fixed split policy
  template<std::size_t N>
    requires (N > 0)
  struct fixed
  {
    static constexpr std::size_t size = N;
  };
  // ==================

  // Delimited split policy
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
  struct delimited
  {
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};
  };
  // ======================
}
