#pragma once

#include <polyglot/encoder.hpp>

#include <cstdint>
#include <cstddef>
#include <span>
#include <expected>
#include <string>
#include <vector>

// Did a codec or a field find no room in the output?
bool lacks_room(const auto& result)
{
  return !result && (result.error() == polyglot::err::codec::output_buffer_too_small || result.error() == polyglot::err::field::output_buffer_too_small);
}

// Writes one frame into an output of this size and returns a copy of its bytes.
template<typename Frame, typename Message = void, typename Callback>
std::expected<std::vector<std::uint8_t>, polyglot::error> write_bytes(Callback callback, std::size_t size = 512)
{
  std::vector<std::uint8_t> output(size);
  polyglot::encoder encoder{Frame{}, callback};

  return encoder.template process<Message>(output).transform([](std::span<const std::uint8_t> frame) { return std::vector<std::uint8_t>(frame.begin(), frame.end()); });
}

// The same for a frame of characters.
template<typename Frame, typename Message = void, typename Callback>
std::expected<std::string, polyglot::error> write_text(Callback callback, std::size_t size = 512)
{
  return write_bytes<Frame, Message>(callback, size).transform([](const std::vector<std::uint8_t>& frame) { return std::string(frame.begin(), frame.end()); });
}
