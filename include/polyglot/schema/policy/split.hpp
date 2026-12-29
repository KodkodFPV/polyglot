#pragma once

#include <cstdint>
#include <array>

#include <polyglot/schema/concepts.hpp>


namespace polyglot::split
{
  // Implicit split policy
  struct implicit {};
  // =====================

  // Delimited split policy
  template<auto... Bytes>
    requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
  struct delimited
  {
    static constexpr std::array<std::uint8_t, sizeof...(Bytes)> sequence{Bytes...};
  };
  // ======================
}
