#pragma once

#include <catch2/catch_test_macros.hpp>

#include <polyglot/decoder.hpp>

#include "ascii.hpp"

#include <cstddef>
#include <string_view>
#include <expected>
#include <string>

// Writes an element as text, and closes every position of a container with a bar.
std::string describe(const auto& data)
{
  if constexpr (requires { data.size(); })
  {
    std::string result;
    for (std::size_t index = 0; index < data.size(); ++index)
      result += describe(data[index]) + '|';

    return result;
  }
  else if constexpr (requires { data.template get<1>(); })
  {
    std::string result = describe(data.template get<1>()) + '|';
    if constexpr (requires { data.template get<2>(); })
      result += describe(data.template get<2>()) + '|';
    if constexpr (requires { data.template get<3>(); })
      result += describe(data.template get<3>()) + '|';

    return result;
  }
  else
  {
    // An omitted position is no empty one.
    return data.has_value() ? std::string{ascii_text(*data)} : "-";
  }
}

// Parses every prefix of a frame, which must wait, and then the whole frame. Returns the description of its first field, and of its second one behind a slash.
template<typename Frame>
std::string parse_all(std::string_view input)
{
  std::string result;
  std::size_t calls = 0;
  polyglot::decoder decoder{Frame{}, [&](const auto& data)
  {
    ++calls;
    result = describe(data.template get<1>());
    if constexpr (requires { data.template get<2>(); })
      result += '/' + describe(data.template get<2>());
  }};

  for (std::size_t arrived = 0; arrived < input.size(); ++arrived)
  {
    INFO("arrived " << arrived);
    CHECK(decoder.process(ascii_bytes(input.substr(0, arrived))) == std::unexpected(polyglot::err::decoder::frame_not_ready));
  }

  CHECK(calls == 0);
  CHECK(decoder.process(ascii_bytes(input)) == input.size());
  CHECK(calls == 1);

  return result;
}

// Returns the result for a frame that must not be delivered.
template<typename Frame>
std::expected<std::size_t, polyglot::error> reject(std::string_view input)
{
  polyglot::decoder decoder{Frame{}, [](const auto&) { FAIL("an invalid frame was delivered"); }};

  return decoder.process(ascii_bytes(input));
}
