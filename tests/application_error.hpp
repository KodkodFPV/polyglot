#pragma once

#include <elib/error.h>

#include <cstdint>
#include <string_view>

// The errors of an application, which polyglot only passes on.
enum class application_error : std::uint8_t
{
  not_connected = 1,
  forbidden_value,
};

template<>
struct elib::error_traits<application_error>
{
  static constexpr std::uint32_t context = 0x41505001;

  static constexpr std::string_view message(application_error value) noexcept
  {
    return value == application_error::not_connected ? "not connected" : "forbidden value";
  }
};
