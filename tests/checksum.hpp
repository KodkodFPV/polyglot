#pragma once

#include <cstdint>
#include <span>

constexpr std::uint8_t checksum8(std::span<const std::uint8_t> bytes)
{
  std::uint8_t result = 0;
  for (auto byte : bytes)
    result = static_cast<std::uint8_t>(result + byte);
  return result;
}
