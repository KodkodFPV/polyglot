#pragma once

#include <cstdint>
#include <cstddef>
#include <limits>
#include <type_traits>
#include <utility>
#include <algorithm>
#include <ranges>
#include <array>
#include <span>
#include <optional>
#include <expected>
#include <functional>
#include <tuple>

#include "error.hpp"

#include "schema/check/structure.hpp"
#include "schema/check/config.hpp"
#include "schema/traits.hpp"
#include "schema/frame_data.hpp"


namespace polyglot
{
  template<typename Frame, typename Callback>
  class Parser
  {
  public:
    using ByteView = std::span<const std::uint8_t>;

    static_assert(std::is_invocable_r_v<void, Callback&, const schema::FrameData<Frame>&>, "Parser: expected callback signature: void(const polyglot::schema::FrameData<Frame>&)");

  public:
    explicit Parser(Frame frame, Callback callback)
      : m_error{}
      , m_frame{std::move(frame)}
      , m_data{m_frame}
      , m_callback{std::move(callback)}
      , m_cursor_field{}
      , m_cursor_data{}
    {
      schema::check::validate_structure(std::type_identity<Frame>{});
      m_error = schema::check::validate_config(m_frame);
    }

    Parser(const Parser&) = delete;
    Parser& operator=(const Parser&) = delete;

    Parser(Parser&&) = delete;
    Parser& operator=(Parser&&) = delete;

    bool ok() const noexcept { return !m_error.has_value(); }
    std::optional<err::ID> error() const noexcept { return m_error; }

    std::expected<std::size_t, err::ID> process(ByteView data)
    {
      auto fail = [&](err::ID error) -> std::expected<std::size_t, err::ID>
      {
        if (error != err::ID::FrameNotReady)
        {
          m_cursor_field = 0;
          m_cursor_data = 0;
        }

        return std::unexpected(error);
      };

      std::size_t index = 0;
      std::optional<err::ID> error;

      auto process_next = [&](auto& field) -> bool
      {
        if (index++ < m_cursor_field)
          return true;

        auto consumed = process_field(data.subspan(m_cursor_data), field);
        if (!consumed)
        {
          error = consumed.error();
          return false;
        }

        m_cursor_data += *consumed;
        ++m_cursor_field;

        return true;
      };

      const bool success = std::apply([&](auto&... fields) { return (process_next(fields) && ...); }, m_frame.fields);
      if (!success)
        return fail(*error);

      if constexpr (schema::traits::position_length<Frame> != schema::traits::npos)
      {
        if (error = validate_length())
          return fail(*error);
      }

      if constexpr (schema::traits::position_checksum<Frame> != schema::traits::npos)
      {
        if (error = validate_checksum(data))
          return fail(*error);
      }

      if (m_cursor_data == 0)
        return fail(err::ID::FrameInvalidSize);

      const auto consumed = m_cursor_data;

      m_cursor_field = 0;
      m_cursor_data = 0;

      std::invoke(m_callback, std::as_const(m_data));

      return consumed;
    }

  private:
    struct FieldBytes
    {
      ByteView bytes;
      std::size_t consumed;
    };

  private:
    std::optional<err::ID> m_error;

    Frame                    m_frame;
    schema::FrameData<Frame> m_data;
    Callback                 m_callback;

    std::size_t m_cursor_field;
    std::size_t m_cursor_data;

  private:
    inline std::expected<ByteView, err::ID> read_bytes(ByteView data, std::size_t count)
    {
      if (data.size() < count)
        return std::unexpected(err::ID::FrameNotReady);

      return data.first(count);
    }


    template<std::size_t From, std::size_t To, std::size_t Excluded = schema::traits::npos>
    constexpr std::expected<std::size_t, err::ID> sum_field_sizes() const
    {
      using Fields = decltype(std::declval<Frame>().fields);
      static constexpr std::size_t FrameElementsNum = std::tuple_size_v<Fields>;

      static_assert(From <= To && To < FrameElementsNum, "Parser: field range must be within the Frame");
      static_assert(Excluded == schema::traits::npos || (From <= Excluded && Excluded <= To), "Parser: excluded field must be within the range");

      using Fields = decltype(std::declval<Frame>().fields);

      constexpr auto fixed_bytes = []<std::size_t... I>(std::index_sequence<I...>)
      {
        return (std::size_t{0} + ... +
        ([] {
          using Field = std::tuple_element_t<From + I, Fields>;

          if constexpr (From + I == Excluded || !schema::traits::is_size_policy_fixed<typename Field::SizePolicy>)
            return std::size_t{0};
          else
          {
            using SizePolicy = typename Field::SizePolicy;

            return SizePolicy::size;
          }
        }()));
      }(std::make_index_sequence<To - From + 1>{});

      constexpr auto dynamic_indexes = []<std::size_t... I>(std::index_sequence<I...>)
      {
        constexpr std::size_t count = (std::size_t{0} + ... + static_cast<std::size_t>(From + I != Excluded && !schema::traits::is_size_policy_fixed<typename std::tuple_element_t<From + I, Fields>::SizePolicy>));

        std::array<std::size_t, count> indexes{};
        std::size_t next = 0;

        (([&] {
          if constexpr (From + I != Excluded && !schema::traits::is_size_policy_fixed<typename std::tuple_element_t<From + I, Fields>::SizePolicy>)
            indexes[next++] = From + I;
        }()), ...);

        return indexes;
      }(std::make_index_sequence<To - From + 1>{});

      if constexpr (dynamic_indexes.empty())
        return fixed_bytes;
      else
      {
        std::expected<std::size_t, err::ID> size = fixed_bytes;

        [&]<std::size_t... I>(std::index_sequence<I...>)
        {
          ((size = size.and_then([&](std::size_t total) -> std::expected<std::size_t, err::ID> {
            const auto& resolved = std::get<dynamic_indexes[I]>(m_frame.fields).size_policy.payload_size;

            if (!resolved)
              return std::unexpected(err::ID::FrameNotReady);

            if (*resolved > std::numeric_limits<std::size_t>::max() - total)
              return std::unexpected(err::ID::FieldInvalidLength);

            return total + *resolved;
          })), ...);
        }(std::make_index_sequence<dynamic_indexes.size()>{});

        return size;
      }
    }

    template<std::size_t Pos>
    std::expected<std::size_t, err::ID> data_size_from_length() const
    {
      constexpr auto length_position = schema::traits::position_length<Frame>;
      const auto& frame_length = std::get<length_position>(m_frame.fields).value;

      if (!frame_length)
        return std::unexpected(err::ID::FrameLengthNotRead);

      using Length = std::tuple_element_t<length_position, decltype(m_frame.fields)>;
      auto other_bytes = sum_field_sizes<Length::from, Length::to, Pos>();
      if (!other_bytes)
        return std::unexpected(other_bytes.error());

      if (*frame_length < *other_bytes)
        return std::unexpected(err::ID::FieldInvalidLength);

      return *frame_length - *other_bytes;
    }

    template<std::size_t Pos>
    std::expected<std::size_t, err::ID> data_size_from_marker(ByteView data) const
    {
      constexpr auto delimiter_pos = schema::traits::position_delimiter<Frame>;
      constexpr auto stop_pos = schema::traits::position_stop<Frame>;
      constexpr auto boundary_pos = delimiter_pos != schema::traits::npos ? delimiter_pos : stop_pos;

      static_assert(boundary_pos != schema::traits::npos, "Parser: target field requires Stop or Delimiter");
      static_assert(Pos < boundary_pos, "Parser: boundary marker must follow the target field");

      const auto& marker = std::get<boundary_pos>(m_frame.fields).sequence;
      const auto found = std::ranges::search(data, marker);

      if (found.empty())
        return std::unexpected(err::ID::FrameNotReady);

      const auto bytes_before_marker = static_cast<std::size_t>(found.begin() - data.begin());

      if constexpr (Pos + 1 == boundary_pos)
        return bytes_before_marker;
      else
      {
        auto trailing_size = sum_field_sizes<Pos + 1, boundary_pos - 1>();
        if (!trailing_size)
          return std::unexpected(trailing_size.error());

        if (bytes_before_marker < *trailing_size)
          return std::unexpected(err::ID::FieldInvalidLength);

        return bytes_before_marker - *trailing_size;
      }
    }

    template<std::size_t Pos, typename Field>
    std::expected<std::size_t, err::ID> resolve_field_size(ByteView data, Field& field)
    {
      using SizePolicy = typename Field::SizePolicy;

      static_assert(
        schema::traits::is_size_policy_fixed<SizePolicy>      ||
        schema::traits::is_size_policy_dynamic<SizePolicy>    ||
        schema::traits::is_size_policy_terminated<SizePolicy> ||
        schema::traits::is_size_policy_remaining<SizePolicy>,
        "Parser: unsupported size policy for resolve_field_size");

      if constexpr (schema::traits::is_size_policy_fixed<SizePolicy>)
      {
        return SizePolicy::size;
      }
      else if constexpr (schema::traits::is_size_policy_dynamic<SizePolicy>)
      {
        constexpr auto prefix_size = SizePolicy::size_field_size;
        auto prefix = read_bytes(data, prefix_size);
        if (!prefix)
          return std::unexpected(prefix.error());

        auto decoded_size = field.size_policy.size_field_codec.decode(*prefix);
        if (!decoded_size || !std::in_range<std::size_t>(*decoded_size))
          return std::unexpected(err::ID::FieldInvalidLength);

        return static_cast<std::size_t>(*decoded_size);
      }
      else if constexpr (schema::traits::is_size_policy_terminated<SizePolicy>)
      {
        const auto found = std::ranges::search(data, field.size_policy.terminator_sequence);
        if (found.empty())
          return std::unexpected(err::ID::FrameNotReady);

        return static_cast<std::size_t>(found.begin() - data.begin());
      }
      else if constexpr (schema::traits::is_size_policy_remaining<SizePolicy>)
      {
        constexpr auto length_pos = schema::traits::position_length<Frame>;

        if constexpr (length_pos < Pos && schema::traits::length_covers<Frame, Pos>)
          return data_size_from_length<Pos>();
        else
          return data_size_from_marker<Pos>(data);
      }

      std::unreachable();
    }

    template<std::size_t Pos, typename Field>
    std::expected<FieldBytes, err::ID> read_field_bytes(ByteView data, Field& field)
    {
      using SizePolicy = typename Field::SizePolicy;

      auto value_size = resolve_field_size<Pos>(data, field);
      if (!value_size)
        return std::unexpected(value_size.error());

      std::size_t value_offset{};
      std::size_t overhead{};

      if constexpr (schema::traits::is_size_policy_dynamic<SizePolicy>)
      {
        value_offset = SizePolicy::size_field_size;
        overhead = SizePolicy::size_field_size;
      }
      else if constexpr (schema::traits::is_size_policy_terminated<SizePolicy>)
      {
        overhead = SizePolicy::terminator_size;
      }

      if (*value_size > std::numeric_limits<std::size_t>::max() - overhead)
        return std::unexpected(err::ID::FieldInvalidLength);

      auto bytes = read_bytes(data.subspan(value_offset), *value_size);
      if (!bytes)
        return std::unexpected(bytes.error());

      return FieldBytes{*bytes, *value_size + overhead};
    }


    std::optional<err::ID> validate_length()
    {
      const auto& length = schema::traits::field_length(m_frame);
      if (!length.value)
        return err::ID::FrameLengthNotRead;

      auto actual = sum_field_sizes<length.from, length.to>();
      if (!actual)
        return actual.error();

      if (*actual != *length.value)
        return err::ID::FieldInvalidLength;

      return std::nullopt;
    }

    std::optional<err::ID> validate_checksum(ByteView data)
    {
      const auto& checksum = schema::traits::field_checksum(m_frame);

      if (!checksum.value)
        return err::ID::ChecksumNotRead;

      std::expected<std::size_t, err::ID> from = std::size_t{0};
      if constexpr (checksum.from > 0)
        from = sum_field_sizes<0, checksum.from - 1>();
      if (!from)
        return from.error();

      auto to = sum_field_sizes<0, checksum.to>();
      if (!to)
        return to.error();

      auto bytes = data.subspan(*from, *to - *from);
      if (checksum.calculate(bytes) != *checksum.value)
        return err::ID::ChecksumInvalid;

      return std::nullopt;
    }

  private:
    std::expected<std::size_t, err::ID> process_marker(ByteView data, ByteView marker, err::ID mismatch_error)
    {
      auto bytes = read_bytes(data, marker.size_bytes());
      if (!bytes)
        return std::unexpected(bytes.error());

      if (!std::ranges::equal(*bytes, marker))
        return std::unexpected(mismatch_error);

      return marker.size_bytes();
    }

    template<auto... Bytes>
    std::expected<std::size_t, err::ID> process_field(ByteView data, schema::field::Start<Bytes...>& field)
    {
      return process_marker(data, field.sequence, err::ID::FieldInvalidStart);
    }

    template<auto... Bytes>
    std::expected<std::size_t, err::ID> process_field(ByteView data, schema::field::Stop<Bytes...>& field)
    {
      return process_marker(data, field.sequence, err::ID::FieldInvalidStop);
    }

    template<auto... Bytes>
    std::expected<std::size_t, err::ID> process_field(ByteView data, schema::field::Delimiter<Bytes...>& field)
    {
      return process_marker(data, field.sequence, err::ID::FieldInvalidDelimetr);
    }

    template<std::size_t From, std::size_t To, std::size_t N, typename Codec>
    std::expected<std::size_t, err::ID> process_field(ByteView data, schema::field::Length<From, To, N, Codec>& field)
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

    template<std::size_t From, std::size_t To, std::size_t Size, typename Value, typename Codec, auto Calculate>
    std::expected<std::size_t, err::ID> process_field(ByteView data, schema::field::Checksum<From, To, Size, Value, Codec, Calculate>& field)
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

    template<auto ID, typename SizePolicy>
    std::expected<std::size_t, err::ID> process_field(ByteView data, schema::field::Bytes<ID, SizePolicy>& field)
    {
      constexpr auto Pos = schema::traits::position_bytes<ID, Frame>;

      static_assert(Pos != schema::traits::npos, "Parser: Bytes field ID must exist in Frame");

      auto result = read_field_bytes<Pos>(data, field);
      if (!result)
        return std::unexpected(result.error());

      field.bytes = result->bytes;

      if constexpr (!schema::traits::is_size_policy_fixed<SizePolicy>)
        field.size_policy.payload_size = result->consumed;

      return result->consumed;
    }

    template<typename T, auto ID, typename SizePolicy, typename Codec>
    std::expected<std::size_t, err::ID> process_field(ByteView data, schema::field::Value<T, ID, SizePolicy, Codec>& field)
    {
      constexpr auto Pos = schema::traits::position_value<ID, Frame>;

      static_assert(Pos != schema::traits::npos, "Parser: Value field ID must exist in Frame");

      auto result = read_field_bytes<Pos>(data, field);
      if (!result)
        return std::unexpected(result.error());

      auto decoded = field.codec.decode(result->bytes);
      if (!decoded)
        return std::unexpected(decoded.error());

      field.value = std::move(*decoded);

      if constexpr (!schema::traits::is_size_policy_fixed<SizePolicy>)
        field.size_policy.payload_size = result->consumed;

      return result->consumed;
    }

    template<typename T, auto ID, typename SizePolicy, typename... Cases>
    std::expected<std::size_t, err::ID> process_field(ByteView data, schema::field::Enum<T, ID, SizePolicy, Cases...>& field)
    {
      using Field = schema::field::Enum<T, ID, SizePolicy, Cases...>;
      constexpr auto Pos = schema::traits::position_enum<ID, Frame>;

      static_assert(Pos != schema::traits::npos, "Parser: Enum field ID must exist in Frame");

      if constexpr (schema::traits::is_size_policy_fixed<SizePolicy>)
      {
        auto result = read_field_bytes<Pos>(data, field);
        if (!result)
          return std::unexpected(result.error());

        for (const auto& entry : Field::entries)
        {
          if (entry.sequence.size() > result->bytes.size())
            continue;

          if (!std::ranges::equal(result->bytes.first(entry.sequence.size()), entry.sequence))
            continue;

          if (!std::ranges::all_of(result->bytes.subspan(entry.sequence.size()), [](std::uint8_t byte) { return byte == 0; }))
            continue;

          field.value = entry.value;

          return result->consumed;
        }
      }
      else if constexpr (schema::traits::is_size_policy_dynamic<SizePolicy> || schema::traits::is_size_policy_terminated<SizePolicy> || schema::traits::is_size_policy_remaining<SizePolicy>)
      {
        auto result = read_field_bytes<Pos>(data, field);
        if (!result)
          return std::unexpected(result.error());

        for (const auto& entry : Field::entries)
        {
          if (!std::ranges::equal(result->bytes, entry.sequence))
            continue;

          field.value = entry.value;
          field.size_policy.payload_size = result->consumed;

          return result->consumed;
        }
      }
      else if constexpr (schema::traits::is_size_policy_shortest_match<SizePolicy>)
      {
        for (const auto& entry : Field::entries)
        {
          const auto count = std::min(data.size(), entry.sequence.size());
          if (!std::ranges::equal(data.first(count), entry.sequence.first(count)))
            continue;

          if (data.size() < entry.sequence.size())
            return std::unexpected(err::ID::FrameNotReady);

          field.value = entry.value;
          field.size_policy.payload_size = entry.sequence.size();

          return entry.sequence.size();
        }

        return std::unexpected(err::ID::FieldInvalidEnum);
      }
      else if constexpr (schema::traits::is_size_policy_longest_match<SizePolicy>)
      {
        for (const auto& entry : Field::entries | std::views::reverse)
        {
          const auto count = std::min(data.size(), entry.sequence.size());
          if (!std::ranges::equal(data.first(count), entry.sequence.first(count)))
            continue;

          if (data.size() < entry.sequence.size())
            return std::unexpected(err::ID::FrameNotReady);

          field.value = entry.value;
          field.size_policy.payload_size = entry.sequence.size();

          return entry.sequence.size();
        }

        return std::unexpected(err::ID::FieldInvalidEnum);
      }

      return std::unexpected(err::ID::FieldInvalidEnum);
    }
  };
}
