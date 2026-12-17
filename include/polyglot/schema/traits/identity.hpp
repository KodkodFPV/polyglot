#pragma once

#include <cstddef>

#include <polyglot/schema/fields.hpp>


namespace polyglot::schema::traits
{
  template<typename T>
  inline constexpr bool is_start = false;

  template<auto... Bytes>
  inline constexpr bool is_start<field::Start<Bytes...>> = true;

  template<typename T>
  inline constexpr bool is_stop = false;

  template<auto... Bytes>
  inline constexpr bool is_stop<field::Stop<Bytes...>> = true;

  template<typename T>
  inline constexpr bool is_delimiter = false;

  template<auto... Bytes>
  inline constexpr bool is_delimiter<field::Delimiter<Bytes...>> = true;

  template<typename T>
  inline constexpr bool is_length_field = false;

  template<std::size_t From, std::size_t To, std::size_t Size, typename Codec>
  inline constexpr bool is_length_field<field::Length<From, To, Size, Codec>> = true;

  template<typename T>
  inline constexpr bool is_checksum = false;

  template<std::size_t From, std::size_t To, std::size_t Size, typename Value, typename Codec, auto Calculate>
  inline constexpr bool is_checksum<field::Checksum<From, To, Size, Value, Codec, Calculate>> = true;

  template<typename T>
  inline constexpr bool is_bytes = false;

  template<auto ID, typename SizePolicy>
  inline constexpr bool is_bytes<field::Bytes<ID, SizePolicy>> = true;

  template<auto ID, typename T>
  inline constexpr bool is_bytes_id = false;

  template<auto ID, typename SizePolicy>
  inline constexpr bool is_bytes_id<ID, field::Bytes<ID, SizePolicy>> = true;

  template<typename T>
  inline constexpr bool is_value = false;

  template<typename T, auto ID, typename SizePolicy, typename Codec>
  inline constexpr bool is_value<field::Value<T, ID, SizePolicy, Codec>> = true;

  template<auto ID, typename T>
  inline constexpr bool is_value_id = false;

  template<auto ID, typename T, typename SizePolicy, typename Codec>
  inline constexpr bool is_value_id<ID, field::Value<T, ID, SizePolicy, Codec>> = true;

  template<typename T>
  inline constexpr bool is_enum = false;

  template<typename T, auto ID, typename SizePolicy, typename... Cases>
  inline constexpr bool is_enum<field::Enum<T, ID, SizePolicy, Cases...>> = true;

  template<auto ID, typename T>
  inline constexpr bool is_enum_id = false;

  template<auto ID, typename T, typename SizePolicy, typename... Cases>
  inline constexpr bool is_enum_id<ID, field::Enum<T, ID, SizePolicy, Cases...>> = true;
}
