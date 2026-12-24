#pragma once

#include <cstddef>

#include <polyglot/schema/fields/containers.hpp>
#include <polyglot/schema/fields/contents.hpp>
#include <polyglot/schema/fields/framing.hpp>
#include <polyglot/schema/fields/elements.hpp>


namespace polyglot::traits
{
  template<typename T>
  inline constexpr bool is_field = false;

  template<auto Id, typename Element>
  inline constexpr bool is_field<field<Id, Element>> = true;

  template<typename T>
  inline constexpr bool is_list = false;

  template<typename Element, std::size_t MinNum, std::size_t MaxNum, typename SizePolicy, typename SplitPolicy>
  inline constexpr bool is_list<list<Element, MinNum, MaxNum, SizePolicy, SplitPolicy>> = true;

  template<typename T>
  inline constexpr bool is_tuple = false;

  template<typename SizePolicy, typename SplitPolicy, typename... Fields>
  inline constexpr bool is_tuple<tuple<SizePolicy, SplitPolicy, Fields...>> = true;

  template<typename T>
  inline constexpr bool is_container = is_field<T> || is_list<T> || is_tuple<T>;

  template<typename T>
  inline constexpr bool is_contents = false;

  template<typename... Messages>
  inline constexpr bool is_contents<contents<Messages...>> = true;

  template<typename T>
  inline constexpr bool is_start = false;

  template<auto... Bytes>
  inline constexpr bool is_start<start<Bytes...>> = true;

  template<typename T>
  inline constexpr bool is_stop = false;

  template<auto... Bytes>
  inline constexpr bool is_stop<stop<Bytes...>> = true;

  template<typename T>
  inline constexpr bool is_delimiter = false;

  template<auto... Bytes>
  inline constexpr bool is_delimiter<delimiter<Bytes...>> = true;

  template<typename T>
  inline constexpr bool is_length = false;

  template<std::size_t From, std::size_t To, std::size_t Size, typename Codec>
  inline constexpr bool is_length<length<From, To, Size, Codec>> = true;

  template<typename T>
  inline constexpr bool is_checksum = false;

  template<typename Element, std::size_t Size, std::size_t From, std::size_t To, typename Codec, auto Calculate>
  inline constexpr bool is_checksum<checksum<Element, Size, From, To, Codec, Calculate>> = true;

  template<typename T>
  inline constexpr bool is_framing = is_start<T> || is_stop<T> || is_delimiter<T> || is_length<T> || is_checksum<T>;

  template<typename T>
  inline constexpr bool is_bytes = false;

  template<typename SizePolicy>
  inline constexpr bool is_bytes<bytes<SizePolicy>> = true;

  template<typename T>
  inline constexpr bool is_value = false;

  template<typename T, typename SizePolicy, typename Codec>
  inline constexpr bool is_value<value<T, SizePolicy, Codec>> = true;

  template<typename T>
  inline constexpr bool is_enum = false;

  template<typename T, typename SizePolicy, typename... Cases>
  inline constexpr bool is_enum<enumeration<T, SizePolicy, Cases...>> = true;

  template<typename T>
  inline constexpr bool is_element = is_bytes<T> || is_value<T> || is_enum<T>;
}
