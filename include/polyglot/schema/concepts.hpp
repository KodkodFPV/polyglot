#pragma once

#include <cstdint>
#include <cstddef>
#include <type_traits>
#include <concepts>
#include <array>
#include <span>
#include <expected>

#include <polyglot/error.hpp>


namespace polyglot::concepts
{
  //! Does the call return this value, or an error that converts to polyglot::error? A bare enumeration converts too, but it is no error of elib.
  template<typename Result, typename Value>
  concept codec_result = std::same_as<Result, std::expected<Value, typename Result::error_type>> && std::convertible_to<typename Result::error_type, error> && !std::is_enum_v<typename Result::error_type>;

  //! @addtogroup codecs
  //! @{

  /**
   * What a codec provides. An application can write its own.
   *
   * A codec has no state: its settings are template parameters.
   *
   * - `value_type` is the type of the value.
   * - `accepts_size(size)` tells at compile time whether a field can have this fixed size. It does not protect `decode`.
   * - `decode(bytes)` returns the value or an error. It can get any number of bytes from the wire, also none, and must reject a wrong one itself. If `encode` can write fewer bytes than size::fixed has, `decode` must accept the zeros that fill the rest.
   * - `encode(value, output)` writes the value at the start of the output, leaves the bytes behind it unchanged, and returns the number of bytes or an error. Without enough room, this is err::codec::output_buffer_too_small.
   * - Both return a std::expected. Its error type is polyglot::codec_error, elib::error of an enumeration of the application, or polyglot::error for errors of several enumerations.
   * - `encoded_size` is optional: the number of bytes of every value whose size the schema leaves open.
   * - `max_value(size)` is optional: the largest value in this number of bytes. A length or a size prefix uses it.
   *
   * @tparam Codec    The codec.
   * @tparam Element  The type that it must convert.
   */
  template<typename Codec, typename Element>
  concept codec_value = std::is_empty_v<Codec> && std::default_initializable<Codec> && std::same_as<typename Codec::value_type, Element> && requires(const Codec& codec, Element value, std::span<const std::uint8_t> input, std::span<std::uint8_t> output)
  {
    { codec.decode(input) } -> codec_result<Element>;
    { codec.encode(value, output) } -> codec_result<std::size_t>;
  };

  //! Can the codec convert the number of a length or a size prefix? Its type must be unsigned.
  template<typename Codec>
  concept codec_length = codec_value<Codec, typename Codec::value_type> && std::unsigned_integral<typename Codec::value_type> && (!std::same_as<typename Codec::value_type, bool>);

  //! @}

  //! Does every value fit one byte?
  template<auto... Bytes>
  concept byte_sequence = requires
  {
    std::array<std::uint8_t, sizeof...(Bytes)>{Bytes...};
  };
}
