#pragma once

#include <cstdint>
#include <string_view>
#include <span>

inline std::span<const std::uint8_t> ascii_bytes(std::string_view text)
{
  return {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()};
}

inline std::string_view ascii_text(std::span<const std::uint8_t> bytes)
{
  return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
}
