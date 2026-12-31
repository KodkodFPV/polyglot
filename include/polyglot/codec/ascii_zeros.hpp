#pragma once

#include <cstdint>
#include <cstddef>
#include <algorithm>
#include <span>
#include <expected>

#include <polyglot/codec/error.hpp>


namespace polyglot::codec::ascii::detail
{
  //! `bytes` starts with a number of `size` bytes. Writes zeros after its sign and prefix until it takes Width bytes, and returns its final size.
  template<std::size_t Width, std::size_t PrefixSize = 0>
  constexpr std::expected<std::size_t, codec_error> fill_zeros(std::span<std::uint8_t> bytes, std::size_t size) noexcept
  {
    if (size >= Width)
      return size;
    if (bytes.size() < Width)
      return std::unexpected(err::codec::output_buffer_too_small);

    const std::size_t digits_start = PrefixSize + (bytes.front() == '-' ? 1 : 0);
    const auto region = bytes.first(Width).subspan(digits_start);
    std::ranges::copy_backward(region.first(size - digits_start), region.end());
    std::fill_n(region.begin(), Width - size, std::uint8_t{'0'});

    return Width;
  }
}
