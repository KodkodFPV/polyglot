#pragma once

#include <cstdint>
#include <cstddef>
#include <utility>
#include <ranges>
#include <span>
#include <expected>

#include <polyglot/error.hpp>
#include <polyglot/schema/fields/framing.hpp>


namespace polyglot::detail
{
  class FramingParser
  {
  public:
    using ByteView = std::span<const std::uint8_t>;

    template<auto... Bytes>
    std::expected<std::size_t, err::ID> process(ByteView data, Start<Bytes...>& field)
    {
      return process_marker(data, field.sequence, err::ID::FieldInvalidStart);
    }

    template<auto... Bytes>
    std::expected<std::size_t, err::ID> process(ByteView data, Stop<Bytes...>& field)
    {
      return process_marker(data, field.sequence, err::ID::FieldInvalidStop);
    }

    template<auto... Bytes>
    std::expected<std::size_t, err::ID> process(ByteView data, Delimiter<Bytes...>& field)
    {
      return process_marker(data, field.sequence, err::ID::FieldInvalidDelimetr);
    }

    template<std::size_t From, std::size_t To, std::size_t N, typename Codec>
    std::expected<std::size_t, err::ID> process(ByteView data, Length<From, To, N, Codec>& field)
    {
      auto bytes = read_bytes(data, N);
      if (!bytes)
        return std::unexpected(bytes.error());

      auto decoded = field.codec.decode(*bytes);
      if (!decoded || !std::in_range<std::size_t>(*decoded))
        return std::unexpected(err::ID::FieldInvalidLength);

      field.value = static_cast<std::size_t>(*decoded);

      return bytes->size_bytes();
    }

    template<typename Element, std::size_t Size, std::size_t From, std::size_t To, typename Codec, auto Calculate>
    std::expected<std::size_t, err::ID> process(ByteView data, Checksum<Element, Size, From, To, Codec, Calculate>& field)
    {
      auto bytes = read_bytes(data, Size);
      if (!bytes)
        return std::unexpected(bytes.error());

      auto decoded = field.codec.decode(*bytes);
      if (!decoded)
        return std::unexpected(err::ID::ChecksumInvalid);

      field.value = *decoded;

      return bytes->size_bytes();
    }

  private:
    std::expected<ByteView, err::ID> read_bytes(ByteView data, std::size_t count)
    {
      if (data.size() < count)
        return std::unexpected(err::ID::FrameNotReady);

      return data.first(count);
    }

    std::expected<std::size_t, err::ID> process_marker(ByteView data, ByteView marker, err::ID mismatch_error)
    {
      auto bytes = read_bytes(data, marker.size_bytes());
      if (!bytes)
        return std::unexpected(bytes.error());

      if (!std::ranges::equal(*bytes, marker))
        return std::unexpected(mismatch_error);

      return marker.size_bytes();
    }
  };
}
