#pragma once

#include <cstdint>
#include <cstddef>
#include <array>

#include <polyglot/schema/concepts.hpp>


namespace polyglot
{
  namespace size
  {
    // Fixed size policy
    template<std::size_t N>
      requires (N > 0)
    struct fixed
    {
      static constexpr std::size_t size = N;
    };
    // =================

    // Dynamic size policy
    template<std::size_t N, concepts::codec_length Codec>
      requires (N > 0) && (Codec::accepts_size(N))
    struct dynamic
    {
      static constexpr std::size_t payload_size_field_size = N;

      Codec codec{};
    };
    // ===================

    // Terminated size policy
    template<auto... Bytes>
      requires (sizeof...(Bytes) > 0) && concepts::byte_sequence<Bytes...>
    struct terminated
    {
      using data_type = std::array<std::uint8_t, sizeof...(Bytes)>;

      static constexpr std::size_t terminator_size = sizeof...(Bytes);
      static constexpr data_type   terminator_sequence{Bytes...};
    };
    // ======================

    // to_region_end size policy
    struct to_region_end
    {

    };
    // =====================

    // Matched size policy
    struct matched
    {

    };
    // ===================
  }

  // Size policy holder
  template<typename SizePolicy>
  struct size_policy
  {
    using size_policy_type = SizePolicy;

    [[no_unique_address]] SizePolicy policy_size{};
  };
  // ==================
}
